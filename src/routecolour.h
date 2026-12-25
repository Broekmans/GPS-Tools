// The line of a route with stops on the map and the minimap: the part to each stop has the colour of that stop's pin or icon, the part to the end that of its icon or its own.
// The game turns a route into points once and draws them every frame, from a small object with a colour, a first point and a count. We look at the
// points when they are ready, and then have the game draw the line in parts, each from a copy of that object. The game's own data stays as it is.
// Included by plugin.cpp only. Both hooks run on the game's drawing threads.
#pragma once

constexpr uint32_t kLineDraw = 0x226ABE0;         // void(lines, 3 textures, float, bool). lines: +0x10 the objects being made, +0x20 those being drawn, +0x28 their number
constexpr uint32_t kLineReady = 0x2267DB3;        // the call that closes the point buffer
constexpr uint32_t kCloseBuffer = 0x4E8ABD0;      // void(buffer): +0 the points, +0xC their size in bytes
constexpr uint32_t kLineSize = 0xA8, kLinesSize = 0x58;      // a line: +0 colour, +0x10 colour of its edge, +0x30 half its width in metres, +0x38 length, +0x60 first point, +0x70 points, +0x74 and +0x84 points of the bits before and after it, +0xA4 1: draw it
const uint8_t kLineDrawCode[8] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54}, kLineReadyCode[8] = {0xC5, 0xF8, 0x77, 0xE8, 0x18, 0x2E, 0xC2, 0x02};
const uint8_t kLineCountCode[17] = {0x8B, 0x45, 0x48, 0x41, 0x89, 0x44, 0x24, 0x70, 0x41, 0xC7, 0x44, 0x24, 0x60, 0, 0, 0, 0};      // at 0x2267D10: where the frame of the making function has the count
const uint8_t kLineLinesCode[6] = {0x4D, 0x8B, 0x46, 0x20, 0x49, 0x0F};      // at 0x226AE04: the drawing takes its objects from +0x20

constexpr uint32_t kLineHalf = 0x30; const float kMapThick[4] = {1, 1.75f, 2.5f, 4};      // 3.5 m to each side of its own: 2 pixels with a city on the screen
bool mapOpen() { const uint64_t seen = g_mapSeen, now = GetTickCount64(); return seen && (now < seen || now - seen < 250); }      // the minimap is drawn by the same function
struct LinePart { uint32_t first, count, handle; int n; };      // to which stop, handle 0: the end. Its colour is looked up when it is drawn
struct LineParts { uint32_t points = 0; float length = 0, saturation = 1, value = 0.6f; int n = 0; LinePart part[kMaxStops + 1]; };
SRWLOCK g_lineLock = SRWLOCK_INIT; LineParts g_lineParts[4]; unsigned g_linePartsNext;      // the last few, as the game draws the previous one until the next is ready
SRWLOCK g_lineStopsLock = SRWLOCK_INIT; std::vector<Marker> g_lineStops;            // the stops the last route goes past: it may have to leave out some
void lineStops(const std::vector<Marker>& v) { AcquireSRWLockExclusive(&g_lineStopsLock); g_lineStops = v; ReleaseSRWLockExclusive(&g_lineStopsLock); }

// The point of the line where it passes each place, in their order: the one with the least distances altogether.
std::vector<uint32_t> lineSplits(const std::vector<Dir>& line, const std::vector<Dir>& places) {
    const size_t n = line.size(), m = places.size(); std::vector<uint32_t> at(m); if (!n || !m) return at;
    std::vector<double> cost(n, 0); std::vector<uint32_t> from(n * m);
    for (size_t k = 0; k < m; k++) {
        double best = 1e300; uint32_t which = 0;
        for (size_t i = 0; i < n; i++) { if (cost[i] < best) { best = cost[i]; which = uint32_t(i); } const double x = line[i].x - places[k].x, y = line[i].y - places[k].y; from[k * n + i] = which; cost[i] = best + x * x + y * y; }
    }
    uint32_t i = 0; for (size_t k = 1; k < n; k++) if (cost[k] < cost[i]) i = uint32_t(k);
    for (size_t k = m; k-- > 0;) { at[k] = i; i = from[k * n + i]; }
    return at;
}
// The edge of the line is its colour with other strengths, as the game does it.
void lineEdge(const float c[4], float saturation, float value, float out[4]) {
    const float top = std::fmax(c[0], std::fmax(c[1], c[2])), low = std::fmin(c[0], std::fmin(c[1], c[2])), s = top > 0 ? (top - low) / top : 0, s2 = std::fmin(1.f, s * saturation), v2 = std::fmin(1.f, top * value);
    for (int k = 0; k < 3; k++) out[k] = v2 * (1 - (top > low ? s2 * (top - c[k]) / (top - low) : 0));
    out[3] = 1;
}

