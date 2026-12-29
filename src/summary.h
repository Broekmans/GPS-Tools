// The trip summary: a message on arrival with how far and how long the whole trip was, past all its stops. Kept in memory while the trip lasts, never on disk.
// Included by plugin.cpp only, runs in the tick; time stands still while the game is paused or the map is open.
#pragma once

constexpr float kTripWorth = 500;                 // a shorter drive gets no message
struct Summary { bool on = false, moving = false, slow = false, icon = false; float last[2] = {}, end[3] = {}, driven = 0, time = 0; unsigned passed = 0; uint64_t came = 0; } g_summary;      // passed: how many stops there were before this trip
std::string summaryText(float metres, float seconds, size_t stops) {
    char t[96], d[24], s[24] = ""; if (metres < 995) snprintf(d, sizeof d, "%d m", int(metres / 10 + 0.5f) * 10); else snprintf(d, sizeof d, "%.1f km", metres / 1000);
    if (stops) snprintf(s, sizeof s, ", %zu stop%s", stops, stops == 1 ? "" : "s");
    if (seconds < 90) snprintf(t, sizeof t, "%s in %d s%s", d, int(seconds + 0.5f), s); else snprintf(t, sizeof t, "%s in %d min%s", d, int(seconds / 60 + 0.5f), s);
    return t;
}
void summaryTick() {
    static unsigned looked; static uint64_t before, gone; Summary& t = g_summary; const uint64_t now = GetTickCount64();
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); if (me.n == looked) return; looked = me.n;
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock);
    const float dt = std::fmin(float(me.at - before) / 1000, 0.5f); before = me.at; if (!on || scripted() || g_demoSkips) { t = {}; g_tripPast.clear(); return; }      // the quick demo run skips parts of the way
    if (t.on) {
        const float step = std::hypot(me.pos[0] - t.last[0], me.pos[1] - t.last[1]); memcpy(t.last, me.pos, 8); if (step > 150) { t = {}; g_tripPast.clear(); return; }      // put somewhere else: not a trip any more
        t.slow = step < 0.5f * dt; if (!t.moving && me.vehicle && step > 2 * dt && step > 0.2f) t.moving = true;
        if (t.moving) { t.time += dt; if (me.vehicle) t.driven += step; }
    }
    if (g_step) return;                            // the waypoint is briefly gone while the route is drawn again
    float end[3]; Summary is; static float told[2]; static uint64_t stood;
    if (waypointAt(end)) {
        // Another route altogether, none of its places was in the one before: what was visited on the way there is not part of it.
        static std::vector<Marker> were; std::vector<Marker> are = stopsNow(); are.push_back({0, end[0], end[1]}); bool same = were.empty(); for (const Marker& a : are) for (const Marker& b : were) same |= std::hypot(a.x - b.x, a.y - b.y) < 20;
        if (!same) { g_tripPast.clear(); t.passed = g_stopsPassed; } were = are;
        gone = 0; if (std::hypot(end[0] - told[0], end[1] - told[1]) < 3) { t = {}; return; } told[0] = told[1] = 0;      // been there: the next trip begins with another end
        if (!t.on) { t.on = true; memcpy(t.last, me.pos, 8); t.passed = g_stopsPassed; }
        memcpy(t.end, end, 12); t.icon = waypointPoi() != 0;
        // The game keeps a waypoint on a shop until the player is inside. Standing in front of it, or on foot, is there too.
        // Auto drive never stops there: it comes past again and again, so coming past once more is there as well.
        const float away = std::hypot(me.pos[0] - end[0], me.pos[1] - end[1]); const bool last = t.moving && stopsNow().empty(); if (!last || away > 200 || !g_drive) t.came = 0; else if (away < 60 && !t.came) t.came = now;
        const bool front = last && away < 45 && (!me.vehicle || t.slow), again = t.came && now - t.came > 15000 && away < 60, road = last && !again && g_drive && t.driven > 100 && away >= 25 && roadEndsHere(me.pos, end); if (!front && !again && !road) { stood = 0; return; }
        if (!stood) stood = now; if (!again && !road && now - stood < 2500) return; if (again) say("GpsTools: auto drive goes round the end"); if (road) say("GpsTools: auto drive is where the road ends, %.0f m from the place itself", away);
        stood = 0; is = t; is.time = std::fmax(1.f, is.time - (again ? (now - is.came) / 1000.f : road ? 0.f : 2.5f)); t = {}; memcpy(told, end, 8); if (g_drive) { g_drive = false; say("GpsTools: auto drive off, in front of the end");
            // The game only takes the waypoint away a few metres from it, and the car stops on the road beside it. Further off it stays: the rest is on foot.
            if (float at3[3]; away < 45) { const char* why = takeWaypoint(at3); say("GpsTools: there, %.0f m from it: %s", away, why ? why : "the marker goes"); } } if (is.driven < kTripWorth) { g_tripPast.clear(); return; }
    } else {
        if (!t.on) { if (std::hypot(told[0], told[1]) > 0 && !gone) gone = now; if (gone && now - gone > 700) told[0] = told[1] = 0; return; }
        if (!gone) gone = now; if (now - gone < 700) return;      // it also goes for a moment when the end changes
        const bool there = std::hypot(me.pos[0] - t.end[0], me.pos[1] - t.end[1]) < 100; is = t; t = {}; gone = 0; if (!there || !is.moving || is.driven < kTripWorth) { g_tripPast.clear(); return; }
    }
    arrivedAt(g_tripPast, is.end, is.icon); g_tripPast.clear();
    const std::string s = summaryText(is.driven, is.time, g_stopsPassed - is.passed); say("GpsTools: arrived, %s", s.c_str()); if (g_host->size < sizeof(Host) || !g_host->emit) return;
    const std::string j = "{\"title\":\"Arrived\",\"note\":\"" + s + "\"}"; Str name{"gps_tools:popup", 15}, text{j.c_str(), j.size()}; g_host->emit(g_host->ctx, &name, &text, 0);
}
