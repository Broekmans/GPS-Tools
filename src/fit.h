// A place held with the mouse on the open map becomes a stop where it costs the least extra driving; the other places keep their order and the end stays the end.
// Included by maplist.h only. First a guess by straight lines, in the same frame; then the route search says where it goes by road.
#pragma once

struct { std::vector<Marker> route; Marker place{}; size_t at = 0; int answer = -1; uint64_t asked = 0; } g_fit; SRWLOCK g_fitLock = SRWLOCK_INIT;      // guarded by the lock. route: the others, the end last; at: where it is now
bool fitBusy() { AcquireSRWLockShared(&g_fitLock); const bool is = g_fit.asked != 0; ReleaseSRWLockShared(&g_fitLock); return is; }
std::vector<Marker> rowsNow() { std::vector<Marker> v = stopsNow(); float end[3]; if (!waypointAt(end)) return {}; v.push_back({0, end[0], end[1], waypointPoi() != 0, end[2], 0}); return v; }

// The game has just put the waypoint on the place, and the old end is the last stop.
void fitEnd() {
    std::vector<Marker> rows = rowsNow(); const size_t n = rows.size(); AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); if (n < 2 || !me.n) return;
    std::vector<Dir> p{{me.pos[0], me.pos[1]}}; for (const Marker& m : rows) p.push_back({m.x, m.y});
    std::vector<std::vector<float>> d(n + 1, std::vector<float>(n + 1)); for (size_t a = 0; a <= n; a++) for (size_t b = 0; b <= n; b++) d[a][b] = std::hypot(p[a].x - p[b].x, p[a].y - p[b].y);
    const size_t at_ = leastDetour(d, n - 1).before; if (at_ + 1 < n && !setOrder(rows, movedRow(rows, int(n) - 1, int(at_)))) return;
    AcquireSRWLockExclusive(&g_fitLock); g_fit.place = rows.back(); g_fit.route = rows; g_fit.route.pop_back(); g_fit.at = at_; g_fit.answer = -1; g_fit.asked = GetTickCount64(); ReleaseSRWLockExclusive(&g_fitLock);
    say("GpsTools: a place held on the map, %.0f, %.0f, becomes number %zu of %zu", rows.back().x, rows.back().y, at_ + 1, n);
}
void fitByRoad(World& w, const float from[2]) {      // the search's part
    AcquireSRWLockShared(&g_fitLock); std::vector<Marker> all; if (g_fit.asked && g_fit.answer < 0) { all = g_fit.route; all.push_back(g_fit.place); } const uint64_t asked = g_fit.asked; const size_t at_ = g_fit.at; ReleaseSRWLockShared(&g_fitLock); if (all.empty()) return;
    std::vector<Dir> p{{from[0], from[1]}}; for (const Marker& m : all) p.push_back({m.x, m.y});
    const Detour o = leastDetour(Router::roadLengths(w, p), all.size() - 1); say("GpsTools: by road that place is best as number %zu, %.0f m extra", o.which < 0 ? at_ + 1 : o.before + 1, o.extra);
    AcquireSRWLockExclusive(&g_fitLock); if (g_fit.asked == asked) g_fit.answer = int(o.which < 0 ? at_ : o.before); ReleaseSRWLockExclusive(&g_fitLock);
}
void fitFrame() {                                 // the map's part, once there is an answer
    AcquireSRWLockExclusive(&g_fitLock); const bool done = g_fit.asked && (g_fit.answer >= 0 || GetTickCount64() - g_fit.asked > 1500); if (done) g_fit.asked = 0; const auto f = g_fit; ReleaseSRWLockExclusive(&g_fitLock);
    if (!done || f.answer < 0 || size_t(f.answer) == f.at) return;
    std::vector<Marker> want = f.route; want.insert(want.begin() + f.at, f.place); const std::vector<Marker> rows = rowsNow(); if (rows.size() != want.size()) return;      // changed by the player in the meantime
    for (size_t i = 0; i < rows.size(); i++) if (std::hypot(rows[i].x - want[i].x, rows[i].y - want[i].y) > 1) return;
    setOrder(rows, movedRow(rows, int(f.at), f.answer));
}
// Back to the route `to`, the one from before the change that was just made. That change may not be in the list yet: it waits for the new route.
bool undoTo(const SavedRoute& to) {
    if (to.places.empty()) return false;
    AcquireSRWLockExclusive(&g_fitLock); g_fit.asked = 0; ReleaseSRWLockExclusive(&g_fitLock); if (!loadRoute(to, "a place held on was no stop")) return false;
    auto& u = g_undo; if (!u.past.empty() && sameRoute(u.past.back(), to)) u.past.pop_back(); u.now = to; u.since = 0; return true;
}