// The stops the route really goes past, and which part of the line leads to which one.
std::vector<Marker> passedStops() {
    std::vector<Marker> stops; if (stopsShown()) stops = stopsNow(); if (stops.empty()) return stops;
    AcquireSRWLockShared(&g_lineStopsLock); const std::vector<Marker> passed = g_lineStops; ReleaseSRWLockShared(&g_lineStopsLock);
    for (size_t i = 0; i < stops.size();) { bool in = false; for (const Marker& p : passed) in |= std::hypot(p.x - stops[i].x, p.y - stops[i].y) < 1; if (in) i++; else stops.erase(stops.begin() + i); }
    return stops;
}
void splitLine(const std::vector<Dir>& way, const std::vector<Marker>& stops, LineParts& p) {
    const uint32_t n = uint32_t(way.size()); std::vector<Dir> places; for (const Marker& m : stops) places.push_back({m.x, m.y});
    const std::vector<uint32_t> split = lineSplits(way, places); uint32_t first = 0;
    for (size_t k = 0; k <= stops.size() && p.n <= int(kMaxStops); k++) {
        const bool end = k == stops.size(); const uint32_t last = end ? n - 1 : split[k]; if (last <= first) continue;      // the game leaves out what we have passed
        LinePart& q = p.part[p.n++]; q.first = first; q.count = std::min(last - first + 2, n - first); q.handle = end ? 0 : stops[k].handle; q.n = end ? 0 : stops[k].n; first = last;      // it draws one piece less than there are points; one too many disappears under the next part
    }
}

void lineReady(const uint8_t* buffer) {
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.lineColours; ReleaseSRWLockShared(&g_cfgLock); if (!stopsShown()) return;      // without the colours too: the thickness needs to know our line
    std::vector<Marker> stops = stopsNow();                                         // none: the whole line leads to the end, and has the colour of its icon
    const uint8_t* frame = buffer + 0x60; const float* points = at<const float*>(buffer, 0); const uint8_t *slot = at<const uint8_t*>(frame, 0x180), *lines = at<const uint8_t*>(frame, 0x1A0);
    if (!points || !lines || !slot) return;
    const uint8_t* line = at<const uint8_t*>(lines, 0x10); if (!line || at<const uint8_t*>(frame, 0x130) != line || slot[kSlotType] != 4) return;      // the first one: the waypoint's
    const uint32_t n = at<uint32_t>(line, 0x70), size = at<uint32_t>(buffer, 0xC);      // not the count in the frame: for the dotted bit to a place off the road the game starts that from 0 again
    static std::atomic<int> parts{-1}; static std::atomic<uint64_t> told{0}; const uint64_t now = GetTickCount64(); auto plain = [&](const char* why) { if (on && parts != -2 && now - told > 2000) { parts = -2; told = now; say("GpsTools: the route line keeps one colour, %s (%u points, %u bytes, %zu stops)", why, n, size, stops.size()); } };
    if (n < 2 || uint64_t(n) * 0x20 > size || line[0xA4] != 1 || at<uint32_t>(line, 0x60)) { plain("it is not what this mod expects"); return; }
    LARGE_INTEGER t0, t1, hz; QueryPerformanceCounter(&t0);
    stops = passedStops();
    std::vector<Dir> way(n); for (uint32_t i = 0; i < n; i++) way[i] = {points[i * 8], points[i * 8 + 1]};
    float saturation = 1, value = 0.6f; { const uint8_t* styles = at<const uint8_t*>(frame, 0xF8); const uint64_t which = at<uint64_t>(frame, 0x58); if (styles && which < 4 * 0x38) { const float s = at<float>(styles, which + 0xA8), v = at<float>(styles, which + 0xAC); if (s >= 0 && s <= 4 && v >= 0 && v <= 4) { saturation = s; value = v; } } }
    LineParts p; p.saturation = saturation; p.value = value; p.points = n; p.length = at<float>(line, 0x38); splitLine(way, stops, p);
    AcquireSRWLockExclusive(&g_lineLock); g_lineParts[g_linePartsNext++ % 4] = p; ReleaseSRWLockExclusive(&g_lineLock);
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&hz);
    if (on && parts != p.n && now - told > 2000) { parts = p.n; told = now; const float* c = reinterpret_cast<const float*>(line); say("GpsTools: the route line has %u points in %d colours, from %.0f, %.0f (%.2f ms; its own colour is %.2f %.2f %.2f)", n, p.n, way[0].x, way[0].y, double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart), c[0], c[1], c[2]); }
}
void readyHook(uint8_t* buffer) { lineReady(buffer); reinterpret_cast<void (*)(void*)>(g_base + kCloseBuffer)(buffer); }      // the points are gone after this

