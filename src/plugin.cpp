// GpsTools: VISE plugin for game build 1.0.2.1.
// Makes the GPS prefer the route with the fewest corners over the quickest one.
//
// The game searches a graph of road junctions and leaves its answer as one label per junction. After
// that it loads the map regions along the route and turns the labels into road points. We let its
// search finish, run our own over the same graph, and replace the labels. If anything looks wrong
// the labels are left alone, so the worst case is the game's normal route.
//
// Only the route to the player's own waypoint is changed. The search does not know who asked for it, so
// a second hook looks at each GPS task just before its request is handed over, when its slot is known.
#include "router.h"
#include "iconart.h"
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <string>

namespace {
using namespace fc;

// Addresses in game_scarlett_master.exe 1.0.2.1, relative to the image base.
constexpr uint32_t kSearch = 0x531C4A0;        // void(): the junction search
constexpr uint32_t kSeedCall = 0x531C688;      // its call to kSeed
constexpr uint32_t kSeed = 0x5D8060;           // bool(graph, params, filter)
constexpr uint32_t kAllowed = 0x531D860;       // bool(filter, from, to, edge)
constexpr uint32_t kCostFn = 0x8D7ABB8;        // uint32_t(*)(cost so far, to, edge, filter)
constexpr uint32_t kParams = 0x8D7AB88;        // current request
constexpr uint32_t kLabels = 0x8D7ABE0;        // two copies of 65,000 labels
constexpr uint32_t kLabelCount = 65000;
constexpr uint32_t kPathfind = 0xA9E88C0;      // road data; +0xC30 regions, +0xB4F0 junction graph
constexpr uint32_t kHandOver = 0x2948150;      // void*(GPS task): copies its request into a search job
constexpr uint32_t kStartJob = 0x16B11F0;      // void*(job holder, request, priority), all kHandOver does
constexpr uint32_t kGpsManager = 0x7BC7E88;    // GPS manager; +0x30 its slots
constexpr uint32_t kMissionFlag = 0x9E40E38;   // byte set by MISC::SET_MISSION_FLAG
constexpr uint32_t kSlots = 4, kSlotSize = 0x2FB90, kSlotType = 0x2F990;   // type: 0 empty, 4 a map blip
constexpr uint32_t kMaxRegion = 0x12BF, kMaxRouteRegions = 200;

// The parts of the VISE host table (ABI 1.x) used here.
struct Str { const char* p; uint64_t n; };
struct ImageInfo { uint32_t size, stamp; uint64_t base; uint64_t rest[3]; };
struct Host {
    uint32_t size; uint16_t major, minor; void* ctx;
    void (*log)(void* ctx, uint32_t level, const Str* text);                        // 0x10
    int (*onTick)(void* ctx, void (*fn)(void*), void* user, uint64_t* handle);      // 0x18
    void* f20[4];
    int (*callNative)(void* ctx, uint64_t native, struct NativeCall* call);         // 0x40, from the tick
    void* f48;
    int (*findNative)(void* ctx, const Str* name, uint64_t* native);                // 0x50
    void* f58;
    int (*imageInfo)(void* ctx, ImageInfo* out);                                    // 0x60
    int (*listen)(void* ctx, const Str* event, void (*fn)(void* user, const Str* event, const Str* json), void* user, uint64_t* handle);   // 0x68, from the scripts
    void* f70;
    int (*emit)(void* ctx, const Str* event, const Str* json, uint32_t flags);      // 0x78, VISE 0.5: to the scripts
};
static_assert(offsetof(Host, imageInfo) == 0x60 && offsetof(Host, emit) == 0x78, "host layout");
struct NativeCall { uint32_t size, argCount; uint64_t zero; uint64_t args[32]; uint64_t result[4]; };
static_assert(sizeof(NativeCall) == 0x130 && offsetof(NativeCall, args) == 0x10 && offsetof(NativeCall, result) == 0x110, "native call layout");
struct PluginInfo { uint32_t size; uint16_t major, minor; Str name, version, author; };
static_assert(sizeof(PluginInfo) == 0x38, "plugin info layout");

const Host* g_host;
uint8_t* g_base;
wchar_t g_dir[MAX_PATH];

// Searches run on a game thread; the host's log is only called from the tick, and from the map while that is open as the tick stands still then.
SRWLOCK g_logLock = SRWLOCK_INIT;
constexpr unsigned kLines = 512; char g_lines[kLines][300]; unsigned g_lineHead, g_lineTail, g_linesLost;
std::atomic<bool> g_dev{false};                   // the setting DevMode: without it nothing of what the player does is written down
void addLine(const char* fmt, va_list a) {
    AcquireSRWLockExclusive(&g_logLock);
    if (g_lineHead - g_lineTail < kLines) {
        vsnprintf(g_lines[g_lineHead % kLines], sizeof g_lines[0], fmt, a);
        g_lineHead++;
    } else g_linesLost++;
    ReleaseSRWLockExclusive(&g_logLock);
}
void say(const char* fmt, ...) { if (!g_dev) return; va_list a; va_start(a, fmt); addLine(fmt, a); va_end(a); }
void fault(const char* fmt, ...) { va_list a; va_start(a, fmt); addLine(fmt, a); va_end(a); }      // something does not work: always, and never with a place in it
void hostLog(uint32_t level, const char* s) { Str t{s, strlen(s)}; if (g_host->log) g_host->log(g_host->ctx, level, &t); }
void writeLines() {
    for (;;) {
        char line[300];
        AcquireSRWLockExclusive(&g_logLock);
        const bool any = g_lineTail != g_lineHead; unsigned lost = 0;
        if (any) memcpy(line, g_lines[g_lineTail++ % kLines], sizeof line); else { lost = g_linesLost; g_linesLost = 0; }
        ReleaseSRWLockExclusive(&g_logLock);
        if (lost) { snprintf(line, sizeof line, "GpsTools: %u lines did not fit in the log", lost); hostLog(3, line); }
        if (!any) return;
        hostLog(2, line);
    }
}
#include "settings.h"

uint64_t g_cutsceneNative; std::atomic<bool> g_cutscene{false};
void switchTick(); void stopListTick(); void paceTick(); void tripTotalTick(); void summaryTick(); void robbedTick(); void parkedTick(); void nameTick();
void arrowsTick(); void heatTick(); void tripTick(bool redrawing); int g_step;       // g_step: not 0 while the waypoint is being put back
void driveTick(); void comboTick(); void demoTick();      // in drive.h and demo.h
void openListTick();      // openlist.h
void onTick(void*) {
    settingsTick();
    switchTick(); openListTick(); stopListTick(); paceTick(); tripTotalTick(); summaryTick(); robbedTick(); parkedTick(); nameTick(); demoTick(); comboTick(); driveTick();
    tripTick(g_step != 0); arrowsTick(); heatTick();
    if (g_cutsceneNative) {
        NativeCall c{}; c.size = sizeof c;
        if (g_host->callNative(g_host->ctx, g_cutsceneNative, &c) == 0) g_cutscene = (c.result[0] & 0xFF) != 0;
        else { g_cutsceneNative = 0; g_cutscene = false; hostLog(3, "GpsTools: cannot see cutscenes, going by missions and the game's own routes only"); }
    }
    writeLines();
}

template <class T> T at(const void* p, size_t o) { T v; memcpy(&v, static_cast<const uint8_t*>(p) + o, sizeof v); return v; }

bool peek(const void* from, void* to, size_t n) { SIZE_T got = 0; return from && ReadProcessMemory(GetCurrentProcess(), from, to, n, &got) && got == n; }      // false, not a crash, when the game has just given the memory back

// The road nodes and links of the regions a search needs, copied once: the game may give a region back while the search runs.
struct RoadRegion { bool tried = false; std::vector<uint8_t> nodes, links; };      // 0x34 and 0x20 bytes each
struct RoadCopies {
    const uint8_t* roads = nullptr; std::vector<RoadRegion> regions;
    void begin() { roads = at<const uint8_t*>(g_base, kPathfind); regions.clear(); regions.resize(kMaxRegion + 1); }
    const uint8_t* node(uint32_t id, const RoadRegion** region) {
        const uint32_t r = id & 0xFFFF; if (r > kMaxRegion || !roads || regions.empty()) return nullptr;
        RoadRegion& c = regions[r];
        if (!c.tried) {
            c.tried = true; uint8_t head[0x18]; const uint8_t* reg = at<const uint8_t*>(roads, 0xC30 + r * 8); if (!reg || !peek(reg, head, sizeof head)) return nullptr;
            c.nodes.resize(size_t(at<uint16_t>(head, 8)) * 0x34); if (c.nodes.empty() || !peek(at<const void*>(head, 0), c.nodes.data(), c.nodes.size())) { c.nodes.clear(); return nullptr; }
            size_t n = 0; for (size_t i = 0; i < c.nodes.size(); i += 0x34) { const int first = at<int16_t>(&c.nodes[i], 0x26); if (first >= 0) n = std::max(n, size_t(first) + c.nodes[i + 0x2C]); }
            c.links.resize(n * 0x20); if (n && !peek(at<const void*>(head, 0x10), c.links.data(), c.links.size())) c.links.clear();
        }
        *region = &c; const size_t i = size_t(id >> 16) * 0x34; return i < c.nodes.size() ? &c.nodes[i] : nullptr;
    }
    static bool link(const RoadRegion* r, int i, uint32_t& to) { if (i < 0 || size_t(i) * 0x20 >= r->links.size()) return false; to = at<uint32_t>(&r->links[size_t(i) * 0x20], 4); return true; }      // the node it leads to
};

struct GameWorld : World {
    const uint8_t* roads = nullptr; mutable RoadCopies copies;
    uint8_t filter[0x18] = {};
    uint32_t (*costFn)(uint32_t, const Junction*, const Edge*, const void*) = nullptr;
    std::vector<Dir> dirs; std::vector<uint8_t> known; const Edge* knownFor = nullptr;

