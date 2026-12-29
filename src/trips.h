// Measures real drives to the player's waypoint, for checking the mod: one line per drive in GpsTools-trips.csv.
// tools/trip_report.py reads it. Nothing here changes a route. Included by plugin.cpp only, runs on the tick, so
// time stands still while the game is paused. Only drives of 200 m and up are kept.
#pragma once

// Where the player is comes from scripts/gps_tools_ui.luau, 4 times a second: "x y in-a-vehicle wanted-level height".
// The plugin's own tick is not the place to ask: there the game gave a position far away (0.9.0).
struct Player { unsigned n; uint64_t at; float pos[3]; int vehicle, wanted; } g_player;
SRWLOCK g_playerLock = SRWLOCK_INIT;
void onPlayer(void*, const Str*, const Str* json) {
    char t[100]; if (!json || !json->p || !json->n || json->n >= sizeof t) return;
    memcpy(t, json->p, json->n); t[json->n] = 0;
    Player p{}; if (sscanf(t[0] == '"' ? t + 1 : t, "%f %f %d %d %f", &p.pos[0], &p.pos[1], &p.vehicle, &p.wanted, &p.pos[2]) != 5 || !std::isfinite(p.pos[0]) || !std::isfinite(p.pos[1]) || !std::isfinite(p.pos[2])) return;
    AcquireSRWLockExclusive(&g_playerLock); p.n = g_player.n + 1; p.at = GetTickCount64(); g_player = p; ReleaseSRWLockExclusive(&g_playerLock);
}

std::atomic<unsigned> g_markChanges{0};       // how often the route was drawn again for other markers
struct Trip {
    bool on, moving; Comparison c; Config cfg; float goal[2], last[2];
    double time, still, foot, driven, top; int reroutes, wanted; unsigned marks;
} g_trip;

void writeTrip(const char* result, float left) {
    const Trip& t = g_trip; const Stats &r = t.c.shown ? t.c.mine : t.c.game, &o = t.c.shown ? t.c.game : t.c.mine; const bool same = t.c.why != nullptr;
    std::wstring path = std::wstring(g_dir) + L"GpsTools-trips.csv"; bool fresh = GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES;
    FILE* f = _wfopen(path.c_str(), L"ab"); if (!f) { say("GpsTools: could not write the drive to GpsTools-trips.csv"); return; }
    if (fresh) fputs("date,result,route,corners,sharp,length_m,highway_m,estimate_s,other_corners,other_length_m,other_highway_m,other_estimate_s,"
                     "time_s,standing_s,on_foot_s,driven_m,top_kmh,reroutes,wanted,left_m,corner_metres,prefer_highways\r\n", f);
    SYSTEMTIME d; GetLocalTime(&d); const Stats& other = same ? r : o; const char* route = t.c.shown && t.c.via ? "detour" : same ? "same" : t.c.shown ? "mod" : "game";
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d,%s,%s,%.2f,%d,%u,%u,%.1f,%.2f,%u,%u,%.1f,%.1f,%.1f,%.1f,%.0f,%.0f,%d,%d,%.0f,%.0f,%g\r\n", d.wYear, d.wMonth, d.wDay, d.wHour, d.wMinute, d.wSecond,
            result, route, r.corners, r.sharp, r.length, r.highway, r.drive / 150, other.corners, other.length, other.highway, other.drive / 150,
            t.time, t.still, t.foot, t.driven, t.top * 3.6, t.reroutes, t.wanted, left, t.cfg.cornerMetres, t.cfg.highway);
    fclose(f);
    say("GpsTools: drive saved (%s, %s route): %.0f s for %.0f m, estimated %.0f s for %u m", result, route, t.time, t.driven, r.drive / 150, r.length);
}
void endTrip(const char* result, float left) {
    if (g_trip.on && g_trip.moving && g_trip.driven >= 200) writeTrip(result, left);
    g_trip.on = false;
}
bool sameStyle(const Config& a, const Config& b) {
    return a.enabled == b.enabled && a.markers == b.markers && a.cornerMetres == b.cornerMetres && a.highway == b.highway && a.maxDetour == b.maxDetour && a.maxStraight == b.maxStraight;
}

