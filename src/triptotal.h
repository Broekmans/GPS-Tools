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
// `more`: the route does not go past all the stops yet, so it is longer than this. False when there is no route that fits these places.
bool tripLeft(const float end[2], size_t stops, const float* me, float& metres, float& seconds, bool& more) {
    AcquireSRWLockShared(&g_compareLock); const Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock); const bool on = stopsShown();
    if (!on || !c.any || (!c.why && !c.shown) || std::hypot(c.to[0] - end[0], c.to[1] - end[1]) > 50) return false;
    if (stops ? !c.stops || c.via < 1 || size_t(c.via) > stops : c.stops && c.via) return false;      // of before the last change
    const Stats& s = c.shown ? c.mine : c.game; if (!s.length) return false;
    metres = float(s.length); seconds = float(driveSeconds(s)); more = size_t(c.via) < stops;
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