    bool allowed(const Junction& from, const Junction& to, const Edge& e, bool lenient) override {
        auto fn = reinterpret_cast<bool (*)(const void*, const Junction*, const Junction*, const Edge*)>(g_base + kAllowed);
        if (fn(filter, &from, &to, &e) || (opened(to) && fn(filter, &to, &to, &e))) return true;
        // At real junctions the game's search looks one edge further and only checks the lanes here.
        if (!lenient || (filter[0] & 2) || !(to.edgeCount >= 3 || (to.flagsC & 0x10))) return false;
        if (!(filter[0] & 8)) return true;
        if ((filter[0] & 4) && ((e.flags & 1) || ((from.flags30 | to.flags30) & 0x800000))) return true;
        return e.lanesA != 0;
    }
    bool passable(const Junction& to, const Edge& e) override { return reinterpret_cast<bool (*)(const void*, const Junction*, const Junction*, const Edge*)>(g_base + kAllowed)(filter, &to, &to, &e); }      // the rule for small roads compares both ends
    uint32_t cost(const Junction& to, const Edge& e) override {
        uint32_t c = costFn(0, &to, &e, filter);
        return c < 0x1000000 ? c : 0x1000000;
    }

    const uint8_t* node(uint32_t id, const RoadRegion** region) const { return copies.node(id, region); }
    // Where the road really heads when it leaves the junction, if this part of the map is loaded:
    // edge n of a junction is link n of its road node. Followed for 25 m, as first links can be tiny.
    bool roadDirection(const Junction& j, uint32_t i, Dir& out) const {
        const RoadRegion* reg = nullptr; const uint8_t* n = node(j.node, &reg);
        if (!n || i >= n[0x2C]) return false;
        uint32_t prev = j.node; int link = at<int16_t>(n, 0x26) + int(i);
        float x = 0, y = 0;
        for (int hop = 0; hop < 12; hop++) {
            uint32_t next, back; if (!RoadCopies::link(reg, link, next)) break;
            const RoadRegion* nreg = nullptr; const uint8_t* nn = node(next, &nreg);
            if (!nn) break;
            x = at<float>(nn, 0) - j.x; y = at<float>(nn, 4) - j.y;
            if (x * x + y * y >= 625 || nn[0x2C] != 2) break;
            int first = at<int16_t>(nn, 0x26); if (!RoadCopies::link(nreg, first, back)) break;
            link = back == prev ? first + 1 : first;
            prev = next; reg = nreg;
        }
        float d = std::sqrt(x * x + y * y);
        if (!(d > 1)) return false;
        out = {x / d, y / d}; return true;
    }
    bool shape(uint32_t ji, uint32_t i, std::vector<Dir>& out) override {      // all road nodes up to the next junction
        const Junction& j = junctions[ji]; const Edge& e = edges[j.firstEdge + i]; const Junction& to = junctions[e.target >> 16];
        const RoadRegion* reg = nullptr; const uint8_t* n = node(j.node, &reg); out.clear();
        if (!n || i >= n[0x2C] || std::hypot(at<float>(n, 0) - j.x, at<float>(n, 4) - j.y) > 5) return false;
        uint32_t prev = j.node; int link = at<int16_t>(n, 0x26) + int(i); float done = 0; out.push_back({j.x, j.y});
        for (int hop = 0; hop < 400; hop++) {
            uint32_t next, back; if (!RoadCopies::link(reg, link, next)) return false;
            const RoadRegion* nreg = nullptr; const uint8_t* nn = node(next, &nreg); if (!nn) return false;
            const Dir p{at<float>(nn, 0), at<float>(nn, 4)}; const float l = std::hypot(p.x - out.back().x, p.y - out.back().y);
            if (next == to.node || std::hypot(p.x - to.x, p.y - to.y) < 2) { out.push_back({to.x, to.y}); return true; }
            if (done + l > float(e.length) + 20) { out.push_back({to.x, to.y}); return std::hypot(to.x - out[out.size() - 2].x, to.y - out[out.size() - 2].y) < l + 20; }      // the request's own start or end lies on this road
            done += l; out.push_back(p); if (nn[0x2C] != 2) return false;
            const int first = at<int16_t>(nn, 0x26); if (!RoadCopies::link(nreg, first, back)) return false;
            link = back == prev ? first + 1 : first; prev = next; reg = nreg;
        }
        return false;
    }
    Dir direction(uint32_t ji, uint32_t i) override {
        const Junction& j = junctions[ji]; uint32_t id = j.firstEdge + i;
        bool keep = ji + 2 < junctionCount;      // the last two are the request's own start and end
        if (keep && known[id]) return dirs[id];
        Dir d{1, 0};
        if (roadDirection(j, i, d)) { if (keep) { known[id] = 1; dirs[id] = d; } return d; }
        uint32_t t = edges[id].target >> 16;     // not loaded: straight line to the next junction
        if (t < junctionCount) {
            float x = junctions[t].x - j.x, y = junctions[t].y - j.y, l = std::sqrt(x * x + y * y);
            if (l > 0.1f) d = {x / l, y / l};
        }
        return d;
    }
    bool load() {
        copies.begin(); roads = copies.roads; if (!roads) return false;
        const uint8_t* graph = at<const uint8_t*>(roads, 0xB4F0); if (!graph) return false;
        const uint8_t *ja = at<const uint8_t*>(graph, 0), *ea = at<const uint8_t*>(graph, 8); if (!ja || !ea) return false;
        junctionCount = at<uint32_t>(ja, 4); junctions = at<const Junction*>(ja, 8);
        edgeCount = at<uint32_t>(ea, 4); edges = at<const Edge*>(ea, 8);
        costFn = at<decltype(costFn)>(g_base, kCostFn);
        if (!junctions || !edges || !costFn || junctionCount < 3 || junctionCount > kLabelCount || !edgeCount || edgeCount > 1000000) return false;
        if (knownFor != edges || known.size() != edgeCount) { knownFor = edges; known.assign(edgeCount, 0); dirs.resize(edgeCount); }
        return true;
    }
} g_world;
Router g_router;
uint8_t g_seenFilter[0x18]; bool g_haveFilter;
std::atomic_flag g_busy = ATOMIC_FLAG_INIT;

bool isGpsRequest(const uint8_t* p) {   // how the GPS task fills in its request; traffic asks differently
    return at<uint32_t>(p, 0x28) == 0xA00 && p[0x8A] == 1 && p[0x8B] == 1 && p[0x8C] == 1;
}

// Why the player's route must be left alone right now, or null.
bool inMission() { return g_base[kMissionFlag] != 0; }
bool missionOff() { return inMission() && !g_inMissions; }      // MissionUse: the player wants the mod to go on for their own route
const char* scripted() {
    const bool mission = inMission(); if (mission && !g_inMissions) return "a mission is active";
    if (g_cutscene) return "a cutscene is playing";
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slots = m ? at<const uint8_t*>(m, 0x30) : nullptr;
    if (!slots) return "the GPS state is unknown";
    for (uint32_t i = 1; i < kSlots && !mission; i++) if (slots[size_t(i) * kSlotSize + kSlotType]) return "the game or a script has its own route active";
    return nullptr;
}

std::atomic<bool> g_ownKept{false};       // the player's own route was left alone because of a mission or script

// The last request of each GPS slot, known by its exact start and destination.
// Once a route is found, the GPS task looks for its first road point further on in it, and throws away everything before that. A route
// that comes back past the player then loses its stops. For a route of ours past stops or markers that step is skipped: this is its task.
constexpr uint32_t kCutLoop = 0x29481C8, kCutLoopEnd = 0x2948202;
const uint8_t kCutLoopCode[20] = {0x41, 0x83, 0xF8, 2, 0x7C, 0x34, 0x44, 0x8B, 0x0A, 0xB9, 1, 0, 0, 0, 0x44, 0x3B, 0x0C, 0x8A, 0x74, 0x24};
std::atomic<const uint8_t*> g_wholeTask{nullptr}, g_ownTask{nullptr}, g_ourRequest{nullptr};      // the last one: the request a route of ours was made for, see pointsHook
// After that it ends the route at the point closest to the destination, wherever in the route that is. A route that passes its end on the way
// to a stop then loses everything after it. For our routes only the last bit of road is looked at, where the line may run past the destination.
constexpr uint32_t kEndCut = 0x2948AC8, kEndCutDone = 0x2948B67, kEndNear = 0x2948BB0;
const uint8_t kEndCutCode[16] = {0xFF, 0x48, 0x8B, 0x54, 0x24, 0x48, 0x41, 0x83, 0xFE, 3, 0x0F, 0x8C, 0x8F, 0, 0, 0}, kEndCutDoneCode[6] = {0xC5, 0xF8, 0x28, 0x74, 0x24, 0x70}, kEndNearCode[8] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC};
void endCut(const float* to, uint8_t* route) {
    int n = at<int>(route, 0); if (n < 3) return;
    float* p = reinterpret_cast<float*>(route + 0x90);
    auto off = [&](int i) { const float x = p[i * 4] - to[0], y = p[i * 4 + 1] - to[1], z = p[i * 4 + 2] - to[2]; return std::sqrt(x * x + y * y + z * z); };
    auto beside = reinterpret_cast<float (*)(const float*, const float*, const float*)>(g_base + kEndNear);      // the game's own test, 0: not this one
    float best = off(n - 1); int keep = n;
    for (int i = n - 1; i > 0; i--) {
        const float d = off(i); if (d > best + 20) break;             // the road leads away from the end again: what comes before is the way there
        if (d < best && beside(p + (i - 1) * 4, p + i * 4, to) != 0) { best = d; keep = i + 1; }
    }
    memcpy(route, &keep, 4);
}