void tripTick(bool redrawing) {
    static uint64_t before, quiet; static unsigned looked, seen, base, refused; static float where[2]; static bool had;
    if (!g_isWaypoint || !g_whereWaypoint) return;
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    if (me.n == looked) {                                      // say it once when nothing comes in while a route is there
        if (!looked && g_compareCount && g_dev) { uint64_t now = GetTickCount64(); if (!quiet) quiet = now; else if (quiet != 1 && now - quiet > 15000) { quiet = 1; say("GpsTools: gps_tools_ui.luau does not say where the player is, drives are not measured"); } }
        return;
    }
    looked = me.n; if (redrawing) return;                      // the waypoint is briefly gone then
    const double dt = std::fmin(double(me.at - before) / 1000, 0.5); before = me.at;
    const float* pos = me.pos; const bool vehicle = me.vehicle != 0;
    AcquireSRWLockShared(&g_cfgLock); Config cfg = g_cfg; ReleaseSRWLockShared(&g_cfgLock);
    if (!cfg.trips || !cfg.dev || g_demoSkips) { g_trip.on = false; return; }

    // A route counts for a drive when it was made after the last look at the old situation.
    const unsigned before_ = seen; seen = g_compareCount;
    auto stop = [&](const char* result, float left) { endTrip(result, left); base = before_; };

    NativeCall wp{}; float goal[3] = {};
    auto toGo = [&] { return std::fmin(std::hypot(pos[0] - g_trip.goal[0], pos[1] - g_trip.goal[1]), std::hypot(pos[0] - g_trip.c.to[0], pos[1] - g_trip.c.to[1])); };

    if (inMission() || scripted()) { stop("mission", g_trip.on ? toGo() : 0); base = seen; had = false; return; }
    if (g_trip.on) {                                           // first the piece driven since the last look
        Trip& t = g_trip; const double step = std::hypot(pos[0] - t.last[0], pos[1] - t.last[1]); memcpy(t.last, pos, 8);
        if (step > 150) { endTrip("jumped", toGo()); base = seen; }
        else {
            if (!t.moving && vehicle && step > 2 * dt && step > 0.2) t.moving = true;
            if (t.moving) {
                t.time += dt; if (step < dt) t.still += dt;    // under 1 m/s
                if (vehicle) { t.driven += step; if (dt > 0.2) t.top = std::fmax(t.top, step / dt); } else t.foot += dt;
                if (me.wanted > t.wanted) t.wanted = me.wanted;
            }
        }
    }
    if (!waypointActive() || !native(g_whereWaypoint, wp)) {   // the game removes it on arrival
        if (g_trip.on) { float left = toGo(); stop(left < 100 ? "arrived" : "cancelled", left); }
        had = false; return;
    }
    memcpy(goal, wp.result, 12);
    if (!had || std::hypot(goal[0] - where[0], goal[1] - where[1]) > 5) {
        if (g_trip.on) { float left = toGo(); stop(left < 100 ? "arrived" : "new waypoint", left); } else base = before_;
        had = true; memcpy(where, goal, 8);
    }
    if (g_trip.on && !sameStyle(cfg, g_trip.cfg)) stop("switched", toGo());
    if (g_trip.on && toGo() < 15) { endTrip("arrived", toGo()); base = seen; }

    if (seen == base || (g_trip.on && seen == before_)) return;
    AcquireSRWLockShared(&g_compareLock); Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock);
    if (!c.any || (!c.why && c.shown != cfg.enabled)) return;  // not ours, or from before a switch
    if (g_trip.on && g_trip.moving) {
        if (c.via == g_trip.c.via && g_markChanges == g_trip.marks) { g_trip.reroutes++; return; }
        endTrip("rerouted", toGo());                           // other markers: from here on it is another route
    }
    if (std::hypot(c.from[0] - pos[0], c.from[1] - pos[1]) > 1000) {
        if (refused != seen) { refused = seen; say("GpsTools: drive not measured, the player is at %.0f, %.0f and the route starts at %.0f, %.0f", pos[0], pos[1], c.from[0], c.from[1]); }
        return;
    }
    g_trip = Trip{}; g_trip.on = true; g_trip.marks = g_markChanges; g_trip.c = c; g_trip.cfg = cfg; memcpy(g_trip.goal, goal, 8); memcpy(g_trip.last, pos, 8);
}
