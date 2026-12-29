// Red wanted areas. When the player loses the police, the game keeps "heat" in the area for a while and draws it red on the map. It writes that
// down as crimes in a record per character: each crime has a kind, a faction, an end on the game's clock, and a circle or a few outlines.
// Read once a second under the game's own lock and never written; the route search charges extra for every metre of road inside.
// While the player has stars and is out of sight, the police search in a circle instead. The game keeps that one for its map in a fixed place;
// the police incident it belongs to has a flag that says whether they are searching. The game leaves both behind after a chase, with phase 0.
// Included by plugin.cpp only, after the road network.
#pragma once

constexpr uint32_t kRecords = 0x99AB288, kRecordLock = 0x92C73E8, kPlayerPed = 0xAB56E38, kGameClock = 0xAB5CDC0;
constexpr uint32_t kLock = 0x4B40, kUnlock = 0x4D9DAB0, kFactionIs = 0x2EB220, kClockNow = 0x5351DC0;      // void(lock) twice; bool(faction, type, false); uint32_t(clock, first year)
struct HeatCode { uint32_t at; uint8_t n, code[16]; };
const HeatCode kHeatCode[] = {                    // the game's own code for the same question: whether a point is in such an area
    {0x5475F9C, 11, {0x48, 0x83, 0xEC, 0x58, 0x4C, 0x8B, 0x25, 0xE1, 0x52, 0x53, 0x04}}, {0x2EB2FC, 8, {0xC5, 0xF8, 0x28, 0x89, 0, 1, 0, 0}}, {0x51ACC36, 8, {0x83, 0xB9, 0xD0, 0, 0, 0, 0, 0x74}},
    {0x51ACC6E, 6, {0x8B, 0x8E, 0xE8, 0, 0, 0}}, {0x556B7F4, 4, {0x48, 0x8B, 0x71, 0x18}}, {0x4EA89E0, 4, {0x0F, 0xB7, 0x71, 0x10}}, {0x5476002, 7, {0x48, 0x8D, 0x1D, 0xDF, 0x13, 0xE5, 0x03}},
    {0x113F6E1, 7, {0x48, 0x8B, 0x3D, 0x50, 0x77, 0xA1, 0x09}}, {kFactionIs, 16, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x44, 0x89, 0xC3, 0x89, 0xD6, 0xE8, 0x5D}},
    {kClockNow, 16, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0x22, 0, 0, 0, 0x48, 0x83}}, {kLock, 16, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C, 0x48}},
    {kUnlock, 10, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8}}};

constexpr uint32_t kIncidents = 0xA02CEB8, kSearchCircle = 0x74F6A40;      // the circle: x, y, z, nothing, radius
constexpr uint32_t kIncidentCentre = 0x2AD0, kIncidentState = 0x2B58, kIncidentPhase = 0xB22C, kIncidentFlags = 0xB26C, kSearching = 0x80000000;
const HeatCode kSearchCode[] = {                  // walks the incidents; clears the circle; uses an incident's flag and centre; its phase, for how long a search has lasted
    {0x6CD23A, 11, {0x48, 0x8B, 0x1D, 0x77, 0xFC, 0x95, 0x09, 0x83, 0x7B, 0x0C, 0}}, {0x59F224E, 10, {0xC7, 0x05, 0xF8, 0x47, 0xB0, 0x01, 0, 0, 0, 0}}, {0x59F2258, 8, {0xC5, 0xF8, 0x29, 0x05, 0xE0, 0x47, 0xB0, 0x01}},
    {0x2F4E697, 6, {0x8A, 0x96, 0x6F, 0xB2, 0, 0}}, {0x2F4E6A2, 8, {0xC5, 0xF8, 0x28, 0x86, 0xD0, 0x2A, 0, 0}}, {0x2F4DF44, 7, {0x83, 0xB9, 0x2C, 0xB2, 0, 0, 1}}};