struct Asked { bool used, own; float from[3], to[3]; const char* keep; } g_asked[kSlots];
SRWLOCK g_askedLock = SRWLOCK_INIT;
bool sameTrip(const Asked& a, const uint8_t* p) { return a.used && !memcmp(a.from, p, 12) && !memcmp(a.to, p + 0x10, 12); }

// MissionRoute: the route of a mission itself gets the same treatment, but never the stops, markers or colours of the player's own.
bool missionToo() { return g_inMissions && g_missionRoute && inMission() && !g_cutscene; }
void note(const uint8_t* task) {
    const uint8_t* ctx = at<const uint8_t*>(task, 8); const uint8_t* holder = ctx ? at<const uint8_t*>(ctx, 0x58) : nullptr;
    const uint8_t* slot = holder ? at<const uint8_t*>(holder, 8) : nullptr;
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slots = m ? at<const uint8_t*>(m, 0x30) : nullptr;
    if (!slot || !slots) return;
    uint32_t i = 0; while (i < kSlots && slots + size_t(i) * kSlotSize != slot) i++;
    if (i == kSlots) return;
    Asked a{}; a.used = true; memcpy(a.from, task + 0x210, 12); memcpy(a.to, task + 0x220, 12);
    // The player's waypoint is always slot 0 and leads to a map blip; missions use the other slots.
    a.own = i == 0 && slot[kSlotType] == 4; if (g_wholeTask == task || a.own) g_wholeTask = nullptr;
    if (a.own) g_ownTask = task;
    if (const float d = std::hypot(a.from[0] - a.to[0], a.from[1] - a.to[1]); a.own && g_dev && d < 60) say("GpsTools: the game asks for a route of %.1f m in a straight line, from %.1f, %.1f, %.1f to %.1f, %.1f, %.1f", d, a.from[0], a.from[1], a.from[2], a.to[0], a.to[1], a.to[2]);
    if (inMission()) currentConfig();              // a setting changed in the file counts for this route already
    a.keep = a.own ? scripted() : missionToo() ? nullptr : "not the player's waypoint";
    AcquireSRWLockExclusive(&g_askedLock); g_asked[i] = a; ReleaseSRWLockExclusive(&g_askedLock);
}
const char* mustKeep(const uint8_t* p, bool& mine) {
    const char* why = "not recognised as the player's waypoint";
    AcquireSRWLockShared(&g_askedLock);
    bool own = sameTrip(g_asked[0], p) && g_asked[0].own;
    if (sameTrip(g_asked[0], p)) why = g_asked[0].keep;
    for (uint32_t i = 1; i < kSlots; i++) if (sameTrip(g_asked[i], p)) { why = g_asked[i].keep; own = false; }
    ReleaseSRWLockShared(&g_askedLock);
    if (!why) why = own ? scripted() : missionToo() ? nullptr : "a mission is active";          // something may have started since the request
    if (own) g_ownKept = why != nullptr;
    mine = own; return why;
}

// Switching the mod on or off redraws the current route: the waypoint is taken away and put back in the
// same place with the game's own functions, as the player would do on the map.
uint64_t g_isWaypoint, g_whereWaypoint, g_dropWaypoint, g_setWaypoint;
bool native(uint64_t hash, NativeCall& c) { c.size = sizeof c; return g_host->callNative(g_host->ctx, hash, &c) == 0; }
bool waypointActive() { NativeCall c{}; return native(g_isWaypoint, c) && (c.result[0] & 0xFF); }
uint32_t g_endIcon;                               // the map icon the waypoint is on when we put it there, 0 for a pin of its own
uint32_t waypointPoi(); bool putOnIcon(uint32_t handle, const float at3[3]);
const char* takeWaypoint(float at3[3]) {          // null when it was taken away, else why not
    if (!g_setWaypoint) return "this VISE version cannot set waypoints";
    if (const char* why = scripted()) return why;
    const uint8_t* slots = at<const uint8_t*>(at<const uint8_t*>(g_base, kGpsManager), 0x30);
    if (slots[kSlotType] != 4 || !waypointActive()) return "there is no waypoint";
    AcquireSRWLockShared(&g_askedLock); Asked a = g_asked[0]; ReleaseSRWLockShared(&g_askedLock);
    NativeCall c{}; if (!native(g_whereWaypoint, c)) return "the waypoint cannot be read";
    memcpy(at3, c.result, 12);
    // Never put it back somewhere else: it has to be near the end of the route that is there now.
    if (!a.used || !std::isfinite(at3[2]) || !(std::hypot(at3[0] - a.to[0], at3[1] - a.to[1]) < 1000)) return "the waypoint does not match the route";
    g_endIcon = waypointPoi();
    NativeCall d{}; return native(g_dropWaypoint, d) ? nullptr : "the waypoint cannot be moved";
}
void putWaypoint(const float at3[3]) {
    if (g_endIcon && putOnIcon(g_endIcon, at3)) return;
    g_endIcon = 0;
    NativeCall c{}; c.argCount = 4; for (int i = 0; i < 3; i++) memcpy(&c.args[i], &at3[i], 4);
    native(g_setWaypoint, c);
}
std::atomic<bool> g_demoSkips{false};              // the quick demo run puts the car further along its route: such a drive measures nothing
#include "trips.h"
#include "markers.h"
#include "routecolour.h"
#include "arrows.h"
#include "heat.h"
#include "twice.h"
#include "fast.h"
#include "drive.h"
#include "openlist.h"
#include "padcombo.h"
#include "triptotal.h"
#include "summary.h"
#include "demo.h"
// The popup is drawn by scripts/gps_tools_ui.luau. Texts must not contain double quotes.
void popup(bool on, const Comparison* c, const char* note) {
    if (g_host->size < sizeof(Host) || !g_host->emit) return;
    const char* title = on ? "GPS Tools: ON" : "GPS Tools: OFF, game's route"; char t[400];
    if (note) snprintf(t, sizeof t, "{\"title\":\"%s\",\"note\":\"%s\"}", title, note);
    else {
        const Stats &is = on ? c->mine : c->game, &was = on ? c->game : c->mine;
        auto share = [](const Stats& s) { return s.length ? 100. * s.highway / s.length : 0.; };
        snprintf(t, sizeof t, "{\"title\":\"%s\",\"c0\":%.1f,\"c1\":%.1f,\"l0\":%u,\"l1\":%u,\"h0\":%.0f,\"h1\":%.0f,\"t0\":%.0f,\"t1\":%.0f,\"via\":%d,\"stops\":%d}", title,
                 was.corners, is.corners, was.length, is.length, share(was), share(is), driveSeconds(was), driveSeconds(is), c->via, c->stops);
    }
    Str name{"gps_tools:popup", 15}, text{t, strlen(t)}; g_host->emit(g_host->ctx, &name, &text, 0);
}
void switchTick() {
    static bool byKey, waiting, byMarker; static unsigned count; static uint64_t giveUp;      // for the popup
    static bool first = true, was, keyWas, want; static int tries; int& step = g_step; static const char* redraw; static uint64_t clear; static uint64_t next; static float where[3];
    uint64_t now = GetTickCount64();
    AcquireSRWLockShared(&g_cfgLock); bool on = g_cfg.enabled, tidy = g_cfg.tidy; int key = g_cfg.switchKey; ReleaseSRWLockShared(&g_cfgLock);
    DWORD front = 0; GetWindowThreadProcessId(GetForegroundWindow(), &front);
    auto held = [&](int k) { return front == GetCurrentProcessId() && (GetAsyncKeyState(k) & 0x8000); };
    bool picking = pickKey(held);                  // the new key counts once it has been released
    if (picking) { AcquireSRWLockShared(&g_cfgLock); key = g_cfg.switchKey; ReleaseSRWLockShared(&g_cfgLock); keyWas = true; }
    bool down = key && held(key);
    if (down && !keyWas) { change([](Config& c) { c.enabled = !c.enabled; g_showInMenu = true; }); on = !on; byKey = true; }
    keyWas = down || g_picking;
    if (first) { first = false; was = on; }
    if (const int drawn = g_mapDrawn.exchange(-1); on != was) { was = on; want = drawn != int(on); }
    if (waiting && !want && g_compareCount != count) {
        AcquireSRWLockShared(&g_compareLock); Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock);
        char t[200]; snprintf(t, sizeof t, "Same route either way: %s", c.why ? c.why : "");
        if (!c.any) { snprintf(t, sizeof t, "Game's route: %s", c.why ? c.why : ""); popup(on, nullptr, t); waiting = false; }
        else if (byMarker && on && c.note && !c.via) { snprintf(t, sizeof t, "No detour: %s", c.note); popup(on, nullptr, t); waiting = false; }
        else if (c.why) { popup(on, nullptr, t); waiting = false; }
        else if (c.shown == on) { popup(on, &c, nullptr); waiting = false; }        // else it is from before the switch
    }
    if (waiting && now >= giveUp) { waiting = false; popup(on, nullptr, "The game has not drawn a new route yet"); }
    // A waypoint set during a mission got the game's route: draw it again once that is over for a while.
    if (scripted()) clear = 0; else if (!clear) clear = now;
    if (g_ownKept && clear && now - clear >= 3000) { g_ownKept = false; if (on && waypointActive()) redraw = "no mission or scripted event any more"; }
    if (g_restyled && now - g_restyled >= 800) { g_restyled = 0; if (on) redraw = "another route style"; }
    if (on && clear && now - clear >= 3000 && g_heatRedraw.exchange(false)) redraw = "the wanted areas changed";
    pinsFromSave();
    if (stopsTick(step != 0, where)) { step = 1; tries = 0; next = now; redraw = nullptr; return; }      // on to the stops that are left
    if (markersTick(on && clear && now - clear >= 3000, tidy, step != 0)) { g_markChanges++; redraw = "your stops or markers changed"; byMarker = true; }
    if (want) { redraw = nullptr; byMarker = false; }
    if (step == 0 && redraw) {
        const char* why = takeWaypoint(where); say("GpsTools: %s, %s%s", redraw, why ? "from the next route on: " : "redrawing the route", why ? why : ""); redraw = nullptr;
        if (!why) { markersSeen(); step = 1; tries = 0; next = now + 150; waiting = byMarker; count = g_compareCount; giveUp = now + 8000; }
        else byMarker = false;
        return;
    }
    if (step == 0 && want) {
        want = false;
        if (const char* why = takeWaypoint(where)) { say("GpsTools: switched %s, from the next route on: %s", on ? "on" : "off", why);
            if (byKey) { char t[200]; snprintf(t, sizeof t, "From the next route on: %s", why); popup(on, nullptr, t); }
            byKey = waiting = false; return;
        }
        markersSeen(); waiting = byKey; byKey = byMarker = false; count = g_compareCount; giveUp = now + 8000;
        say("GpsTools: switched %s, redrawing the route", on ? "on" : "off");
        step = 1; tries = 0; next = now + 150;
    } else if (step == 1 && now >= next) { putWaypoint(where); step = 2; tries++; next = now + 700; }
    else if (step == 2 && now >= next) {
        if (waypointActive()) {
            step = 0; g_endClose = false; static int wrong; NativeCall c{}; float is[3] = {};
            if (native(g_whereWaypoint, c)) memcpy(is, c.result, 12);
            if (!(std::hypot(is[0] - where[0], is[1] - where[1]) < 50)) {      // or the player just set another one
                const bool last = ++wrong >= 3; if (last) g_setWaypoint = 0;      // three times running: then it does not work as it should
                say("GpsTools: the waypoint is at %.0f, %.0f instead of %.0f, %.0f%s", is[0], is[1], where[0], where[1], last ? "; not moving it again this session" : "");
            } else wrong = 0;
        }
        else if (tries < 4) step = 1;
        else if (g_endClose) step = 0;      // taken away again, we are still too close: stopsTick tries once more later
        else { step = 0; markersForget(); say("GpsTools: could not put the waypoint back at %.0f, %.0f", where[0], where[1]); }
    }
}