using LineDraw = void (*)(const uint8_t*, void*, void*, void*, float, bool);
LineDraw g_lineDraw;
void drawHook(const uint8_t* lines, void* a, void* b, void* c, float f, bool g) {
    LineParts p; const uint8_t* real = at<const uint8_t*>(lines, 0x20);
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.lineColours && g_cfg.enabled; const int outline = g_cfg.enabled && mapOpen() ? g_cfg.outline & 3 : 0; const float thick = g_cfg.enabled && g_cfg.mapLine > 0 && mapOpen() ? kMapThick[g_cfg.mapLine & 3] : 1; ReleaseSRWLockShared(&g_cfgLock);
    if ((on || outline || thick > 1) && real && at<uint16_t>(lines, 0x28) == 4 && real[0xA4] == 1) {
        const uint32_t n = at<uint32_t>(real, 0x70); const float length = at<float>(real, 0x38);
        AcquireSRWLockShared(&g_lineLock); for (unsigned k = 0; k < 4; k++) { const LineParts& q = g_lineParts[(g_linePartsNext + 3 - k) % 4]; if (q.n && q.points == n && q.length == length) { p = q; break; } } ReleaseSRWLockShared(&g_lineLock);
    }
    if (p.n && !on) { p.n = 1; p.part[0] = {0, p.points, 0, 0}; }                 // only thicker
    if (p.n < 1 || (thick == 1 && !outline && p.n == 1 && !tintOf(p.part[0].handle, p.part[0].n))) { g_lineDraw(lines, a, b, c, f, g); return; }
    alignas(16) uint8_t copy[kLinesSize + 8], line[4 * kLineSize]; memcpy(copy, lines, kLinesSize); const void* mine = line; memcpy(copy + 0x20, &mine, 8);
    auto put = [&](uint32_t where, uint32_t v) { memcpy(line + where, &v, 4); };
    for (int k = 0; k < p.n; k++) {
        const LinePart& q = p.part[k]; const bool last = k == p.n - 1; memcpy(line, real, sizeof line);
        put(0x60, q.first); put(0x70, q.count); if (k) put(0x74, 0); if (!last) put(0x84, 0);
        if (thick > 1) { float half; memcpy(&half, line + kLineHalf, 4); if (half > 0.01f && half < 1000) { half *= thick; memcpy(line + kLineHalf, &half, 4); } }
        if (const uint32_t tint = !on ? 0 : tintOf(q.handle, q.n)) { float colour[4], edge[4]; for (int b = 0; b < 4; b++) colour[b] = float(tint >> (8 * b) & 0xFF) / 255; lineEdge(colour, p.saturation, p.value, edge); memcpy(line, colour, 12); memcpy(line + 0x10, edge, 12); }
        if (!last) for (int i = 1; i < 4; i++) line[i * kLineSize + 0xA4] = 0;      // the other routes once, above ours as always
        g_lineDraw(copy, a, b, c, f, g);
    }
    if (outline) {                                // the whole line once more, dark and a little wider. Last: the game does not draw over what is there already, so of this only the edge is seen
        memcpy(line, real, sizeof line); float half; memcpy(&half, line + kLineHalf, 4); const float dark[3] = {0.05f, 0.06f, 0.09f}; static const float wider[4][2] = {{0, 0}, {1, 0.05f}, {2, 0.1f}, {3.5f, 0.15f}};
        if (half > 0.01f && half < 1000) { half *= thick; half += wider[outline][0] + half * wider[outline][1]; memcpy(line + kLineHalf, &half, 4); memcpy(line, dark, 12); memcpy(line + 0x10, dark, 12); for (int i = 1; i < 4; i++) line[i * kLineSize + 0xA4] = 0; g_lineDraw(copy, a, b, c, f, g); }
    }
}