constexpr float kHeatCost = 250;                  // for a metre inside, in the game's units: 23 metres through town. On the real map this goes round wherever that is possible within the limits
constexpr float kHeatRoom = 2.5f;                 // and how much longer a route may get for every metre of it on the game's own route
SRWLOCK g_heatLock = SRWLOCK_INIT; std::vector<HeatArea> g_heat; unsigned g_heatVersion = 0;      // written by the tick, read by the search
struct { std::atomic<unsigned> version{0}; std::atomic<bool> mattered{false}; } g_heatUsed;       // by the last route: which areas, and whether they may have changed it
std::atomic<bool> g_heatRedraw{false}; bool g_heatWorks, g_searchWorks;

void heatInit() {
    g_heatWorks = true; for (const HeatCode& c : kHeatCode) g_heatWorks &= !memcmp(g_base + c.at, c.code, c.n);
    if (!g_heatWorks) hostLog(3, "GpsTools: the game keeps its wanted areas differently (or another mod changed that), routes do not avoid them");
    g_searchWorks = true; for (const HeatCode& c : kSearchCode) g_searchWorks &= !memcmp(g_base + c.at, c.code, c.n);
    if (!g_searchWorks) hostLog(3, "GpsTools: the game keeps the circle where the police search differently (or another mod changed that), routes do not avoid it");
}

// The game's hash table: groups of 16 entries, first a byte for each (negative: empty), then the entries of 16 bytes, a number and a pointer.
template <class F> void eachEntry(const uint8_t* table, F f) {
    const uint32_t groups = at<uint32_t>(table, 0); const uint8_t* g = at<const uint8_t*>(table, 8); if (!g || groups > 4096) return;
    for (uint32_t i = 0; i < groups * 16; i++) { const uint8_t* at_ = g + size_t(i >> 4) * 0x110; if (int8_t(at_[i & 15]) >= 0) if (const uint8_t* v = at<const uint8_t*>(at_, 0x18 + (i & 15) * 16)) f(at<uint32_t>(at_, 0x10 + (i & 15) * 16), v); }
}
void addCrime(const uint8_t* c, uint32_t now, std::vector<HeatArea>& out) {
    const uint32_t end = at<uint32_t>(c, 0xE8), n = at<uint32_t>(c, 4); if (!at<uint32_t>(c, 0xD0) || (end && int32_t(end - now) <= 0) || n > 64) return;
    auto add = [&](HeatArea& a) {
        for (int i = 0; i < 2; i++) if (!(std::fabs(a.low[i]) < 30000 && std::fabs(a.high[i]) < 30000 && a.low[i] < a.high[i])) return;
        for (const HeatArea& o : out) if (o == a) return;      // several crimes in the same place
        if (out.size() < 64) out.push_back(std::move(a));
    };
    if (!n) { HeatArea a{}; a.x = at<float>(c, 0x100); a.y = at<float>(c, 0x104); a.r = at<float>(c, 0x110); if (!(a.r > 1)) return; a.low[0] = a.x - a.r; a.low[1] = a.y - a.r; a.high[0] = a.x + a.r; a.high[1] = a.y + a.r; add(a); return; }
    const uint8_t* list = at<const uint8_t*>(c, 8); if (!list) return;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t* place = at<const uint8_t*>(list, i * 8); const uint8_t* shape = place ? at<const uint8_t*>(place, 0) : nullptr; const uint8_t* line = shape ? at<const uint8_t*>(shape, 0x18) : nullptr; if (!line) continue;
        const uint8_t* p = at<const uint8_t*>(line, 8); const uint32_t points = at<uint16_t>(line, 0x10); if (!p || points < 3 || points > 4096) continue;
        HeatArea a{}; memcpy(a.low, shape + 0x90, 8); memcpy(a.high, shape + 0xA0, 8); for (uint32_t k = 0; k < points; k++) a.edge.push_back({at<float>(p, k * 16), at<float>(p, k * 16 + 4)});
        add(a);
    }
}
std::vector<HeatArea> readHeat() {
    std::vector<HeatArea> out; const uint8_t* me = at<const uint8_t*>(g_base, kPlayerPed); if (!me) return out;
    const uint32_t now = reinterpret_cast<uint32_t (*)(const void*, int)>(g_base + kClockNow)(g_base + kGameClock, 1970);
    reinterpret_cast<void (*)(void*)>(g_base + kLock)(g_base + kRecordLock);
    if (const uint8_t* all = at<const uint8_t*>(g_base, kRecords)) {
        const uint8_t *items = at<const uint8_t*>(all, 0), *use = at<const uint8_t*>(all, 0x28); const uint32_t size = at<uint32_t>(all, 8), n = at<uint32_t>(all, 0xC), mask = at<uint32_t>(all, 0x30);
        if (items && use && size >= 0x68 && n <= 0x1FFFF) for (uint32_t i = 0; i < n; i++) {
            if (~at<uint32_t>(use, size_t(i) * 4) & mask) continue;                              // a free place
            const uint8_t* r = items + size_t(i) * size; if ((at<uint64_t>(r, 8) & ~15ull) != uint64_t(me)) continue;
            eachEntry(r + 0x58, [&](uint32_t, const uint8_t* whom) { eachEntry(whom, [&](uint32_t faction, const uint8_t* crimes) {
                if (!reinterpret_cast<bool (*)(uint32_t, uint32_t, bool)>(g_base + kFactionIs)(faction, 0, false)) return;      // 0: the police
                const uint32_t count = at<uint32_t>(crimes, 4); const uint8_t* list = at<const uint8_t*>(crimes, 8); if (!list || count > 1024) return;
                for (uint32_t k = 0; k < count; k++) if (const uint8_t* c = at<const uint8_t*>(list, k * 8)) addCrime(c, now, out);
            }); });
        }
    }
    reinterpret_cast<void (*)(void*)>(g_base + kUnlock)(g_base + kRecordLock); return out;
}