size_t regionCount(const Route& r) {
    std::vector<uint16_t> seen;
    for (const Step& s : r.steps) {
        uint16_t id = uint16_t(g_world.junctions[s.junction].node);
        bool have = false; for (uint16_t v : seen) have |= v == id;
        if (!have) seen.push_back(id);
    }
    return seen.size() + 1;
}

void dumpGraph(const uint8_t* params) {
    wchar_t p[MAX_PATH + 32]; swprintf(p, MAX_PATH + 32, L"%lsGpsTools.graph", g_dir);
    FILE* f = _wfopen(p, L"wb"); if (!f) return;
    GameWorld& w = g_world; uint32_t head[4] = {0x31434346, w.junctionCount, w.edgeCount, 0xA0};
    fwrite(head, 4, 4, f); fwrite(params, 1, 0xA0, f); fwrite(w.filter, 1, 0x18, f);
    fwrite(w.junctions, sizeof(Junction), w.junctionCount, f); fwrite(w.edges, sizeof(Edge), w.edgeCount, f);
    std::vector<uint32_t> cost(w.edgeCount); std::vector<Dir> d(w.edgeCount, Dir{0, 0});
    for (uint32_t j = 0; j < w.junctionCount; j++) for (uint32_t i = 0; i < w.junctions[j].edgeCount; i++) {
        uint32_t id = w.junctions[j].firstEdge + i; if (id >= w.edgeCount) continue;
        uint32_t t = w.edges[id].target >> 16;
        if (t < w.junctionCount) cost[id] = w.cost(w.junctions[t], w.edges[id]) | (w.allowed(w.junctions[j], w.junctions[t], w.edges[id], false) ? 0x80000000u : 0);
        w.roadDirection(w.junctions[j], i, d[id]);
    }
    fwrite(cost.data(), 4, cost.size(), f); fwrite(d.data(), sizeof(Dir), d.size(), f); fclose(f);
    say("GpsTools: road graph written (%u junctions, %u edges)", w.junctionCount, w.edgeCount);
}

// The best route past all markers in any order, or past all stops in theirs. The shortest one takes the place of the game's route in the limits.
// Null when it worked, else why not.
uint64_t g_detourUntil;      // no new attempt after that; the search runs in the game's own search
constexpr char kTooLong[] = "the search took too long";
const char* detour(Request rq, std::vector<Marker>& marks, bool ordered, const char*& note, const float from[2], const float to[2], const Config& cfg, Route& best, Stats& s) {
    float road[8] = {}; static_assert(kMaxStops <= 8 && kMaxMarkers <= 8, "a bit each"); auto used = [&] { for (size_t i = 0; i < marks.size(); i++) markerUsed(marks[i], road[i]); };
    static std::vector<uint8_t> via, on; const char* why = ordered ? "no road leads past the stops" : "no road leads past the marker";
    auto fits = [](const Route& r) { return Router::writable(r) && regionCount(r) <= kMaxRouteRegions; };
    rq.ordered = rq.passGoal = ordered; rq.viaAll = uint8_t(ordered ? marks.size() : (1u << marks.size()) - 1);
    g_world.open.clear(); Router::connect(g_world, rq.start, rq.goal, rq.lenient, on);
    {                                                        // a stop on a small road, or the player on one: the route has to come out of there
        // Not whether the end can be reached: with the end on the same small road it can, and the next stop is somewhere else.
        static std::vector<uint8_t> main; Router::mainRoads(g_world, rq.start, rq.lenient, main);
        std::vector<uint32_t> small; if (main[rq.start] != 3) small.push_back(rq.start);
        for (const Marker& m : marks) { uint32_t j[2] = {}; const float any = Router::nearestRoad(g_world, m.x, m.y, j), d = Router::mark(g_world, m.x, m.y, 0, rq.lenient, 1, main, via); if (any >= 0 && (d < 0 || any + 20 < d)) { small.push_back(j[0]); small.push_back(j[1]); } }
        for (uint32_t j : small) Router::openUp(g_world, main, j);
        if (!small.empty()) Router::connect(g_world, rq.start, rq.goal, rq.lenient, on);
    }
    for (float margin : {20.f, 150.f}) {
        if (GetTickCount64() > g_detourUntil) return kTooLong;
                         // the nearest road may still be one you cannot turn round in
        if (margin > 20 && ordered && marks.size() > 1) margin = 40;      // rather the last stops later than a line that misses them all
        via.assign(g_world.edgeCount, 0);
        for (size_t i = 0; i < marks.size(); i++) {
            float d = Router::mark(g_world, marks[i].x, marks[i].y, margin, rq.lenient, uint8_t(1 << i), on, via);
            if ((d < 0 || d > 600) && ordered) {              // the others still count
                note = "a stop is not near a road"; marks.erase(marks.begin() + i); if (marks.empty()) return note;
                return detour(rq, marks, ordered, note, from, to, cfg, best, s);
            }
            if (d < 0 || d > 600) return "a marker is not near a road";
            road[i] = d;
        }
        float places[8][2]; for (size_t i = 0; i < marks.size(); i++) { places[i][0] = marks[i].x; places[i][1] = marks[i].y; }
        rq.places = places; rq.via = via.data(); rq.turns = 0; Request plain = rq; plain.cornerCost = 0; plain.streetCost = 0; Route shortest;
        if (!g_router.find(g_world, plain, shortest)) continue;
        Stats q = g_router.measure(g_world, shortest); float line = 1e9f;
        std::vector<int> o; for (size_t i = 0; i < marks.size(); i++) o.push_back(int(i));
        do { float l = 0, x = from[0], y = from[1]; for (int i : o) { l += std::hypot(marks[i].x - x, marks[i].y - y); x = marks[i].x; y = marks[i].y; }
             line = std::fmin(line, l + std::hypot(to[0] - x, to[1] - y)); } while (!ordered && std::next_permutation(o.begin(), o.end()));
        // Turning round at every stop first. There and back may use a junction too often: then at all but one (the shortest that can be drawn), then at none.
        const uint8_t every = uint8_t((1u << marks.size()) - 1); uint8_t some = 0;
        for (int go = 0; go < 3; go++) {
            if (GetTickCount64() > g_detourUntil) return kTooLong;
            if (go == 1) {
                uint32_t least = ~0u; Route t;
                for (size_t i = 0; i < marks.size() && marks.size() > 1; i++) { plain.turns = uint8_t(every & ~(1u << i)); if (!g_router.find(g_world, plain, t) || !fits(t)) continue; uint32_t l = g_router.measure(g_world, t).length; if (l < least) { least = l; some = plain.turns; } }
                if (!some) continue;
            }
            const uint8_t turns = go == 0 ? every : go == 1 ? some : 0;
            rq.turns = plain.turns = turns; Stats z = q;
            if (turns) { Route t; if (!g_router.find(g_world, plain, t)) continue; z = g_router.measure(g_world, t); if (fits(t)) { shortest = t; q = z; } }
            float limit = std::fmin(z.length * cfg.maxDetour, std::fmax(z.length * 1.1f, line * cfg.maxStraight)) + 200 + z.heat * kHeatRoom;
            if (!g_router.plan(g_world, rq, z, uint32_t(limit), fits, best, s)) { used(); return nullptr; }
            if (fits(shortest)) { best = shortest; s = q; used(); return nullptr; }
        }
        why = Router::writable(shortest) ? "the detour is too long to load" : "the route would use one junction too often";
    }
    if (ordered && marks.size() > 1) {                       // the last ones wait until some of these are passed
        marks.resize(marks.size() - (marks.size() + 3) / 4); g_partial = true; note = "the last stops come later";
        return detour(rq, marks, ordered, note, from, to, cfg, best, s);
    }
    return why;
}

