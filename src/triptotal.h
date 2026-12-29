// What is left of the whole trip: metres by road and about how long that takes, for the window on the map and the list on the screen.
// Included by plugin.cpp only. The map's update and the tick use it; nothing here changes a route.
#pragma once

// Metres of the route line that are left from a place, -1 when it is not on the line or the line is not whole.
float lineLeft(const float me[2]) {
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return -1;
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n >= kMostRoutePoints) return -1;      // full: the rest is missing
    std::vector<float> p(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, p.size() * 4); if (at<uint32_t>(slot, kRouteCount) != n || memcmp(p.data(), slot + kRoutePoints, 16)) return -1;
    float all = 0; std::vector<float> gone(n); for (uint32_t i = 1; i < n; i++) { const float d = std::hypot(p[i * 4] - p[i * 4 - 4], p[i * 4 + 1] - p[i * 4 - 3]); if (!(d < 5000)) return -1; gone[i] = all += d; }
    float best = 60, at_ = -1;
    for (uint32_t i = 0; i + 1 < n && gone[i] < 400; i++) {      // the game takes away what was driven, so it is near the beginning
        const float *a = &p[i * 4], dx = a[4] - a[0], dy = a[5] - a[1], l = dx * dx + dy * dy; float t = l > 0 ? ((me[0] - a[0]) * dx + (me[1] - a[1]) * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float d = std::hypot(a[0] + t * dx - me[0], a[1] + t * dy - me[1]) + gone[i] * 0.02f; if (d < best) { best = d; at_ = gone[i] + t * (gone[i + 1] - gone[i]); }
    }
    return at_ < 0 ? -1 : all - at_;
}
// Some places have no road to them, like a stand on a square: the line then ends on the road beside it, and that is as near as a car gets.
bool roadEndsHere(const float me[2], const float end[2]) {
    const float left = lineLeft(me); if (left < 0 || left > 30 || std::hypot(me[0] - end[0], me[1] - end[1]) > 200) return false;
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr; const uint32_t n = slot ? at<uint32_t>(slot, kRouteCount) : 0; if (n < 2 || n >= kMostRoutePoints) return false;
    float last[2]; memcpy(last, slot + kRoutePoints + size_t(n - 1) * 16, 8); return std::hypot(me[0] - last[0], me[1] - last[1]) < 30;
}
// How much longer a trip really takes than its roads say: traffic, red lights, the way the player drives. Learned while driving, for the player and for auto drive apart, and
// forgotten when the game closes. It begins with a minute's worth of the first guess, and what was long ago counts for less.
constexpr float kPaceTrust = 60, kPaceKeeps = 300, kAutoPace = 3;      // seconds; seconds; auto drive waits for lights and keeps to the limits
struct Pace { float took = 0, should = 0; }; SRWLOCK g_paceLock = SRWLOCK_INIT; Pace g_pace[2];
float paceNow(bool drives) {
    AcquireSRWLockShared(&g_paceLock); const Pace p = g_pace[drives]; ReleaseSRWLockShared(&g_paceLock);
    const float f = (p.took + kPaceTrust * (drives ? kAutoPace : 1)) / (p.should + kPaceTrust); return f < 0.6f ? 0.6f : f > 8 ? 8 : f;
}
void paceTick() {
    static unsigned looked; static uint64_t before, still; static float last[2]; const uint64_t now = GetTickCount64();
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); if (!me.n || me.n == looked) return; looked = me.n;
    const float dt = float(me.at - before) / 1000, step = std::hypot(me.pos[0] - last[0], me.pos[1] - last[1]); before = me.at; memcpy(last, me.pos, 8); if (step > 0.5f * dt) still = now;
    if (!(dt > 0 && dt < 1) || step > 100 * dt || !me.vehicle || g_demoSkips || me.wanted > 0 || !still || now - still > 45000 || !waypointActive() || inMission() || scripted()) return;      // parked is not driving, and a chase is not a trip
    AcquireSRWLockShared(&g_compareLock); const Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock); const Stats& s = c.shown ? c.mine : c.game; if (!c.any || !s.length) return;
    const float should = step * float(driveSeconds(s)) / float(s.length), keep = std::exp(-dt / kPaceKeeps);
    AcquireSRWLockExclusive(&g_paceLock); Pace& p = g_pace[g_drive]; p.took = p.took * keep + dt; p.should = p.should * keep + should; ReleaseSRWLockExclusive(&g_paceLock);
}
// `more`: the route does not go past all the stops yet, so it is longer than this. False when there is no route that fits these places.
bool tripLeft(const float end[2], size_t stops, const float* me, float& metres, float& seconds, bool& more) {
    AcquireSRWLockShared(&g_compareLock); const Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock); const bool on = stopsShown();
    if (!on || !c.any || (!c.why && !c.shown) || std::hypot(c.to[0] - end[0], c.to[1] - end[1]) > 50) return false;
    if (stops ? !c.stops || c.via < 1 || size_t(c.via) > stops : c.stops && c.via) return false;      // of before the last change
    const Stats& s = c.shown ? c.mine : c.game; if (!s.length) return false;
    metres = float(s.length); seconds = float(driveSeconds(s)) * paceNow(g_drive); more = size_t(c.via) < stops;
    if (me && std::hypot(me[0] - c.from[0], me[1] - c.from[1]) > 60) { const float left = lineLeft(me); if (left < 0 || left > metres * 1.15f + 100) return false; seconds *= std::fmin(1.f, left / metres); metres = left; }      // on the way already
    return true;
}
std::string tripText(float metres, float seconds, bool more) {
    char t[64], d[24]; if (metres < 995) snprintf(d, sizeof d, "%d m", int(metres / 10 + 0.5f) * 10); else snprintf(d, sizeof d, "%.1f km", metres / 1000);
    if (more) snprintf(t, sizeof t, "over %s", d); else if (seconds < 45) snprintf(t, sizeof t, "%s, under a min", d); else snprintf(t, sizeof t, "%s, about %d min", d, int(seconds / 60 + 0.5f));
    return t;
}
// For the list on the screen, once a second while there is a route: "gps_tools:trip", the text.
void tripTotalTick() {
    static uint64_t next; const uint64_t now = GetTickCount64(); if (now < next || g_step || g_host->size < sizeof(Host) || !g_host->emit) return;
    next = now + 1000; AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    float end[3], metres, seconds; bool more; if (!me.n || !waypointAt(end) || !tripLeft(end, stopsNow().size(), me.pos, metres, seconds, more)) return;
    const std::string t = "\"" + tripText(metres, seconds, more) + "\""; Str name{"gps_tools:trip", 14}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0);
}