// The circle where the police search now, for a player with stars who is out of sight.
bool readSearch(HeatArea& a) {
    const uint8_t* all = at<const uint8_t*>(g_base, kIncidents); if (!all) return false; const float* c = reinterpret_cast<const float*>(g_base + kSearchCircle);
    const uint8_t *items = at<const uint8_t*>(all, 0), *use = at<const uint8_t*>(all, 0x28); const uint32_t size = at<uint32_t>(all, 8), n = at<uint32_t>(all, 0xC), mask = at<uint32_t>(all, 0x30);
    if (!items || !use || size < kIncidentFlags + 4 || n > 0x1FFFF || !(std::fabs(c[0]) < 30000 && std::fabs(c[1]) < 30000 && c[4] > 1 && c[4] < 10000)) return false;
    for (uint32_t i = 0; i < n; i++) {
        if (~at<uint32_t>(use, size_t(i) * 4) & mask) continue; const uint8_t* p = items + size_t(i) * size;
        if (at<uint32_t>(p, kIncidentState) != 1 || !at<uint32_t>(p, kIncidentPhase) || !(at<uint32_t>(p, kIncidentFlags) & kSearching) || !(std::hypot(at<float>(p, kIncidentCentre) - c[0], at<float>(p, kIncidentCentre + 4) - c[1]) < 1)) continue;
        a = HeatArea{}; a.x = c[0]; a.y = c[1]; a.r = c[4]; for (int k = 0; k < 2; k++) { a.low[k] = c[k] - a.r; a.high[k] = c[k] + a.r; } return true;
    }
    return false;
}

// Places where auto drive could not get through, like a closed barrier. Only for this drive, never on disk. A road past one costs as much as a long way round.
std::vector<Dir> g_shut; constexpr float kShutMetres = 500;      // under g_heatLock
void shutRoads(World& w) {
    std::vector<Dir> shut; AcquireSRWLockShared(&g_heatLock); shut = g_shut; ReleaseSRWLockShared(&g_heatLock); if (shut.empty()) return; if (w.heat.empty()) w.heat.assign(w.edgeCount, 0);
    for (uint32_t j = 0; j < w.junctionCount; j++) { const Junction& a = w.junctions[j]; if (uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
        for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) { const uint32_t t = w.edges[i].target >> 16; if (t >= w.junctionCount) continue; const Junction& b = w.junctions[t]; const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
            for (const Dir& s : shut) { float f = l > 0 ? ((s.x - a.x) * dx + (s.y - a.y) * dy) / l : 0; f = f < 0 ? 0 : f > 1 ? 1 : f; if (std::hypot(a.x + f * dx - s.x, a.y + f * dy - s.y) < 6) { w.heat[i] += kShutMetres; break; } } } }
}
// For every route anew: the game ties the start and end of each request into the roads around them.
void heatRoads(bool on, bool own) {
    std::vector<HeatArea> areas; AcquireSRWLockShared(&g_heatLock); g_heatUsed.version = g_heatVersion; if (on) areas = g_heat; ReleaseSRWLockShared(&g_heatLock);
    if (own) for (const HeatArea& a : avoidNow()) areas.push_back(a);
    heatMetres(g_world, areas); shutRoads(g_world);
}