// Auto drive swerves round traffic, and the game asks for the whole route again each time: a tenth of a second or more past a few stops, and that is seen.
// The one it had is kept then, with a new beginning. Only for the same stops, the same end and the same settings, for some minutes at the most.
struct Had { std::vector<Marker> marks; float to[2]; Config cfg; Request rq; Route route; int via; const char* note; Dir next; uint64_t at; bool ordered, hurry; uint32_t heat; };
Had g_had;
bool rejoined(Request rq, const std::vector<Marker>& marks, bool ordered, const float from[2], const float to[2], const Config& cfg, Route& best) {
    const Config& c = g_had.cfg; const char* no = !g_drive ? "" : g_allNew.exchange(false) || g_had.route.steps.empty() ? "nothing to keep" : g_had.hurry != (cfg.driveHow >= 1) ? "auto drive began" : g_had.heat != uint32_t(g_heatUsed.version) ? "other wanted areas"
        : GetTickCount64() - g_had.at > 240000 ? "too old" : g_had.ordered != ordered || g_had.marks != marks ? "other stops" : std::hypot(g_had.to[0] - to[0], g_had.to[1] - to[1]) > 1 || g_had.rq.goal != rq.goal ? "another end"
        : c.cornerMetres != cfg.cornerMetres || c.highway != cfg.highway || c.maxDetour != cfg.maxDetour || c.maxStraight != cfg.maxStraight ? "other settings" : g_had.rq.lenient != rq.lenient ? "other rules" : nullptr;
    if (no) { if (*no) say("GpsTools: the whole route again: %s", no); return false; }
    static std::vector<uint8_t> via; via.assign(g_world.edgeCount, 0); static std::vector<uint8_t> on; if (!marks.empty()) { Router::connect(g_world, rq.start, rq.goal, rq.lenient, on); Router::mark(g_world, marks[0].x, marks[0].y, 40, rq.lenient, 1, on, via); rq.via = via.data(); }
    const bool back = g_router.rejoin(g_world, rq, g_had.route, from[0], from[1], 40, 700, best), fits = back && Router::writable(best) && regionCount(best) <= kMaxRouteRegions;
    if (!fits) say("GpsTools: the whole route again: %s", back ? "it does not fit" : g_router.notBack); return fits;
}

void reroute() {
    Config cfg = currentConfig();
    const uint8_t* p = at<const uint8_t*>(g_base, kParams);
    static int seen; if (cfg.dump && cfg.dev && p && seen < 6 && at<uint32_t>(p, 0x28) >= 0x400) {   // which long searches the game makes
        seen++; say("GpsTools: search with max %u points, mode %u, options %02x%02x%02x, found %u, GPS: %s", at<uint32_t>(p, 0x28), at<uint32_t>(p, 0x2C), p[0x8A], p[0x8B], p[0x8C], p[0x30], isGpsRequest(p) ? "yes" : "no");
    }
    if (p && isGpsRequest(p) && cfg.dev && (!g_haveFilter || p[0x30] != 1)) say("GpsTools: a search without a route: %.0f, %.0f to %.0f, %.0f, junction %u to %u, found %u%s", at<float>(p, 0), at<float>(p, 4), at<float>(p, 0x10), at<float>(p, 0x14), at<uint16_t>(p, 0x22), at<uint16_t>(p, 0x26), p[0x30], g_haveFilter ? "" : ", no filter");
    if (!p || !g_haveFilter || !isGpsRequest(p) || p[0x30] != 1) return;
    bool own = false; if (const char* why = mustKeep(p, own)) { if (cfg.enabled) say("GpsTools: kept the game's route: %s", why); compared({false, false, {}, {}, why, {}, {}, 0, nullptr, false}); return; }
    // Fast auto drive takes the quickest way: a corner is some 8 seconds, and turning round a minute, waiting for the others and trying again. Highways count for how fast they are, a detour for the time it takes.
    const bool hurry = own && g_drive && cfg.driveHow >= 1; if (hurry) { cfg.cornerMetres = 110; cfg.highway = 0; cfg.maxDetour = 3; cfg.maxStraight = 100; }
    memcpy(g_world.filter, g_seenFilter, sizeof g_seenFilter);
    if (!g_world.load()) return;
    static bool dumped; if (cfg.dump && cfg.dev && !dumped) { dumped = true; dumpGraph(p); }

    LARGE_INTEGER t0, t1, hz; QueryPerformanceCounter(&t0);
    Request rq{}; rq.start = at<uint16_t>(p, 0x22); rq.goal = at<uint16_t>(p, 0x26);
    rq.firstEdge = p[0x64]; rq.firstEdgePenalty = at<uint32_t>(p, 0x68);
    rq.lastEdgeCount = at<uint32_t>(p, 0x70); rq.lastEdges = p + 0x74; rq.lastEdgePenalty = at<uint32_t>(p, 0x84);
    if (rq.lastEdgeCount > 16) return;
    rq.bannedTurnsAreHard = (g_world.filter[0] & 0x10) != 0;

    Label* a = reinterpret_cast<Label*>(g_base + kLabels); Label* b = a + kLabelCount;
    Route game, best;
    if (!g_router.fromLabels(g_world, a, b, rq.start, rq.goal, game)) { say("GpsTools: could not read the game's route, left as it is"); return; }
    heatRoads(cfg.enabled && cfg.heat, cfg.enabled); rq.heatCost = g_world.heat.empty() ? 0 : avoidNow().empty() ? kHeatCost : kAvoidCost;
    Stats gs = g_router.measure(g_world, game), s{};
    // If the game's own route breaks the strict rules, it used the lenient ones; do the same.
    for (size_t n = 0; n < game.steps.size() && !rq.lenient; n++) {
        const Step& st = game.steps[n]; const Junction& j = g_world.junctions[st.junction];
        const Edge& e = g_world.edges[j.firstEdge + st.edge]; uint32_t to = e.target >> 16;
        int k = Router::reverseEdge(g_world, st.junction, e, to);
        if (k >= 0) rq.lenient = !g_world.allowed(g_world.junctions[to], j, g_world.edges[g_world.junctions[to].firstEdge + k], false);
    }
    // The game's cost is 150 per second of driving. A metre in town, at 30 mph, is 11.
    rq.cornerCost = uint32_t(cfg.cornerMetres * 11); rq.streetCost = float(rq.cornerCost) * cfg.highway / 1000;
    // Not much longer than the straight line, unless the game's own route is too.
    float straight = std::hypot(at<float>(p, 0x10) - at<float>(p, 0), at<float>(p, 0x14) - at<float>(p, 4));
    float limit = std::fmin(gs.length * cfg.maxDetour, std::fmax(gs.length * 1.1f, straight * cfg.maxStraight)) + 200 + gs.heat * kHeatRoom;
    // Past the player's markers first, if there are any. A corner may cost as much extra as it does without them.
    int via = 0; bool ordered = false; Dir next{}; const char* note = nullptr; const float from[2] = {at<float>(p, 0), at<float>(p, 4)}, to[2] = {at<float>(p, 0x10), at<float>(p, 0x14)};
    if (cfg.enabled && own) { findShortest(g_world, from, cfg.keepEnd); nearestByRoad(g_world, from); extraByRoad(g_world); fitByRoad(g_world, from); }
    g_router.turnRound = hurry ? 8.f : Router::kTurnRound;
    std::vector<Marker> asked; bool again = false;
    if (cfg.enabled && own) { std::vector<Marker> marks = markersFor(from, to, note, ordered); asked = marks; if (!marks.empty() && ordered && rejoined(rq, marks, ordered, from, to, cfg, best)) { again = true; via = g_had.via; next = g_had.next; note = g_had.note; s = g_router.measure(g_world, best); } else if (!marks.empty()) {
        g_detourUntil = GetTickCount64() + 1500; const char* no = detour(rq, marks, ordered, note, from, to, cfg, best, s); g_world.open.clear();
        if (no) { note = no; say("GpsTools: no detour via %zu %s: %s", marks.size(), ordered ? "stops" : "markers", no); } else { via = int(marks.size()); next = {marks[0].x, marks[0].y}; if (ordered) lineStops(marks); } }
        else if (note) say("GpsTools: no detour: %s", note); }
    const char* why = via ? nullptr : g_router.plan(g_world, rq, gs, uint32_t(limit), [](const Route& r) { return regionCount(r) <= kMaxRouteRegions; }, best, s);
    bool ok = !why; g_router.turnRound = Router::kTurnRound; if (ok) { s = g_router.measure(g_world, best); gs = g_router.measure(g_world, game); }
    if (own) { g_rounds = g_router.rounds(g_world, ok ? best : game); if (ok && via && ordered && !again) g_had = {asked, {to[0], to[1]}, cfg, rq, best, via, note, next, GetTickCount64(), ordered, hurry, uint32_t(g_heatUsed.version)}; else if (!again) g_had.route.steps.clear(); }
    if (ok && cfg.enabled && !g_router.toLabels(best, a, b)) { ok = false; why = "route crosses itself"; }
    g_heatUsed.mattered = !g_world.heat.empty() && heatNear(game, ok ? best : game); if (gs.heat > 50 || (ok && s.heat > 50)) {
        auto inside = [](const float at_[2]) { bool in = false; AcquireSRWLockShared(&g_heatLock); for (const HeatArea& h : g_heat) in |= h.has(at_[0], at_[1]); ReleaseSRWLockShared(&g_heatLock); return in; }; const bool here = inside(from), there = inside(to);
        say("GpsTools: inside wanted areas: %.0f m of the route, %.0f m of the game's own%s", ok ? s.heat : gs.heat, gs.heat, here && there ? "; you and the end are inside one" : here ? "; you are inside one" : there ? "; the end is inside one" : "");
    }
    if (ok && via) g_wholeTask = g_ownTask.load();
    if (ok && cfg.enabled) g_ourRequest = p;
    if (own) { bool past = false; if (ok && ordered && via && !best.steps.empty()) {      // the end on the piece of road we are on, before the first junction
        const Junction& j = g_world.junctions[best.steps[0].junction]; const float vx = j.x - from[0], vy = j.y - from[1], l = vx * vx + vy * vy;
        auto along = [&](float x, float y, float& off) { float t = l > 1 ? ((x - from[0]) * vx + (y - from[1]) * vy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; off = std::hypot(from[0] + t * vx - x, from[1] + t * vy - y); return t; };
        float off, stop, left = 0; const float t = along(to[0], to[1], off), u = along(next.x, next.y, stop); for (const Step& st : best.steps) left += g_world.edges[g_world.junctions[st.junction].firstEdge + st.edge].length;
        past = off < 45 && left > 150 && !(stop < 45 && u < t); }
        if (ok && ordered && via) for (const Step& st : best.steps) past |= st.junction == rq.goal; g_passesEnd = past || (ok && ordered && via && Router::passes(g_world, best, to[0], to[1], 45, 150, next)); }      // also close by, before the next stop: within 40 m counts as being there
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&hz);
    double ms = double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart);
    if (own) compared({true, ok && cfg.enabled, s, gs, why, {from[0], from[1]}, {to[0], to[1]}, via, note, ordered});
    if (ok && via) say("GpsTools: detour via %d %s%s, %.1f corners over %u m (%u highway); the game's route has %.1f over %u m, %.0f m straight (%.1f ms%s%s)", via, ordered ? "stop" : "marker", via == 1 ? "" : "s", s.corners, s.length, s.highway, gs.corners, gs.length, straight, ms, note ? ", others skipped" : "", again ? ", only its beginning is new" : "");
    else if (ok && !cfg.enabled) say("GpsTools: switched off, the game's route has %.1f corners over %u m (%u highway); the mod's would have %.1f over %u m (%u highway) (%.1f ms)", gs.corners, gs.length, gs.highway, s.corners, s.length, s.highway, ms);
    else if (ok) say("GpsTools: %.1f corners over %u m (%u highway) instead of %.1f over %u m (%u highway), %.0f m straight (%.1f ms%s)", s.corners, s.length, s.highway, gs.corners, gs.length, gs.highway, straight, ms, rq.lenient ? ", lenient" : "");
    else say("GpsTools: kept the game's route, %.1f corners over %u m (%u highway): %s (%.1f ms%s)", gs.corners, gs.length, gs.highway, why, ms, rq.lenient ? ", lenient" : "");
}

// The game writes a route out as road points, no more than 2560 of them: a longer one just stops there, somewhere on the way. For a route of ours
// it writes them to a larger place of our own first, and gets back as many as it has room for, without some on straight bits of road.
// It has a rule itself for two points with no road between them: the line goes straight from one to the other.
constexpr uint32_t kPointsCall = 0x1435C69, kWritePoints = 0x35E8490, kMostPoints = 16384;      // void(request, result): request +0x28 the room; result: +0 the points, +8 done, +0xC their number, +0x10 metres
const uint8_t kPointsCallCode[19] = {0x48, 0x89, 0xF1, 0x48, 0x89, 0xFA, 0xE8, 0x22, 0x28, 0x1B, 0x02, 0x8A, 0x47, 0x08, 0xE9, 0xB2, 0, 0, 0}, kWritePointsCode[19] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x38, 1, 0, 0};
void pointsHook(uint8_t* request, uint8_t* result) {
    const auto write = reinterpret_cast<void (*)(uint8_t*, uint8_t*)>(g_base + kWritePoints);
    uint32_t* own = at<uint32_t*>(result, 0); const uint32_t room = at<uint32_t>(request, 0x28);
    if (g_ourRequest != request || !own || !isGpsRequest(request)) { write(request, result); return; }
    g_ourRequest = nullptr;
    std::vector<uint32_t> all(kMostPoints + 64); uint32_t* const more = all.data(); const uint32_t most = kMostPoints;
    memcpy(result, &more, 8); memcpy(request + 0x28, &most, 4); write(request, result); memcpy(result, &own, 8); memcpy(request + 0x28, &room, 4);
    const uint32_t n = std::min(at<uint32_t>(result, 0xC), most); if (n <= room) { memcpy(own, more, size_t(n) * 4); return; }
    AcquireSRWLockShared(&g_lineStopsLock); const std::vector<Marker> stops = g_lineStops; ReleaseSRWLockShared(&g_lineStopsLock);
    std::vector<Router::RoadPoint> p(n); RoadCopies copies; copies.begin();      // its own: another search may be using the ones of g_world
    for (uint32_t i = 0; i < n; i++) {
        const RoadRegion* reg; const uint8_t* q = copies.node(more[i], &reg); if (!q) { p[i] = {0, 0, 0, false, false}; continue; }
        const uint32_t flags = at<uint32_t>(q, 0xC); Router::RoadPoint& r = p[i]; r = {at<float>(q, 0), at<float>(q, 4), at<float>(q, 8), q[0x2C] == 2 && !(flags & 0x100) && i >= 30 && i + 30 < n, !(flags & 0x16)};      // 0x100: a junction, 0x16: on a curve the game works out from the road before and after it
        for (const Marker& m : stops) if (std::hypot(m.x - r.x, m.y - r.y) < 80) r.free = false;      // the line changes colour there
    }
    float off = 0; const std::vector<uint32_t> keep = Router::thin(p, room, &off); const uint32_t k = std::min(uint32_t(keep.size()), room);
    for (uint32_t i = 0; i < k; i++) own[i] = more[keep[i]];
    memcpy(result + 0xC, &k, 4);
    if (keep.size() <= room) say("GpsTools: the route has %u road points and the game has room for %u: left out %u on straight roads, the line is at most %.1f m off", n, room, n - k, off);
    else say("GpsTools: the route has %u road points and the game has room for %u: it stops on the way", n, room);
}

// A round trip ends where it begins. From a junction to that same one the game's search finds nothing, so it gets the next junction as the end:
// then there is a route to put the player's stops in.
void openLoop() {
    uint8_t* p = at<uint8_t*>(g_base, kParams); if (!p || !isGpsRequest(p) || at<uint32_t>(p, 0x20) != at<uint32_t>(p, 0x24) || stopsNow().empty()) return;
    bool own = false; if (!currentConfig().enabled || mustKeep(p, own) || !own || !g_world.load()) return;
    const uint32_t from = at<uint16_t>(p, 0x22); if (from >= g_world.junctionCount) return; const Junction& j = g_world.junctions[from];
    for (uint32_t i = 0; i < j.edgeCount; i++) {
        const uint32_t to = g_world.edges[j.firstEdge + i].target >> 16; if (to == from || to >= g_world.junctionCount || g_world.junctions[to].edgeCount < 2) continue;
        const uint32_t id = g_world.junctions[to].id, none = 0; memcpy(p + 0x24, &id, 4); memcpy(p + 0x70, &none, 4); say("GpsTools: the route ends where it begins, junction %u: it goes to the next one, %u", from, to); return;
    }
}
void (*g_searchOriginal)();
void searchHook() {
    bool mine = !g_busy.test_and_set();
    if (mine) { g_haveFilter = false; g_ourRequest = nullptr; openLoop(); }
    g_searchOriginal();
    if (mine) { reroute(); g_busy.clear(); }
}
bool seedHook(void* graph, void* params, void* filter) {   // only to see the filter the search built
    memcpy(g_seenFilter, filter, sizeof g_seenFilter); g_haveFilter = true;
    return reinterpret_cast<bool (*)(void*, void*, void*)>(g_base + kSeed)(graph, params, filter);
}

Nearest g_nearest; SRWLOCK g_twiceLock = SRWLOCK_INIT; alignas(32) uint8_t g_twiceSlot[kSlotCopy];
void nearestHook(uint8_t* where, uint8_t* slot) {      // only for a waypoint of the player, past stops
    if (slot[kSlotType] != 4 || stopsNow().empty()) { g_nearest(where, slot); return; }
    AcquireSRWLockExclusive(&g_twiceLock); const bool twice = nearestOnce(g_nearest, where, slot, g_twiceSlot); ReleaseSRWLockExclusive(&g_twiceLock);
    static std::atomic<uint64_t> last{0}; const uint64_t now = GetTickCount64(); if (twice && now - last.exchange(now) > 10000) say("GpsTools: the route comes past here once more later on: the line keeps what lies in between");
}

void* handOverHook(uint8_t* task) {
    note(task);
    return reinterpret_cast<void* (*)(void*, void*, uint32_t)>(g_base + kStartJob)(task + 0x2B0, task + 0x210, 4);
}

const uint8_t kHandOverCode[0x18] = {0x48, 0x8D, 0x81, 0xB0, 2, 0, 0, 0x48, 0x8D, 0x91, 0x10, 2, 0, 0, 0x41, 0xB8, 4, 0, 0, 0, 0x48, 0x89, 0xC1, 0xE9};
const uint8_t kSearchHead[8] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54};
uint64_t g_oldHead, g_oldCall, g_oldHandOver, g_oldClear, g_oldMap, g_oldCut, g_oldEnd, g_oldPan, g_oldIconAt, g_oldPoints, g_oldNearest; bool g_hooked;