// Whether an area lies so close to these routes that they may have gone round it.
bool heatNear(const Route& a, const Route& b) {
    float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (const Route* r : {&a, &b}) for (const Step& s : r->steps) { const Junction& j = g_world.junctions[s.junction]; low[0] = std::fmin(low[0], j.x); low[1] = std::fmin(low[1], j.y); high[0] = std::fmax(high[0], j.x); high[1] = std::fmax(high[1], j.y); }
    bool near_ = false; AcquireSRWLockShared(&g_heatLock); for (const HeatArea& h : g_heat) near_ |= h.low[0] < high[0] + 300 && h.high[0] > low[0] - 300 && h.low[1] < high[1] + 300 && h.high[1] > low[1] - 300; ReleaseSRWLockShared(&g_heatLock); return near_;
}

// Once a second. A new or vanished area draws the route again if that can change it, but not while the police see the player and not over and over.
void heatTick() {
    static uint64_t next, changed, drawn; const uint64_t now = GetTickCount64(); if ((!g_heatWorks && !g_searchWorks) || now < next) return; next = now + 1000;
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.heat && g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock);
    AcquireSRWLockShared(&g_playerLock); const int stars = g_player.n ? g_player.wanted : 0; ReleaseSRWLockShared(&g_playerLock);
    std::vector<HeatArea> is = on && g_heatWorks ? readHeat() : std::vector<HeatArea>(); HeatArea circle{}; const bool search = on && g_searchWorks && stars > 0 && readSearch(circle);
    static bool was_; if (search != was_) { was_ = search; if (search) say("GpsTools: the police search within %.0f m of %.0f, %.0f", circle.r, circle.x, circle.y); else say("GpsTools: the police search no longer"); }
    if (search) is.push_back(circle);
    if (!(is == g_heat)) {
        const size_t was = g_heat.size(), n = is.size(); AcquireSRWLockExclusive(&g_heatLock); g_heat.swap(is); g_heatVersion++; ReleaseSRWLockExclusive(&g_heatLock); changed = now;
        if (n != was) { if (n) { float x = 0, y = 0; for (const HeatArea& a : g_heat) { x = (a.low[0] + a.high[0]) / 2; y = (a.low[1] + a.high[1]) / 2; } say("GpsTools: %zu wanted area%s, the last one around %.0f, %.0f", n, n == 1 ? "" : "s", x, y); } else say("GpsTools: no wanted areas"); }
    }
    if (!on || !changed || (stars > 0 && !search) || now - changed < 2000 || (drawn && now - drawn < 20000) || g_step) return;
    changed = 0; if (g_heatUsed.version == g_heatVersion) return;                               // the last route knew them already
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return;
    bool matters = g_heatUsed.mattered; const uint32_t n = at<uint32_t>(slot, kRouteCount); float inside = 0; if (n < 2 || n > kMostRoutePoints) return;
    for (uint32_t i = 0; i + 1 < n && !matters; i++) {
        const float x = at<float>(slot, kRoutePoints + size_t(i) * 16), y = at<float>(slot, kRoutePoints + size_t(i) * 16 + 4), dx = at<float>(slot, kRoutePoints + size_t(i) * 16 + 16) - x, dy = at<float>(slot, kRoutePoints + size_t(i) * 16 + 20) - y, l = std::hypot(dx, dy);
        if (!(l < 5000)) return; for (const HeatArea& a : g_heat) if (a.has(x + dx / 2, y + dy / 2)) { inside += l; break; } matters = inside > 50;
    }
    if (matters) { drawn = now; g_heatRedraw = true; }
}