// Each patch lies inside one aligned 8-byte word, so other threads never see half of one.
bool write8(uint8_t* p, uint64_t v) {
    DWORD old; if (!VirtualProtect(p, 8, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(p), LONG64(v));
    VirtualProtect(p, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), p, 8); return true;
}
uint8_t* allocNear(uint8_t* target) {
    for (int64_t d = 0x10000; d < 0x70000000; d += 0x10000) for (int s = -1; s <= 1; s += 2)
        if (void* m = VirtualAlloc(target + s * d, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return static_cast<uint8_t*>(m);
    return nullptr;
}
void absJump(uint8_t* p, const void* to) { const uint8_t j[6] = {0xFF, 0x25, 0, 0, 0, 0}; memcpy(p, j, 6); memcpy(p + 6, &to, 8); }

uint64_t g_oldDraw, g_oldReady;
// The coloured line is extra: when the game code differs, everything else still works.
void installLine(uint8_t* m) {      // m: the page with jumps, already executable
    uint8_t *draw = g_base + kLineDraw, *ready = g_base + kLineReady - 3; const ptrdiff_t a = m + 288 - (draw + 5), b = m + 336 - (ready + 8); uint64_t v; int32_t rel;
    if (memcmp(draw, kLineDrawCode, 8) || memcmp(ready, kLineReadyCode, 8) || memcmp(g_base + 0x2267D10, kLineCountCode, sizeof kLineCountCode) || memcmp(g_base + 0x226AE04, kLineLinesCode, sizeof kLineLinesCode) || a != int32_t(a) || b != int32_t(b)) {
        hostLog(3, "GpsTools: the game draws its routes differently (or another mod changed it), the line keeps one colour"); return;
    }
    g_lineDraw = reinterpret_cast<LineDraw>(m + 304); memcpy(&g_oldDraw, draw, 8); memcpy(&g_oldReady, ready, 8);
    v = g_oldDraw; rel = int32_t(a); uint8_t give[8]; memcpy(give, &v, 8); give[0] = 0xE9; memcpy(give + 1, &rel, 4); give[5] = give[6] = give[7] = 0x90; memcpy(&v, give, 8); if (!write8(draw, v)) { g_oldDraw = g_oldReady = 0; return; }
    memcpy(give, &g_oldReady, 8); rel = int32_t(b); memcpy(give + 4, &rel, 4); memcpy(&v, give, 8); if (!write8(ready, v)) g_oldReady = 0;
}

const char* install() {
    uint8_t *search = g_base + kSearch, *call = g_base + kSeedCall, *hand = g_base + kHandOver; int32_t rel, jump;
    memcpy(&jump, hand + 0x18, 4);
    memcpy(&rel, call + 1, 4);
    if (memcmp(search, kSearchHead, 8) || call[0] != 0xE8 || call + 5 + rel != g_base + kSeed
        || memcmp(g_base + kSeed, kSearchHead, 8) || memcmp(g_base + kAllowed, "\x56\x57\x53\x45\x8B\x50\x0C", 7)
        || memcmp(hand, kHandOverCode, sizeof kHandOverCode) || hand + 0x1C + jump != g_base + kStartJob)
        return "GpsTools: the game code is not what this mod was made for (or another mod changed it), staying off";
    uint8_t* m = allocNear(search); if (!m) return "GpsTools: no memory near the game code, staying off";
    absJump(m, reinterpret_cast<void*>(&searchHook));
    absJump(m + 16, reinterpret_cast<void*>(&seedHook));
    memcpy(m + 32, search, 8); absJump(m + 40, search + 8);
    absJump(m + 64, reinterpret_cast<void*>(&handOverHook));
    absJump(m + 80, reinterpret_cast<void*>(&clearHook));
    absJump(m + 96, reinterpret_cast<void*>(&mapHook)); memcpy(m + 112, kMapUpdateCode, 6); absJump(m + 118, g_base + kMapUpdate + 6);
    uint8_t* cut = m + 160;                       // rsi is the task: push rax; mov rax, &g_wholeTask; cmp [rax], rsi; pop rax; je end; then the game's own test
    { const uint8_t code[29] = {0x50, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x39, 0x30, 0x58, 0x74, 20, 0x41, 0x83, 0xF8, 2, 0x7C, 14}; const void* own = &g_wholeTask; static_assert(sizeof g_wholeTask == 8, "a plain pointer");
      memcpy(cut, code, 23); memcpy(cut + 3, &own, 8); absJump(cut + 23, g_base + kCutLoop + 6); absJump(cut + 37, g_base + kCutLoopEnd); }
    uint8_t* last = m + 352;                      // rsi is the task + 0x50 (the destination), r15 the route: mov rdx, [rsp + 48] as the game does; mov rax, &g_wholeTask; mov rax, [rax]; add rax, 0x50; cmp rax, rsi; jne game; endCut(rsi, r15)
    { const uint8_t code[45] = {0x48, 0x8B, 0x54, 0x24, 0x48, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x8B, 0, 0x48, 0x83, 0xC0, 0x50, 0x48, 0x39, 0xF0, 0x75, 32, 0x48, 0x89, 0xF1, 0x4C, 0x89, 0xFA, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xD0};
      const void *own = &g_wholeTask, *call_ = reinterpret_cast<void*>(&endCut); memcpy(last, code, 45); memcpy(last + 7, &own, 8); memcpy(last + 35, &call_, 8); absJump(last + 45, g_base + kEndCutDone); absJump(last + 59, g_base + kEndCut + 6); }
    absJump(m + 432, reinterpret_cast<void*>(&pointsHook));
    absJump(m + 448, reinterpret_cast<void*>(&nearestHook)); memcpy(m + 464, g_base + kNearest, 8); absJump(m + 472, g_base + kNearest + 8); g_nearest = reinterpret_cast<Nearest>(m + 464);
    absJump(m + 224, reinterpret_cast<void*>(&panHook)); memcpy(m + 240, kMapPanCode, 5); absJump(m + 245, g_base + kMapPan + 5);
    absJump(m + 496, reinterpret_cast<void*>(&iconAtHook)); memcpy(m + 512, kMapIconAtCode, 6); absJump(m + 518, g_base + kMapIconAt + 6);
    absJump(m + 288, reinterpret_cast<void*>(&drawHook)); memcpy(m + 304, g_base + kLineDraw, 8); absJump(m + 312, g_base + kLineDraw + 8); absJump(m + 336, reinterpret_cast<void*>(&readyHook));
    DWORD old; if (!VirtualProtect(m, 0x1000, PAGE_EXECUTE_READ, &old)) return "GpsTools: could not prepare the hook, staying off";
    FlushInstructionCache(GetCurrentProcess(), m, 0x1000);
    g_searchOriginal = reinterpret_cast<void (*)()>(m + 32);

    uint8_t head[8] = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90}; rel = int32_t(m - (search + 5)); memcpy(head + 1, &rel, 4);
    uint8_t site[8]; memcpy(site, call, 8); rel = int32_t(m + 16 - (call + 5)); memcpy(site + 1, &rel, 4);
    memcpy(&g_oldHead, search, 8); memcpy(&g_oldCall, call, 8);
    uint8_t give[8]; memcpy(give, hand, 8); memcpy(&g_oldHandOver, hand, 8);      // jump + 2 nops, the 8th byte stays
    ptrdiff_t gap = m + 64 - (hand + 5); if (gap != int32_t(gap)) return "GpsTools: no memory near the game code, staying off";
    rel = int32_t(gap); give[0] = 0xE9; memcpy(give + 1, &rel, 4); give[5] = give[6] = 0x90;
    uint64_t v; memcpy(&v, give, 8); if (!write8(hand, v)) return "GpsTools: could not write the hook, staying off";
    memcpy(&v, site, 8); if (!write8(call, v)) { write8(hand, g_oldHandOver); return "GpsTools: could not write the hook, staying off"; }
    memcpy(&v, head, 8); if (!write8(search, v)) { write8(call, g_oldCall); write8(hand, g_oldHandOver); return "GpsTools: could not write the hook, staying off"; }
    g_hooked = true; installLine(m); fastInit(); arrowsInit(); heatInit();
    uint8_t* loop = g_base + kCutLoop; gap = cut - (loop + 5);
    if (memcmp(loop, kCutLoopCode, sizeof kCutLoopCode) || gap != int32_t(gap)) hostLog(3, "GpsTools: the game builds its routes differently, one that comes back past you may miss a stop");
    else { memcpy(&g_oldCut, loop, 8); memcpy(give, loop, 8); rel = int32_t(gap); give[0] = 0xE9; memcpy(give + 1, &rel, 4); give[5] = 0x90; memcpy(&v, give, 8); if (!write8(loop, v)) g_oldCut = 0; }
    uint8_t* tail = g_base + kEndCut; gap = last - (tail + 6);       // the 5 bytes after the first one are a whole instruction
    if (memcmp(tail, kEndCutCode, sizeof kEndCutCode) || memcmp(g_base + kEndCutDone, kEndCutDoneCode, sizeof kEndCutDoneCode) || memcmp(g_base + kEndNear, kEndNearCode, sizeof kEndNearCode) || gap != int32_t(gap)) hostLog(3, "GpsTools: the game ends its routes differently, one that passes its end early may miss stops");
    else { memcpy(&g_oldEnd, tail, 8); memcpy(give, tail, 8); rel = int32_t(gap); give[1] = 0xE9; memcpy(give + 2, &rel, 4); memcpy(&v, give, 8); if (!write8(tail, v)) g_oldEnd = 0; }
    uint8_t* points = g_base + kPointsCall; gap = m + 432 - (points + 5);      // only the distance changes, within one aligned word
    if (memcmp(points - 6, kPointsCallCode, 19) || memcmp(g_base + kWritePoints, kWritePointsCode, sizeof kWritePointsCode) || gap != int32_t(gap)) hostLog(3, "GpsTools: the game writes its routes differently, the line of a very long route may stop on the way");
    else { memcpy(&g_oldPoints, points - 1, 8); memcpy(give, points - 1, 8); rel = int32_t(gap); memcpy(give + 2, &rel, 4); memcpy(&v, give, 8); if (!write8(points - 1, v)) g_oldPoints = 0; }
    uint8_t* near_ = g_base + kNearest; gap = m + 448 - (near_ + 5);
    if (memcmp(near_, kNearestCode, sizeof kNearestCode) || gap != int32_t(gap)) hostLog(3, "GpsTools: the game follows its routes differently, one that comes past a road twice may miss stops");
    else { memcpy(&g_oldNearest, near_, 8); memcpy(give, near_, 8); rel = int32_t(gap); give[0] = 0xE9; memcpy(give + 1, &rel, 4); give[5] = give[6] = give[7] = 0x90; memcpy(&v, give, 8); if (!write8(near_, v)) g_oldNearest = 0; }
    uint8_t* clear = g_base + kMapClear; memcpy(&rel, clear + 1, 4); gap = m + 80 - (clear + 5);       // only the distance changes, it lies in one word
    if (memcmp(clear - 7, "\x74\x4C\x4C\x89\xF1\x31\xD2\xE8", 8) || clear + 5 + rel != g_base + kClearWaypoint || gap != int32_t(gap)) {
        hostLog(3, "GpsTools: cannot see the map delete a route, markers go once the map is closed"); return nullptr;
    }
    memcpy(&g_oldClear, clear + 1, 8); v = g_oldClear; rel = int32_t(gap); memcpy(&v, &rel, 4);
    if (!write8(clear + 1, v)) g_oldClear = 0;
    uint8_t* map = g_base + kMapUpdate; gap = m + 96 - (map + 5);
    if (memcmp(map, kMapUpdateCode, 8) || memcmp(g_base + kSetWaypoint, kSetWaypointCode, 8) || gap != int32_t(gap)) {
        hostLog(3, "GpsTools: cannot follow the open map, markers redraw the route once it is closed"); return nullptr;
    }
    g_mapUpdate = reinterpret_cast<void (*)(void*)>(m + 112); memcpy(&g_oldMap, map, 8); memcpy(give, map, 8);       // jump + 1 nop, the last 2 bytes stay
    rel = int32_t(gap); give[0] = 0xE9; memcpy(give + 1, &rel, 4); give[5] = 0x90; memcpy(&v, give, 8);
    g_stopsWork = !memcmp(g_base + kMakeIcon, kMakeIconCode, sizeof kMakeIconCode) && !memcmp(g_base + kDropIcon, kDropIconCode, sizeof kDropIconCode) && !memcmp(g_base + kAlloc, kAllocCode, sizeof kAllocCode);
    g_styles = !memcmp(g_base + kAddStyle, kStyleCode, sizeof kStyleCode) && !memcmp(g_base + kTakeStyle, kStyleCode, sizeof kStyleCode);
    g_colours = !memcmp(g_base + kColour, kStyleCode, sizeof kStyleCode); if (!g_colours) hostLog(3, "GpsTools: the game colours map icons differently, the stops have no colours");
    namesInit(); if (!g_names) hostLog(3, "GpsTools: the game keeps its texts differently, the lists show no place names");
    if (!g_styles) hostLog(3, "GpsTools: the game styles map icons differently, the minimap shows all stops");
    if (!g_stopsWork) hostLog(3, "GpsTools: the game makes map icons differently, no stops");
    padInit(); if (!write8(map, v)) g_oldMap = 0;
    uint8_t* pan = g_base + kMapPan; gap = m + 224 - (pan + 5);
    if (memcmp(pan, kMapPanCode, sizeof kMapPanCode) || gap != int32_t(gap)) { hostLog(3, "GpsTools: the game moves its map differently, the list of stops cannot be dragged"); return nullptr; }
    g_mapPan = reinterpret_cast<bool (*)(void*, const void*)>(m + 240); memcpy(&g_oldPan, pan, 8); memcpy(give, pan, 8);
    rel = int32_t(gap); give[0] = 0xE9; memcpy(give + 1, &rel, 4); memcpy(&v, give, 8); if (!write8(pan, v)) { g_oldPan = 0; g_mapPan = nullptr; }
    lookInit();
    uint8_t* icon = g_base + kMapIconAt; gap = m + 496 - (icon + 5);
    if (memcmp(icon, kMapIconAtCode, sizeof kMapIconAtCode) || gap != int32_t(gap)) hostLog(3, "GpsTools: the game selects its map icons differently, those behind the window show their names too");
    else { g_mapIconAt = reinterpret_cast<void (*)(void*, void*, const float*)>(m + 512); memcpy(&g_oldIconAt, icon, 8); memcpy(give, icon, 8); rel = int32_t(gap); give[0] = 0xE9; memcpy(give + 1, &rel, 4); give[5] = 0x90; memcpy(&v, give, 8); if (!write8(icon, v)) g_oldIconAt = 0; }
    return nullptr;
}
} // namespace

extern "C" __declspec(dllexport) int vise_plugin_init(const Host* host, PluginInfo* info) {
    if (!host || !info) return 1;
    if (host->size < 0x68 || host->major != 1 || host->minor < 5) return 2;
    g_host = host; g_listStop = false;
    *info = {sizeof(PluginInfo), 1, 5, {"GpsTools", 8}, {"1.7.1", 5}, {"local", 5}};
    ImageInfo img{}; img.size = sizeof img;
    if (!host->imageInfo || host->imageInfo(host->ctx, &img) || !img.base) return 3;
    g_base = reinterpret_cast<uint8_t*>(img.base);
    HMODULE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&onTick), &self);
    GetModuleFileNameW(self, g_dir, MAX_PATH); if (wchar_t* s = wcsrchr(g_dir, L'\\')) s[1] = 0;
    currentConfig();
    if (const char* error = install()) { hostLog(4, error); return 7; }
    const Str cutscene{"ANIMSCENE::_IS_CUTSCENE_PLAYING", 31};
    if (!host->callNative || !host->findNative || host->findNative(host->ctx, &cutscene, &g_cutsceneNative)) {
        g_cutsceneNative = 0; hostLog(3, "GpsTools: cannot see cutscenes, going by missions and the game's own routes only");
    }
    auto find = [&](const char* name, uint64_t& out) { Str n{name, strlen(name)}; return host->callNative && host->findNative && !host->findNative(host->ctx, &n, &out) && out; };
    if (!find("MAP::IS_WAYPOINT_ACTIVE", g_isWaypoint) || !find("MAP::_GET_WAYPOINT_COORDS", g_whereWaypoint) || !find("MAP::SET_WAYPOINT_OFF", g_dropWaypoint)
        || !find("HUD::_SET_NEW_WAYPOINT_AT_COORD", g_setWaypoint)) g_setWaypoint = 0;
    if (!find("GRAPHICS::DRAW_LIGHT_WITH_RANGE", g_lightNative) && !find("0xF206D80B2D261FB3", g_lightNative)) { g_lightNative = 0; hostLog(3, "GpsTools: the game's lights are not there, no glow on the road"); }
    { const Str event{"gps_tools:player", 16}; static uint64_t handle;
      if (host->size < sizeof(Host) || !host->listen || host->listen(host->ctx, &event, onPlayer, nullptr, &handle)) hostLog(3, "GpsTools: cannot follow the player, drives are not measured"); }
    { const Str event{"gps_tools:named", 15}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onNamed, nullptr, &handle); }
    { const Str event{"gps_tools:pace", 14}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onPace, nullptr, &handle); }
    { const Str event{"gps_tools:shut", 14}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onShut, nullptr, &handle); }
    { const Str event{"gps_tools:driven", 16}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onDriven, nullptr, &handle); }
    { const Str event{"gps_tools:demoed", 16}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onDemoed, nullptr, &handle); }
    { const Str event{"gps_tools:window", 16}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onWindow, nullptr, &handle); }
    { const Str event{"gps_tools:spots", 15}; static uint64_t handle; if (host->size >= sizeof(Host) && host->listen) host->listen(host->ctx, &event, onSpots, nullptr, &handle); }
    uint64_t h; if (host->onTick) host->onTick(host->ctx, onTick, nullptr, &h);
    hostLog(2, "GpsTools 1.7.1: ready");
    return 0;
}
extern "C" __declspec(dllexport) void vise_plugin_shutdown() {
    saveIfChanged(true); removeMenuPage(); listEnd(); fastTick(false);
    if (!g_hooked) return;       // the small jump page and this DLL stay loaded, in case a search is running
    write8(g_base + kSearch, g_oldHead); write8(g_base + kSeedCall, g_oldCall); write8(g_base + kHandOver, g_oldHandOver); if (g_oldClear) write8(g_base + kMapClear + 1, g_oldClear); if (g_oldMap) write8(g_base + kMapUpdate, g_oldMap); if (g_oldCut) write8(g_base + kCutLoop, g_oldCut); if (g_oldEnd) write8(g_base + kEndCut, g_oldEnd); if (g_oldPoints) write8(g_base + kPointsCall - 1, g_oldPoints); if (g_oldNearest) write8(g_base + kNearest, g_oldNearest); if (g_oldPan) write8(g_base + kMapPan, g_oldPan); if (g_oldIconAt) write8(g_base + kMapIconAt, g_oldIconAt); if (g_oldDraw) write8(g_base + kLineDraw, g_oldDraw); if (g_oldReady) write8(g_base + kLineReady - 3, g_oldReady); g_hooked = false;
}
