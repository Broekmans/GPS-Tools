// Windows only: loads the real plugin next to the real game code, without running the game.
// The game exe is mapped but never started. We build a road network in the game's own format, then
// call the game's search setup, junction search and route expansion with and without the plugin.
//   harness.exe <game_scarlett_master.exe> <GpsTools.asi> [vise-menu.asi: the stand-in or the real one | detours | detours2 | detours3 | detours4 | detours5 | detours6 | detours7 | detours8 | detours9 | detoursa | detoursb | detoursc | detoursd]
// The settings file next to the plugin is rewritten by the menu tests.
#include <array>
#include "../src/router.h"
#include "../src/listpaint.h"
#include "../src/listgroups.h"
#include <windows.h>
#include <cstdio>
#include <string>
using namespace fc;
static uint8_t* G; static void (*tick)(void*); static void* tickUser; static int fails;
#define CHECK(c) do { if (!(c)) { if (fails < 20) printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
struct Str { const char* p; uint64_t n; };
static int logged;
static void hlog(void*, uint32_t l, const Str* s) { logged++; printf("  [log %u] %.*s\n", l, int(s->n), s->p); }
static int hreg(void*, void (*f)(void*), void* u, uint64_t* h) { tick = f; tickUser = u; *h = 1; return 0; }
static int himg(void*, void* o) { memcpy((char*)o + 8, &G, 8); return 0; }
static LONG WINAPI crash(EXCEPTION_POINTERS* e) {
    printf("CRASH %08lx at rva %llx access %llx\n", e->ExceptionRecord->ExceptionCode, (unsigned long long)((uint8_t*)e->ExceptionRecord->ExceptionAddress - G), (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
    { const uint64_t* sp = reinterpret_cast<uint64_t*>(e->ContextRecord->Rsp); HMODULE p = GetModuleHandleA("GpsTools.asi"); for (int i = 0, k = 0; i < 2400 && k < 24; i++) { if (sp[i] - uint64_t(G) < 0xB0A0000) { printf("  stack +%x game %llx\n", i * 8, (unsigned long long)(sp[i] - uint64_t(G))); k++; } else if (p && sp[i] - uint64_t(p) < 0x80000) { printf("  stack +%x plugin %llx\n", i * 8, (unsigned long long)(sp[i] - uint64_t(p))); k++; } } }
    fflush(stdout); ExitProcess(3);
}
template <class T> static T& at(void* p, size_t o) { return *reinterpret_cast<T*>((uint8_t*)p + o); }

static std::vector<Junction> J; static std::vector<std::vector<Edge>> L; static std::vector<Edge> E;
static uint32_t add(float x, float y) { Junction j{}; j.x = x; j.y = y; j.id = uint32_t(J.size()) << 16; j.node = j.id; j.speedHalf = 0x4AB3;   /* 30 mph */  J.push_back(j); L.push_back({}); return J.size() - 1; }
static std::vector<uint32_t> mids;                          // points halfway a road, where trips start and end
static void road1(uint32_t a, uint32_t b, bool oneWay = false) {
    Edge e{}; e.length = uint16_t(std::hypot(J[a].x - J[b].x, J[a].y - J[b].y)); e.turnMask = 0xFFFF;
    e.target = J[b].id; e.lanesA = oneWay ? 0 : 1; e.lanesB = 1; L[a].push_back(e);
    e.target = J[a].id; e.lanesA = 1; e.lanesB = oneWay ? 0 : 1; L[b].push_back(e);
}
static void road(uint32_t a, uint32_t b, bool oneWay = false) {
    // The game never joins two real junctions directly: its two-step labels rely on a point between them.
    uint32_t m = add((J[a].x + J[b].x) / 2, (J[a].y + J[b].y) / 2); mids.push_back(m); road1(a, m, oneWay); road1(m, b, oneWay);
}
struct Bend { uint32_t a, b; std::vector<std::pair<float, float>> points; }; static std::vector<Bend> bends; static bool bendsLoaded = true;      // a road's real course: nodes that are no junctions
static uint8_t *pathfind, region[0x100], graph[16], ja[16], ea[16]; static std::vector<uint8_t> nodes, links;
static void publish() {
    add(0, 0); add(0, 0);                                    // the two junctions the game reserves per request
    E.clear(); for (size_t i = 0; i < J.size(); i++) { J[i].firstEdge = E.size(); J[i].edgeCount = L[i].size(); E.insert(E.end(), L[i].begin(), L[i].end()); }
    nodes.assign(J.size() * 0x34, 0); links.assign(E.size() * 0x20, 0);
    for (size_t i = 0; i < J.size(); i++) { uint8_t* n = &nodes[i * 0x34]; memcpy(n, &J[i], 12); at<uint32_t>(n, 0x14) = J[i].id; at<int16_t>(n, 0x26) = J[i].firstEdge; n[0x2C] = J[i].edgeCount; at<uint32_t>(n, 0xC) = 0x100; }
    for (size_t i = 0; i < E.size(); i++) { at<uint32_t>(&links[i * 0x20], 4) = E[i].target; links[i * 0x20 + 0x1A] = E[i].lanesA; links[i * 0x20 + 0x1B] = E[i].lanesB; }
    if (bendsLoaded) for (const Bend& b : bends) {
        const auto link = [&](uint32_t x, uint32_t y) { uint32_t i = J[x].firstEdge; while (E[i].target != J[y].id) i++; return i; };
        const uint32_t la = link(b.a, b.b), lb = link(b.b, b.a), first = nodes.size() / 0x34, l0 = links.size() / 0x20, k = b.points.size(); nodes.resize(nodes.size() + k * 0x34); links.resize(links.size() + 2 * k * 0x20); CHECK(l0 + 2 * k < 32768);
        for (uint32_t i = 0; i < k; i++) { uint8_t* n = &nodes[(first + i) * 0x34]; at<float>(n, 0) = b.points[i].first; at<float>(n, 4) = b.points[i].second; at<uint32_t>(n, 0x14) = (first + i) << 16; at<int16_t>(n, 0x26) = l0 + 2 * i; n[0x2C] = 2;      // without 0x100, the mark of a junction: the game goes on to the next point
            at<uint32_t>(&links[(l0 + 2 * i) * 0x20], 4) = i ? (first + i - 1) << 16 : J[b.a].id; at<uint32_t>(&links[(l0 + 2 * i + 1) * 0x20], 4) = i + 1 < k ? (first + i + 1) << 16 : J[b.b].id; }
        at<uint32_t>(&links[la * 0x20], 4) = first << 16; at<uint32_t>(&links[lb * 0x20], 4) = (first + k - 1) << 16;
    }
    at<void*>(region, 0) = nodes.data(); at<uint16_t>(region, 8) = nodes.size() / 0x34; at<void*>(region, 0x10) = links.data(); at<uint16_t>(region, 0x48) = 1;
    at<uint32_t>(ja, 4) = J.size(); at<void*>(ja, 8) = J.data(); at<uint32_t>(ea, 4) = E.size(); at<void*>(ea, 8) = E.data();
    at<void*>(graph, 0) = ja; at<void*>(graph, 8) = ea;
    at<void*>(pathfind, 0xC30) = region; at<void*>(pathfind, 0xB4F0) = graph; at<void*>(G, 0xA9E88C0) = pathfind;
}
// The GPS side: a manager with four slots, and a search task like the game's. Mode of the next request:
enum Ask { WAYPOINT, NOT_ASKED, SLOT1, COORD_IN_SLOT0 }; static Ask ask = WAYPOINT;
static uint8_t *slots_, manager[0x100], ctx[0x100], holder[0x20], task[0x400]; static bool cutscene, nativeFails; static int handed;
static void* startJob(uint8_t* job, uint8_t* req, uint32_t prio) { if (job == task + 0x2B0 && req == task + 0x210 && prio == 4) handed++; return job; }
static bool wpOn = true; static float wp[3]; static int dropped, placed, setFails; static bool misplace; static float placedAt[3];   // the player's waypoint
static uint8_t wpIcon[0x150]; static int mapSets; static float mapSetAt[3];
// The waypoint can be on an icon of the game's own; picked by the player the game takes its ring off again, set by the plugin it leaves the icon alone.
static uint8_t* wpNow = wpIcon; static bool picked; static uint32_t poiStyles[16][8]; static uint8_t* iconBy(uint32_t handle);
static void ring(uint8_t* p, bool on) { uint32_t& n = at<uint32_t>(p, 0x44); uint32_t* l = at<uint32_t*>(p, 0x48); if (!l) return; for (uint32_t i = 0; i < n; i++) if (l[i] == 0x3900F5CF) { if (!on) l[i] = l[--n]; return; } if (on) l[n++] = 0x3900F5CF; }
static bool ringed(uint8_t* p) { for (uint32_t i = 0; i < at<uint32_t>(p, 0x44); i++) if (at<uint32_t*>(p, 0x48)[i] == 0x3900F5CF) return true; return false; }
static void offIcon() { if (wpNow != wpIcon && picked) ring(wpNow, false); wpNow = wpIcon; picked = false; }
static void wpShow() { if (uint8_t* w = at<uint8_t*>(G, 0x74FC268)) at<void*>(w, 8) = wpOn ? wpNow : nullptr; }
static void mapClear(void*, uint32_t) { wpOn = false; offIcon(); wpShow(); }
static std::vector<uint32_t> bigOnly; static uint32_t wpHandle = 0x77701;
static void mapSet(void*, const float* xy, float z, void* follow) { offIcon(); if (follow) { uint32_t* t = static_cast<uint32_t*>(follow); CHECK(t[1] == 0x1FFFF); for (int i = 2; i < 12; i++) CHECK(!t[i]); wpNow = iconBy(t[0]); CHECK(wpNow && !wpOn); memcpy(wp, xy, 8); wp[2] = z; } else { if (!wpOn) { for (size_t i = 0; i < bigOnly.size(); i++) if (bigOnly[i] == at<uint32_t>(wpIcon, 0x140)) bigOnly.erase(bigOnly.begin() + i--); wpHandle += 0x100; at<uint32_t>(wpIcon, 0x140) = wpHandle; }      /* a new icon, with its own handle and without styles */ memcpy(wp, xy, 8); wp[2] = z; if (uint8_t* w = at<uint8_t*>(G, 0x74FC268)) memcpy(w + 0x14, wp, 8); } mapSetAt[0] = xy[0]; mapSetAt[1] = xy[1]; mapSetAt[2] = z; mapSets++; wpOn = true; wpShow(); }
static int heatLocks, heatHeld; static void heatLock(void* l) { CHECK(l == G + 0x92C73E8 && !heatHeld); heatLocks++; heatHeld++; } static void heatUnlock(void* l) { CHECK(l == G + 0x92C73E8 && heatHeld == 1); heatHeld--; }
static void jumpTo(uint32_t rva, void* to) { uint8_t* f = G + rva; DWORD o; VirtualProtect(f, 16, PAGE_EXECUTE_READWRITE, &o); f[0] = 0xFF; f[1] = 0x25; memset(f + 2, 0, 4); at<void*>(f, 6) = to; }
// The game's texts: a class with the plain-text function at +8, and entries with the text at +8.
static int locks, asks; static void lockText(void* cs) { CHECK(cs == G + 0xAB444B8 && !locks); locks++; } static void unlockText(void*) { CHECK(locks == 1); locks--; }
static void* findText(uint64_t* handle, uint32_t n, bool now, void* none) {
    static const void* kind[2]; kind[1] = G + 0x3756770; static const void *otherKind[2] = {}; static struct { const void* kind; const char* text; } e[8] = {{kind, "Sycamore Ave"}, {kind, "SR-45"}, {kind, "Burger \"Shot\" | Caf\xC3\xA9"}, {kind, "~BLIP_STYLE~"}, {otherKind, "no text"}, {kind, "Mission Blip: Dre'Quan"}, {kind, "The Unknown Stuntman"}, {kind, "Swamp Meditation"}};
    CHECK(locks == 1 && *handle == 0xFFFFFFFF00000000 && now && !none); asks++; return n == 0xA5A0BCE3 ? &e[0] : n == 0x9AC032E7 ? &e[1] : n == 0x1111 ? &e[2] : n == 0x2222 ? &e[3] : n == 0x3333 ? &e[4] : n == 0x4444 ? &e[5] : n == 0x6666 ? &e[6] : n == 0x8888 ? &e[7] : nullptr;
}
static int g_shortFind; static uint32_t ownText; static void* inTable(uint32_t parts, void* list, uint32_t n) { CHECK(locks == 1 && parts == 2 && list == (void*)&ownText); return n == ownText ? list : nullptr; }      // the game's own texts: one
static int hfind(void*, const Str* s, uint64_t* n) {
    const char* names[] = {"ANIMSCENE::_IS_CUTSCENE_PLAYING", "MAP::IS_WAYPOINT_ACTIVE", "MAP::_GET_WAYPOINT_COORDS", "MAP::SET_WAYPOINT_OFF", "HUD::_SET_NEW_WAYPOINT_AT_COORD", "GRAPHICS::DRAW_LIGHT_WITH_RANGE"};
    for (int i = 0; i < 6; i++) if (s->n == strlen(s->p) && !strcmp(s->p, names[i])) { *n = 77 + i; return 0; }
    return 1;
}
static float me[3]; static bool inCar = true, silent; static int stars;       // the player, as the script tells it: the text in quotes
static void (*hears)(void*, const Str*, const Str*); static void* hearsUser;
static void (*hearsName)(void*, const Str*, const Str*); static std::string tripSaid, nameAsked, driveSaid; static int driveSends; static void (*hearsDriven)(void*, const Str*, const Str*);
static int hlisten(void*, const Str* s, void (*f)(void*, const Str*, const Str*), void* u, uint64_t* h) { if (std::string(s->p, s->n) == "gps_tools:named") { hearsName = f; *h = 3; return 0; } if (std::string(s->p, s->n) == "gps_tools:driven") { hearsDriven = f; *h = 4; return 0; } if (std::string(s->p, s->n) != "gps_tools:player" || !h) return 1; hears = f; hearsUser = u; *h = 2; return 0; }
static void tell() { static int k; if (silent || !hears || ++k % 5) return; char t[100]; snprintf(t, 100, "\"%.2f %.2f %d %d\"", me[0], me[1], inCar, stars); Str n{"gps_tools:player", 16}, j{t, strlen(t)}; hears(hearsUser, &n, &j); }
struct Lit { float at[3], wide, strong; uint32_t colour; }; static std::vector<Lit> lit, litLast; static bool noLights;
static int hcall(void*, uint64_t n, uint8_t* c) {
    if (n == 82 && !noLights) { CHECK(at<uint32_t>(c, 0) == 0x130 && at<uint32_t>(c, 4) == 7); Lit l{}; memcpy(l.at, c + 0x10, 12); for (int i = 0; i < 3; i++) { const uint64_t v = at<uint64_t>(c, 0x20 + i * 8); CHECK(v < 256); l.colour |= uint32_t(v) << (8 * i); } l.wide = at<float>(c, 0x38); l.strong = at<float>(c, 0x40); lit.push_back(l); return 0; }
    if (n < 77 || n > 81 || at<uint32_t>(c, 0) != 0x130 || (n == 77 && nativeFails)) return 5;
    if (n == 77) at<uint64_t>(c, 0x110) = cutscene;
    if (n == 78) at<uint64_t>(c, 0x110) = wpOn;
    if (n == 79) memcpy(c + 0x110, wp, 12);
    if (n == 80) { wpOn = false; dropped++; offIcon(); wpShow(); }
    if (n == 81) { offIcon(); if (at<uint32_t>(c, 4) != 4 || at<uint64_t>(c, 0x10 + 24)) return 5; for (int i = 0; i < 3; i++) placedAt[i] = at<float>(c, 0x10 + i * 8); placed++; if (!setFails) memcpy(wp, placedAt, 12); if (misplace) wp[0] += 900; if (setFails) setFails--; else wpOn = true; if (uint8_t* w = at<uint8_t*>(G, 0x74FC268)) memcpy(w + 0x14, wp, 8); wpShow(); }
    return 0;
}
static void initGps() {
    slots_ = static_cast<uint8_t*>(calloc(4, 0x2FB90)); at<void*>(manager, 0x30) = slots_; at<void*>(G, 0x7BC7E88) = manager;
    slots_[0x2F990] = 4; at<void*>(task, 8) = ctx; at<void*>(ctx, 0x58) = holder;
    jumpTo(0x22ADAA0, (void*)mapClear);
    uint8_t* f = G + 0x16B11F0; DWORD o; VirtualProtect(f, 16, PAGE_EXECUTE_READWRITE, &o); f[0] = 0xFF; f[1] = 0x25; memset(f + 2, 0, 4); at<void*>(f, 6) = (void*)startJob;
}
static void handOver(const uint8_t* p) {
    if (ask == NOT_ASKED) return;
    uint8_t* slot = slots_ + (ask == SLOT1 ? 0x2FB90 : 0); at<void*>(holder, 8) = slot; memcpy(task + 0x210, p, 0xA0);
    uint8_t type = slot[0x2F990]; if (ask == COORD_IN_SLOT0) slot[0x2F990] = 1;
    int h = handed; reinterpret_cast<void* (*)(void*)>(G + 0x2948150)(task); CHECK(handed == h + 1); slot[0x2F990] = type;
}
static uint8_t pool[0x40], icons[16 * 0x150]; static uint32_t taken[16];        // the game's map icons
static void cleanIcons();
alignas(16) static uint8_t mapView[0x500], mapOwner[0x40]; static int mapPans; static bool viewGone; static float edgeX = 1e9f; static std::vector<float> steps;      // the open map's view: its centre at +0x300
static bool moveView(void* v, const float* by) { CHECK(v == (void*)mapView && !(uint64_t(by) & 15) && !by[2] && !by[3]); mapPans++; float *c = &at<float>(v, 0x300), x = c[0], y = c[1]; c[0] = std::fmin(c[0] + by[0], edgeX); c[1] += by[1]; steps.push_back(std::hypot(c[0] - x, c[1] - y)); return steps.back() > 0.001f; }
static void mapFrames(int ms) {       // the map is open: no plugin ticks, only the map's update (nothing pressed)
    uint8_t* w = at<uint8_t*>(G, 0x74FC268); static uint8_t cursor[0x200]; at<void*>(cursor, 0x30) = mapOwner; at<void*>(mapOwner, 0x10) = viewGone ? nullptr : mapView;
    for (int t = 0; t < ms; t += 20) { at<void*>(w, 8) = wpOn ? wpNow : nullptr; at<uint32_t>(w, 0x10) = 0x1FFFF; memcpy(w + 0x14, wp, 8); reinterpret_cast<void (*)(void*)>(G + 0x2325160)(cursor); memcpy(wpIcon + 0xD0, wp, 12); cleanIcons(); Sleep(20); }
}
static void deleteOnMap() { uint8_t* c = G + 0x232547F; reinterpret_cast<void (*)(void*, uint32_t)>(c + 5 + at<int>(c, 1))(G + 0x74FC268, 0); }     // what the map's call does
// The game's list of the player's markers, and the icon manager its own removal code asks.
alignas(32) static uint8_t lists[2 * 0x7A10]; static uint8_t listOwner[0x100]; static const uint32_t kKey = 0x7806E0A5; static bool keepIcons;
static uint8_t* list() { return lists + ((kKey >> 7) & 1) * 0x7A10 + 0x10 + 3 * 0x7A0; }
static int listed() { return at<int>(list(), 0x790); }
static void unlist(uint32_t handle) { int n = listed(); for (int k = 0; k < n; k++) if (at<uint32_t>(list(), 0x20 + k * 0x20) == handle) { memmove(list() + 0x10 + k * 0x20, list() + 0x30 + k * 0x20, (n - k - 1) * 0x20); at<int>(list(), 0x790) = n - 1; return; } }
static void* nothing() { return nullptr; }
static void icon(int i, float x, float y, uint32_t sprite = 0xF03D84C1) { static uint32_t uses[16]; uses[i]++; uint8_t* p = icons + i * 0x150; taken[i] = uses[i] << 24 | 0xFFFFFF; at<float>(p, 0xD0) = x; at<float>(p, 0xD4) = y; at<uint32_t>(p, 0x110) = sprite; at<uint32_t>(p, 0x140) = i << 8 | uses[i]; p[0x14A] = 0; if (sprite == 0xF03D84C1) { uint8_t* e = list() + 0x10 + listed() * 0x20; at<float>(e, 0) = x; at<float>(e, 4) = y; at<uint32_t>(e, 0x10) = i << 8 | uses[i]; at<int>(list(), 0x790)++; } }
static void noIcon(int i) { unlist(at<uint32_t>(icons + i * 0x150, 0x140)); taken[i] = (taken[i] & 0xFF000000) | 7; }       // the old values stay behind, as in the game
static void cleanIcons() { for (int i = 0; i < 16; i++) if ((taken[i] & 0xFFFFFF) == 0xFFFFFF && icons[i * 0x150 + 0x14A] == 1) taken[i] = (taken[i] & 0xFF000000) | 7; }    // the game does this every frame
static void initIcons() { memset(lists, 0x80, sizeof lists); lists[((kKey >> 7) & 1) * 0x7A10 + 3] = kKey & 0x7F; memset(list(), 0, 0x7A0); at<uint32_t>(list(), 0) = kKey; at<uint32_t>(listOwner, 0x98) = 2; at<void*>(listOwner, 0xA0) = lists; at<void*>(G, 0x74FC268) = listOwner;
    static void* table[32]; for (auto& t : table) t = (void*)nothing; static void* manager[4] = {table}; at<void*>(G, 0x999ABD0) = manager; at<uint32_t>(pool, 0x30) = 0xFFFFFF; at<void*>(pool, 0) = icons; at<uint32_t>(pool, 8) = 0x150; at<uint32_t>(pool, 0xC) = 16; at<void*>(pool, 0x28) = taken; for (int i = 0; i < 16; i++) taken[i] = 7; at<void*>(G, 0x7BC6828) = pool; icon(0, 100, 100, 0xE2C1401B); }
struct Row { char label[80]; char kind; float v, lo, hi, step; void* cb; void* user; bool used; };
static std::string slurp(const std::string& p) { std::string t; if (FILE* f = fopen(p.c_str(), "rb")) { char b[4096]; t.assign(b, fread(b, 1, sizeof b, f)); fclose(f); } return t; }
static std::string bindings; static bool noGround, shiftDown; static float pressAt[3]; static int nextIcon; static void* lastPlace;
static void* gameAlloc(size_t n) { CHECK(n == 0x20); return lastPlace = _aligned_malloc(n, 16); }
static void placeGone(void* p, int) { _aligned_free(p); }
static void* gameIcon(void* mgr, uint32_t kind, uint8_t** place) {
    CHECK(mgr == at<void*>(G, 0x999ABD0) && kind == 0x85C4987B && at<void*>(*place, 0) == G + 0x66E0090 && at<uint16_t>(*place, 8) == 0x168);
    int i = 0; for (int k = 0; k < 6 && !i; k++) { const int slot = 10 + nextIcon++ % 6; if ((taken[slot] & 0xFFFFFF) != 0xFFFFFF) i = slot; } if (!i) { puts("  NO FREE PIN"); fflush(stdout); return nullptr; }
    icon(i, at<float>(*place, 0x10), at<float>(*place, 0x14), 0xE2C1401B); at<void*>(icons + i * 0x150, 0x120) = nullptr; *place = nullptr; return icons + i * 0x150;
}
static uint8_t colourOf[16][0x18];
static uint32_t shown[16];      // the game only draws a pin again for its first colour
static void colour(uint8_t* icon, uint32_t c) { size_t i = (icon - icons) / 0x150; CHECK(icon >= icons && i >= 10 && i < 16); if (!at<void*>(icon, 0x120)) shown[i] = c; at<uint32_t>(colourOf[i], 0x10) = c; colourOf[i][0x14] = 1; at<void*>(icon, 0x120) = colourOf[i]; }      // never on an icon of the game
static uint32_t colourAt(uint32_t h) { uint8_t* p = icons + (h >> 8) * 0x150; return at<void*>(p, 0x120) ? shown[h >> 8] : 0; }
static uint8_t* iconBy(uint32_t h) { uint32_t i = h >> 8; return i < 10 && taken[i] == ((h & 0xFF) << 24 | 0xFFFFFF) ? icons + i * 0x150 : nullptr; }
static uint32_t poi(int i, float x, float y) { icon(i, x, y, 0x6C0F5967); uint8_t* p = icons + i * 0x150; poiStyles[i][0] = 0xB10E6543; at<uint32_t>(p, 0x44) = 1; at<uint32_t*>(p, 0x48) = poiStyles[i]; return at<uint32_t>(p, 0x140); }
// icons with the style that keeps them off the minimap
static void addStyle(uint8_t* icon, uint32_t style) { if (style == 0x3900F5CF) { CHECK(icon >= icons && !ringed(icon)); ring(icon, true); return; } CHECK(style == 0xB170E8AF); uint32_t h = at<uint32_t>(icon, 0x140); for (uint32_t x : bigOnly) CHECK(x != h); bigOnly.push_back(h); }
static void takeStyle(uint8_t* icon, uint32_t style) { if (style == 0x3900F5CF) { ring(icon, false); return; } CHECK(style == 0xB170E8AF); uint32_t h = at<uint32_t>(icon, 0x140); size_t n = bigOnly.size(); for (size_t i = 0; i < bigOnly.size(); i++) if (bigOnly[i] == h) { bigOnly.erase(bigOnly.begin() + i); break; } CHECK(bigOnly.size() + 1 == n); }
static bool onMinimap(uint32_t h) { for (uint32_t x : bigOnly) if (x == h) return false; return true; }
static void mapPress(void* cursor) {       // stands in for 0x2325160
    uint8_t* c = static_cast<uint8_t*>(cursor); if (c[0xB0] != 1 || noGround) return; uint8_t* w = at<uint8_t*>(G, 0x74FC268);
    if (c[0xB1] == 1) { if (wpOn && at<uint32_t>(c, 0x7C) == at<uint32_t>(wpNow, 0x140)) deleteOnMap(); else if (uint8_t* p = iconBy(at<uint32_t>(c, 0x7C))) { offIcon(); wpNow = p; picked = true; ring(p, true); memcpy(wp, p + 0xD0, 12); wpOn = true; } else { offIcon(); memcpy(wp, pressAt, 12); wpOn = true; wpHandle += 0x100; at<uint32_t>(wpIcon, 0x140) = wpHandle; } c[0xB1] = 0; }
    c[0xB0] = 0; at<void*>(w, 8) = wpOn ? wpNow : nullptr; memcpy(w + 0x14, wp, 8); memset(wpIcon + 0xD0, 0, 12);       // the icon has no place until the next frame
}
static bool mapAsk(void* cursor) { static_cast<uint8_t*>(cursor)[0xB0] = 1; return true; }      // stands in for 0x2324150
static void press(float x, float y, uint32_t hover = 0) {
    static uint8_t cursor[0x200]; uint8_t* w = at<uint8_t*>(G, 0x74FC268); at<void*>(w, 8) = wpOn ? wpNow : nullptr; at<uint32_t>(w, 0x10) = 0x1FFFF; memcpy(wpIcon + 0xD0, wp, 12); memcpy(w + 0x14, wp, 8); at<uint32_t>(wpIcon, 0x140) = wpHandle;
    pressAt[0] = x; pressAt[1] = y; cursor[0xB0] = cursor[0xB1] = 1; at<uint32_t>(cursor, 0x7C) = hover; auto update = reinterpret_cast<void (*)(void*)>(G + 0x2325160);
    if (noGround) { update(cursor); update(cursor); CHECK(cursor[0xB1]); shiftDown = false; noGround = false; } update(cursor); CHECK(!cursor[0xB0] && !cursor[0xB1]);
}
static int stopIcons() { int n = 0; for (int i = 10; i < 16; i++) n += (taken[i] & 0xFFFFFF) == 0xFFFFFF && !icons[i * 0x150 + 0x14A]; return n; }
static int offMinimap() { int n = wpOn && !onMinimap(wpHandle); for (int i = 10; i < 16; i++) n += (taken[i] & 0xFFFFFF) == 0xFFFFFF && !icons[i * 0x150 + 0x14A] && !onMinimap(at<uint32_t>(icons + i * 0x150, 0x140)); return n; }      // live icons only: a style goes with its icon
static void clickEnd() { press(0, 0, wpNow == wpIcon ? wpHandle : at<uint32_t>(wpNow, 0x140)); }      // on the waypoint itself
static void wipe() { for (int i = 0; i < 12 && wpOn; i++) clickEnd(); CHECK(!wpOn && !stopIcons()); }      // the whole route: end after end
static uint32_t stopNear(float x, float y) { for (int i = 10; i < 16; i++) { uint8_t* p = icons + i * 0x150; if ((taken[i] & 0xFFFFFF) == 0xFFFFFF && !p[0x14A] && std::hypot(at<float>(p, 0xD0) - x, at<float>(p, 0xD4) - y) < 1) return at<uint32_t>(p, 0x140); } return 0; }
static void ticks(int ms) { for (int t = 0; t < ms; t += 50) { Sleep(50); if (uint8_t* w = at<uint8_t*>(G, 0x74FC268)) memcpy(wpIcon + 0xD0, w + 0x14, 8); tell(); tick(tickUser); if (!keepIcons) cleanIcons(); } }
struct Out { std::vector<uint32_t> path; float length; bool found; };
static bool smallRoads;                                      // ask for the search without the rule for small roads (0x1000 at +0x4C)
static Out run(uint32_t s, uint32_t g, bool gps = true) {
    alignas(32) static uint8_t p[0x200]; static uint32_t list[0xA00 + 64]; for (int i = 0; i < 64; i++) list[0xA00 + i] = 0xDEADBEEF; static uint8_t res[0x40]; memset(p, 0, sizeof p); memset(res, 0, sizeof res);
    static uint8_t tls[0x4000]; static void* slots[1200]; memset(tls, 1, sizeof tls); for (auto& x : slots) x = tls;
    void** teb = reinterpret_cast<void**>(NtCurrentTeb()); void* own = teb[0x58 / 8];
    reinterpret_cast<void (*)(void*)>(G + 0xCF2700)(p);      // the game's own defaults, then what the GPS task sets
    p[0x88] = 1; p[0x8A] = p[0x8B] = 1; p[0x8C] = 1; at<uint32_t>(p, 0x28) = gps ? 0xA00 : 0x200; at<uint32_t>(p, 0x2C) = 3; at<uint32_t>(p, 0x48) = 0; p[0x54] |= 0xD;
    { static bool once; if (!once) { once = true; printf("  request defaults: +4C %x +50 %x +54 %x +58 %x +5C %x +60 %x +64 %x +68 %x +70 %x +88 %x\n", at<uint32_t>(p, 0x4C), at<uint32_t>(p, 0x50), at<uint32_t>(p, 0x54), at<uint32_t>(p, 0x58), at<uint32_t>(p, 0x5C), at<uint32_t>(p, 0x60), at<uint32_t>(p, 0x64), at<uint32_t>(p, 0x68), at<uint32_t>(p, 0x70), at<uint32_t>(p, 0x88)); } }
    at<uint32_t>(p, 0x5C) = 0xFFFFFFFF; if (smallRoads) at<uint32_t>(p, 0x4C) |= 0x1000;
    at<void*>(res, 0) = list;
    memcpy(p, &J[s], 12); memcpy(p + 0x10, &J[g], 12); if (gps) handOver(p);
    teb[0x58 / 8] = slots;
    reinterpret_cast<void (*)(void*, void*)>(G + 0x1478650)(p, res);
    at<uint32_t>(p, 0x20) = J[s].id; at<uint32_t>(p, 0x24) = J[g].id;
    reinterpret_cast<void (*)()>(G + 0x531C4A0)();
    bool found = p[0x30] == 1;
    if (found) reinterpret_cast<void (*)(void*, void*)>(G + 0x1435C6E + at<int>(G, 0x1435C6A))(p, res);      // through the game's own call, where the plugin may have its step
    for (int i = 0; i < 64; i++) CHECK(list[0xA00 + i] == 0xDEADBEEF); CHECK(at<void*>(res, 0) == list && at<uint32_t>(p, 0x28) == (gps ? 0xA00u : 0x200u) && at<uint32_t>(res, 0xC) <= 0xA00);
    teb[0x58 / 8] = own;
    Out o; o.found = found; o.length = at<float>(res, 0x10); for (uint32_t i = 0; i < at<uint32_t>(res, 0xC) && found; i++) o.path.push_back(list[i] >> 16);
    if (tick) tick(tickUser);
    return o;
}
static void labels(uint32_t s, uint32_t g) {
    const Label* a = reinterpret_cast<Label*>(G + 0x8D7ABE0); const Label* b = a + 65000; Router R; struct W : World { bool allowed(const Junction&, const Junction&, const Edge&, bool) override { return true; } uint32_t cost(const Junction&, const Edge&) override { return 0; } Dir direction(uint32_t, uint32_t) override { return {}; } } w;
    w.junctions = J.data(); w.junctionCount = J.size(); w.edges = E.data(); w.edgeCount = E.size(); Route r; bool ok = R.fromLabels(w, a, b, s, g, r);
    printf("  labels %d:", ok); for (auto& t : r.steps) printf(" %u", t.junction); puts(""); for (auto* l : {&a[s], &b[s], &a[g], &b[g]}) printf("   start/goal A,B: %u next %d next2 %d bits %d\n", l->cost, l->next, l->next2, l->bits); printf("   s %u edges %d first %u -> %u; g %u edges %d\n", s, J[s].edgeCount, J[s].firstEdge, E[J[s].firstEdge].target >> 16, g, J[g].edgeCount);
    for (auto& t : r.steps) printf("   %u: A %u %d %d %d | B %u %d %d %d\n", t.junction, a[t.junction].cost, a[t.junction].next, a[t.junction].next2, a[t.junction].bits, b[t.junction].cost, b[t.junction].next, b[t.junction].next2, b[t.junction].bits);
}
static float corners(const Out& o) {          // scored like the mod does it, on the final road points
    float c = 0;
    for (size_t i = 1; i + 1 < o.path.size(); i++) {
        const Junction &a = J[o.path[i - 1]], &b = J[o.path[i]], &d = J[o.path[i + 1]]; if (b.edgeCount < 3) continue;
        float ax = a.x - b.x, ay = a.y - b.y, bx = d.x - b.x, by = d.y - b.y, la = std::hypot(ax, ay), lb = std::hypot(bx, by);
        c += cornerWeight({ax / la, ay / la}, {bx / lb, by / lb});
    }
    return c;
}
static void show(const char* n, const Out& o) { printf("  %-22s %s, %zu points, %.0f m, %.1f corners\n", n, o.found ? "found" : "NOT FOUND", o.path.size(), o.length, corners(o)); }

// The mapped exe has no imports bound; the search only needs memset and memchr from the C runtime.
static void bindRuntime() {
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(G + reinterpret_cast<IMAGE_DOS_HEADER*>(G)->e_lfanew);
    auto d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(G + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        const char* dll = reinterpret_cast<char*>(G + d->Name); if (_strnicmp(dll, "vcruntime", 9) && _strnicmp(dll, "api-ms-win-crt", 14)) continue;
        HMODULE m = LoadLibraryA(dll); if (!m) continue;
        auto n = reinterpret_cast<uint64_t*>(G + d->OriginalFirstThunk), a = reinterpret_cast<uint64_t*>(G + d->FirstThunk);
        for (; *n; n++, a++) if (!(*n >> 63)) if (FARPROC f = GetProcAddress(m, reinterpret_cast<char*>(G + *n + 2))) {
            DWORD o; VirtualProtect(a, 8, PAGE_READWRITE, &o); *a = uint64_t(f); VirtualProtect(a, 8, o, &o); }
    }
}
// F11 and the window in front, as the plugin sees them; and what it sends to the popup script.
static bool mouseDown, keyDown; static int keyCode = VK_F11; static std::string sent, listText; static int listSends; static int sends;
static SHORT WINAPI fakeKey(int k) { if (k == VK_SHIFT) return SHORT(0x8000); if (k == VK_LBUTTON && mouseDown) return SHORT(0x8000); if (k == 'T' && shiftDown) return SHORT(0x8000); return k == keyCode && keyDown ? SHORT(0x8000) : 0; }
// The mouse over a game window of 2560 x 1440; the list's own window is never made here, it would show up on the screen.
static POINT mouse;
static BOOL WINAPI fakeCursor(POINT* p) { *p = mouse; return 1; }
static HOOKPROC hookProc; static bool noHook; static int unhooked;      // the keyboard, as Windows hands it to a hook
static HHOOK WINAPI fakeHook(int id, HOOKPROC f, HINSTANCE, DWORD) { if (noHook || id != WH_KEYBOARD_LL) return nullptr; hookProc = f; return reinterpret_cast<HHOOK>(5); }
static BOOL WINAPI fakeUnhook(HHOOK) { hookProc = nullptr; unhooked++; return 1; }
static bool keyTo(int vk, bool down) { if (!hookProc) return false; KBDLLHOOKSTRUCT k{}; k.vkCode = vk; k.scanCode = MapVirtualKeyA(vk, 0); return hookProc(HC_ACTION, down ? WM_KEYDOWN : WM_KEYUP, reinterpret_cast<LPARAM>(&k)) == 1; }      // true: the game does not get it
static HWND WINAPI fakeFront() { return reinterpret_cast<HWND>(1); }
// The game's line drawing: what it was asked to draw. The four pushes before our stand-in are undone.
struct Drawn { uint32_t first, count, before, after; float r, g, b, edge; int others; bool own; float half, half2; }; static std::vector<Drawn> drawn; static const uint8_t* linesReal;
static void lineDraw(uint8_t* lines, void* a, void* b, void* c, float f, bool g) {
    uint8_t* l = at<uint8_t*>(lines, 0x20); CHECK(a == (void*)1 && b == (void*)2 && c == (void*)3 && f == 0.5f && g && at<uint32_t>(lines, 0x54) == 0x1234);
    drawn.push_back({at<uint32_t>(l, 0x60), at<uint32_t>(l, 0x70), at<uint32_t>(l, 0x74), at<uint32_t>(l, 0x84), at<float>(l, 0), at<float>(l, 4), at<float>(l, 8), at<float>(l, 0x18), l[0xA8 + 0xA4] + l[2 * 0xA8 + 0xA4] + l[3 * 0xA8 + 0xA4], lines == linesReal, at<float>(l, 0x30), at<float>(l, 0xA8 + 0x30)});
}
static BOOL WINAPI fakeClient(HWND, RECT* r) { *r = {0, 0, 2560, 1440}; return 1; }
static BOOL WINAPI fakeToScreen(HWND, POINT*) { return 1; }
static HWND WINAPI fakeWindow(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void*) { return nullptr; }
static DWORD WINAPI fakePid(HWND, DWORD* pid) { if (pid) *pid = GetCurrentProcessId(); return 1; }
static int hemit(void*, const Str* name, const Str* text, uint32_t) { if (std::string(name->p, name->n) == "gps_tools:drive") { driveSaid.assign(text->p, text->n); driveSends++; return 0; } if (std::string(name->p, name->n) == "gps_tools:trip") { tripSaid.assign(text->p, text->n); return 0; } if (std::string(name->p, name->n) == "gps_tools:name") { nameAsked.assign(text->p, text->n); return 0; } if (std::string(name->p, name->n) == "gps_tools:stops") { listText.assign(text->p, text->n); listSends++; return 0; } sends++; sent.assign(text->p, text->n); CHECK(std::string(name->p, name->n) == "gps_tools:popup"); printf("  popup: %s\n", sent.c_str()); return 0; }
static bool named(const char* names) { std::string w = std::string("\"names\":\"") + names + "\""; const bool ok = listText.find(w) != listText.npos; if (!ok) printf("    list %s, wanted %s\n", listText.c_str(), w.c_str()); return ok; }
static int fakeKeys(HMODULE m) {
    auto b = reinterpret_cast<uint8_t*>(m); auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew); int n = 0;
    for (auto d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress); d->Name; d++) {
        auto o = reinterpret_cast<uint64_t*>(b + d->OriginalFirstThunk), a = reinterpret_cast<uint64_t*>(b + d->FirstThunk);
        for (; *o; o++, a++) if (!(*o >> 63)) { const char* f = reinterpret_cast<char*>(b + *o + 2); void* to = !strcmp(f, "GetAsyncKeyState") ? (void*)fakeKey : !strcmp(f, "GetWindowThreadProcessId") ? (void*)fakePid : !strcmp(f, "GetCursorPos") ? (void*)fakeCursor : !strcmp(f, "GetForegroundWindow") ? (void*)fakeFront : !strcmp(f, "GetClientRect") ? (void*)fakeClient : !strcmp(f, "ClientToScreen") ? (void*)fakeToScreen : !strcmp(f, "SetWindowsHookExW") ? (void*)fakeHook : !strcmp(f, "UnhookWindowsHookEx") ? (void*)fakeUnhook : !strcmp(f, "CreateWindowExW") ? (void*)fakeWindow : nullptr;
            if (to) { DWORD p; VirtualProtect(a, 8, PAGE_READWRITE, &p); *a = uint64_t(to); VirtualProtect(a, 8, p, &p); n++; } }
    }
    return n;
}
// The game's list of markers on the road, one frame at a time, and ground that rises 1 m in 10 to the east, 0.2 m above the road points.
struct Shown { float at[4], facing[4], turn[4], size[4], none[4]; uint32_t kind, colour; uint64_t zero, noPicture, flags; };
static std::vector<Shown> shownNow, shownLast; alignas(16) static uint8_t shownList[128 * 0xD0]; static bool noRoad, otherArrows; static int groundAsks;
static void showMarker(const Shown* m) { CHECK(!(reinterpret_cast<uintptr_t>(m) & 15) && m->noPicture == 0xFFFFFFFF003FFFFF && !m->zero && !m->flags); shownNow.push_back(*m); }
static bool groundUnder(const float* p, float* z, float* up) { CHECK(!(reinterpret_cast<uintptr_t>(p) & 15) && !(reinterpret_cast<uintptr_t>(up) & 15)); groundAsks++; if (noRoad) return false; *z = p[0] * 0.1f + 0.2f; up[0] = -0.0995037f; up[1] = 0; up[2] = 0.9950372f; return true; }
static void frame() {
    if (otherArrows) { Shown o{}; o.turn[0] = -1.55f; o.size[0] = o.size[2] = 1.5f; o.size[1] = 0.3f; o.kind = 0x0C5B4035; shownNow.push_back(o); }
    { Shown o{}; o.turn[0] = 0.1f; o.size[1] = 0.6f; o.kind = 0x0C5B4035; shownNow.push_back(o); o.turn[0] = -1.57f; o.kind = 0x94FDAE17; shownNow.push_back(o); }      // an arrow that stands, a cylinder that lies: neither is a road arrow
    CHECK(shownNow.size() < 20); for (size_t i = 0; i < shownNow.size(); i++) memcpy(shownList + i * 0xD0, &shownNow[i], sizeof(Shown));
    at<void*>(G, 0x9162C08) = shownList; at<uint16_t>(G, 0x9162C10) = uint16_t(shownNow.size()); at<uint16_t>(G, 0x9162C12) = 128; shownNow.clear(); lit.clear(); ticks(50); shownLast = shownNow; litLast = lit;
}
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0); SetUnhandledExceptionFilter(crash); if (argc < 3) return 2;
    G = reinterpret_cast<uint8_t*>(uintptr_t(LoadLibraryExA(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES)));
    if (!G) { printf("cannot map the game: %lu\n", GetLastError()); return 2; }
    bindRuntime(); initGps(); initIcons();
    at<uint32_t>(G, 0x8D7ABC8) = 65000; at<void*>(G, 0x8D7ABD0) = calloc(65002, 32);   // the search heap, made at game start
    pathfind = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    // City grid with 60 and 90 m blocks; every other street in the middle is one-way. A diagonal
    // avenue made of short jogs is the shortest way, so the game's route has many corners.
    const int N = 14; uint32_t id[N][N]; float px[N], x = 0; for (int i = 0; i < N; i++) { px[i] = x; x += i % 2 ? 60 : 90; }
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) id[r][c] = add(px[c] + (r % 2) * 25.f, px[r]);
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) { if (c + 1 < N) road(id[r][c], id[r][c + 1], r % 4 == 2); if (r + 1 < N) road(id[r][c], id[r + 1][c], c % 4 == 2); }
    for (int i = 0; i + 1 < N; i += 2) road(id[i][i], id[i + 1][i + 1]);
    publish(); const uint32_t s = mids.front(), g = mids.back();

    puts("game code alone"); Out a = run(s, g); show("", a); if (a.path.empty() || a.path.back() != g) { labels(s, g); printf("  expanded:"); for (auto v : a.path) printf(" %u", v); puts(""); } CHECK(a.found); CHECK(!a.path.empty() && a.path.front() == s && a.path.back() == g);
    Out t0 = run(s, g, false);
    std::string ini = argv[2]; ini = ini.substr(0, ini.find_last_of('\\') + 1) + "GpsTools.ini";
    std::string original = slurp(ini);
    if (argc == 4 && !strncmp(argv[3], "detours", 7) && argv[3][7] < '7') { size_t k = original.find("DetourMarkers=0"); CHECK(k != std::string::npos); original[k + 14] = '1'; FILE* f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); }
    HMODULE m = LoadLibraryA(argv[2]); if (!m) { printf("cannot load the plugin: %lu\n", GetLastError()); return 2; }
    struct { uint32_t size; uint16_t ma, mi; void* ctx; void* f[28]; } host{}; host.size = 0xF0; host.ma = 1; host.mi = 10;
    host.f[0] = (void*)hlog; host.f[1] = (void*)hreg; host.f[10] = (void*)himg; host.f[6] = (void*)hcall; host.f[8] = (void*)hfind; host.f[13] = (void*)hemit; host.f[11] = (void*)hlisten; CHECK(fakeKeys(m) == 9); uint8_t info[0x38] = {};
    uint8_t before4[8]; memcpy(before4, G + 0x2948AC8, 8); uint8_t before5[8]; memcpy(before5, G + 0x1435C68, 8);
    uint8_t before[5][8], before2[2][8], before3[2][8]; memcpy(before3[0], G + 0x226ABE0, 8); memcpy(before3[1], G + 0x2267DB0, 8); memcpy(before2[0], G + 0x29481C8, 8); memcpy(before2[1], G + 0x22DAAC0, 8); memcpy(before[4], G + 0x2325160, 8); memcpy(before[3], G + 0x232547F, 8); memcpy(before[2], G + 0x2948150, 8); memcpy(before[0], G + 0x531C4A0, 8); memcpy(before[1], G + 0x531C688, 8);
    if (argc == 4 && strchr("bf", argv[3][strlen(argv[3]) - 1])) { jumpTo(0x37580D0, (void*)findText); G[0x37580DE] = G[0x37580DF] = 0x90; }      // VISE has its jump there before we start
    int rc = reinterpret_cast<int (*)(void*, void*)>(GetProcAddress(m, "vise_plugin_init"))(&host, info); CHECK(rc == 0); if (rc) return 1; jumpTo(0x22E06E0, (void*)mapSet); jumpTo(0x4B40, (void*)lockText); jumpTo(0x4D9DAB0, (void*)unlockText); jumpTo(0x37580D0, (void*)findText); CHECK(G[0x2325160] == 0xE9);
    puts("with the plugin"); Out b = run(s, g); show("", b);
    CHECK(b.found); CHECK(!b.path.empty() && b.path.front() == s && b.path.back() == g); CHECK(corners(b) < corners(a));
    for (size_t i = 0; i + 1 < b.path.size(); i++) { bool ok = false; const Junction& j = J[b.path[i]]; for (int k = 0; k < j.edgeCount; k++) { const Edge& e = E[j.firstEdge + k]; ok |= e.target >> 16 == b.path[i + 1] && e.lanesB; } if (!ok) if (fails < 5) printf("  bad hop %u -> %u\n", b.path[i], b.path[i + 1]); CHECK(ok); }
    puts("other searches (traffic) are left alone"); Out t1 = run(s, g, false); CHECK(t0.path == t1.path);
    auto same_ = [&](const char* n, bool kept) { if (tick) tick(tickUser); Out o = run(s, g); bool ok = o.path == (kept ? a.path : b.path); printf("  %-44s %s\n", n, ok ? "ok" : "WRONG"); CHECK(ok); };
    const bool detours = argc == 4 && !strncmp(argv[3], "detours", 7);
    if (argc == 4 && !strcmp(argv[3], "first")) {      // a first install: no file next to the plugin, and none may appear
        puts("no files, and a drive to the end"); const std::string dir = ini.substr(0, ini.find_last_of('\\') + 1); auto files = [&] { std::string l; WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA((dir + "GpsTools*").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do l += std::string(d.cFileName) + " "; while (FindNextFileA(h, &d)); FindClose(h); } return l; };
        CHECK(files() == "GpsTools.asi "); wpOn = false; ticks(600); memcpy(me, &J[s], 12); memcpy(wp, &J[g], 12); wpOn = true; Out o = run(s, g); ticks(1500); CHECK(o.path == b.path);
        for (uint32_t v : o.path) { for (;;) { const float x = J[v].x - me[0], y = J[v].y - me[1], d = std::hypot(x, y), m = std::fmin(15, d); if (d < 1) break; me[0] += x * m / d; me[1] += y * m / d; ticks(50); } }
        ticks(1000); wpOn = false; ticks(3000); keyDown = true; ticks(200); keyDown = false; ticks(2500);      // arrived, and the key to compare
        printf("  files: %s\n", files().c_str()); CHECK(files().find("trips") == std::string::npos && files().find("routes") == std::string::npos && files().find("graph") == std::string::npos);
        printf(fails ? "%d checks FAILED\n" : "all checks passed\n", fails); return fails != 0;
    }
    puts("missions and scripted events keep the game's route");
    uint8_t& flag = at<uint8_t>(G, 0x9E40E38); uint8_t& other = slots_[0x2FB90 + 0x2F990];
    ask = SLOT1; same_("route in another GPS slot", true); ask = COORD_IN_SLOT0; same_("script route in the waypoint's slot", true);
    ask = NOT_ASKED; at<float>(task, 0x210) = 1; for (int i = 0; i < 1; i++) { ask = SLOT1; run(g, s); ask = WAYPOINT; run(g, s); ask = NOT_ASKED; same_("request nobody recognises", true); }
    ask = WAYPOINT; same_("own waypoint", false);
    flag = 1; same_("own waypoint during a mission", true); flag = 0; same_("own waypoint after the mission", false);
    cutscene = true; same_("own waypoint during a cutscene", true); cutscene = false; same_("own waypoint after the cutscene", false);
    for (int i = 1; i < 4; i++) { uint8_t& t = slots_[i * 0x2FB90 + 0x2F990]; t = 2; same_("own waypoint next to a script's route", true); t = 0; } same_("own waypoint after that route ended", false); (void)other;
    nativeFails = true; same_("cutscene check unavailable", false); flag = 1; same_("mission, cutscene check unavailable", true); flag = 0;
    std::string csv = ini.substr(0, ini.find_last_of('\\') + 1) + "GpsTools-trips.csv";
        auto lines = [&] { std::string t = slurp(csv); int n = 0; for (char ch : t) n += ch == '\n'; return n; };
        auto last = [&] { std::string t = slurp(csv); size_t e = t.find_last_not_of("\r\n"), b = t.rfind('\n', e); return t.substr(b + 1, e - b); };
        auto begin = [&] { wpOn = false; ticks(600); memcpy(me, &J[s], 12); memcpy(wp, &J[g], 12); wpOn = true; Out o = run(s, g); ticks(600); return o; };
        auto drive = [&](const Out& o, float part, float speed) { float left = 0; size_t i = 1; float all = o.length * part, done = 0;      // along the route, at so many metres per second
            while (i < o.path.size() && done < all) { left = speed * 0.05f; while (left > 0 && i < o.path.size()) { const Junction& t = J[o.path[i]]; float d = std::hypot(t.x - me[0], t.y - me[1]); if (d <= left) { me[0] = t.x; me[1] = t.y; left -= d; done += d; i++; } else { me[0] += (t.x - me[0]) * left / d; me[1] += (t.y - me[1]) * left / d; done += left; left = 0; } } ticks(50); } };
    if (argc == 3) {             // needs no menu
        puts("drives are measured"); nativeFails = false; DeleteFileA(csv.c_str());
        { Out o = begin(); ticks(1500); drive(o, 0.96f, 300); ticks(1000); wpOn = false; ticks(600); std::string l = last(); printf("  %s\n", l.c_str());   // waits first, stands still 1 s at the end
          CHECK(lines() == 2 && l.find(",arrived,mod,5.3") != l.npos && l.find(",0,0,") != l.npos); float t = 0, still = 0, foot = 0, driven = 0; const char* q = l.c_str(); for (int k = 0; k < 12; k++) q = strchr(q, ',') + 1; sscanf(q, "%f,%f,%f,%f", &t, &still, &foot, &driven);
          printf("    %.1f s, %.1f still, %.0f m\n", t, still, driven); CHECK(t > 7 && t < 12 && still > 0.7f && still < 2 && foot == 0 && driven > o.length * 0.85f && driven < o.length * 1.02f); }
        { Out o = begin(); stars = 2; drive(o, 0.4f, 300); stars = 0; wpOn = false; ticks(600); CHECK(lines() == 3 && last().find(",cancelled,mod,") != std::string::npos && last().find(",0,2,") != std::string::npos); }
        { Out o = begin(); drive(o, 0.05f, 300); wpOn = false; ticks(600); CHECK(lines() == 3); }                                        // too short
        { Out o = begin(); drive(o, 0.3f, 300); run(s, g); ticks(300); flag = 1; ticks(600); CHECK(lines() == 4 && last().find(",mission,mod,") != std::string::npos && last().find(",1,0,") != std::string::npos); flag = 0; ticks(300); }
        { Out o = begin(); drive(o, 0.3f, 300); me[0] += 900; ticks(600); CHECK(lines() == 5 && last().find(",jumped,mod,") != std::string::npos); me[0] -= 900; ticks(300); }
        { Out o = begin(); inCar = false; drive(o, 0.3f, 300); inCar = true; wpOn = false; ticks(600); CHECK(lines() == 5); }                // on foot only
        { Out o = begin(); drive(o, 0.3f, 300); keyDown = true; ticks(200); keyDown = false; ticks(300); Out o2 = run(s, g); ticks(1500); CHECK(lines() == 6 && last().find(",switched,mod,") != std::string::npos);     // F11: the rest is a drive of its own
          memcpy(me, &J[s], 8); ticks(300); run(s, g); ticks(600); drive(o2, 0.4f, 300); wpOn = false; ticks(600); CHECK(lines() == 7 && last().find(",cancelled,game,24.0") != std::string::npos); printf("  %s\n", last().c_str()); wpOn = true; keyDown = true; ticks(200); keyDown = false; run(s, g); ticks(1500); }
        { Str n{"gps_tools:player", 16}; for (const char* bad : {"", "\"", "null", "\"nan 1 1 0\"", "{\"x\":1}", "\"1 2\""}) { Str j{bad, strlen(bad)}; hears(nullptr, &n, &j); } hears(nullptr, &n, nullptr); }
        { begin(); me[0] += 5000; wpOn = false; ticks(600); wpOn = true; run(s, g); ticks(900); CHECK(lines() == 7); me[0] -= 5000; }       // far from the route: said in the log, not measured
        puts("after a mission the route is drawn again");
        memcpy(wp, &J[g], 12); wpOn = true; ticks(300); dropped = placed = 0; flag = 1; ticks(300); run(s, g); ticks(4000); CHECK(!dropped); flag = 0; ticks(2000); CHECK(!dropped); ticks(2500); CHECK(dropped == 1 && placed == 1 && wpOn);
        { Out o = run(s, g); CHECK(o.path == b.path); } ticks(4500); CHECK(dropped == 1);                                              // once
        flag = 1; ticks(300); flag = 0; ticks(4500); CHECK(dropped == 1);                                                               // nothing of ours was kept
        flag = 1; ticks(300); run(s, g); wpOn = false; flag = 0; ticks(4500); CHECK(dropped == 1 && !wpOn); wpOn = true; run(s, g);     // the player removed it
        ask = SLOT1; run(s, g); ask = WAYPOINT; ticks(4500); CHECK(dropped == 1); run(s, g); DeleteFileA(csv.c_str());                  // the mission's own route
    }
    if (detours) { nativeFails = false; ticks(300);
        puts("detours past the player's markers");
        { auto passes = [&](const Out& o, float x, float y) { float d = 1e9f; for (uint32_t p : o.path) d = std::fmin(d, std::hypot(J[p].x - x, J[p].y - y)); return d < 60; };
          auto sound = [&](const Out& o) { CHECK(o.found && !o.path.empty() && o.path.front() == s && o.path.back() == g); for (size_t i = 0; i + 1 < o.path.size(); i++) { bool ok = false; const Junction& j = J[o.path[i]]; for (int k = 0; k < j.edgeCount; k++) { const Edge& e = E[j.firstEdge + k]; ok |= e.target >> 16 == o.path[i + 1] && e.lanesB; }
              if (!ok) { printf("    bad hop %u (%.0f %.0f) -> %u (%.0f %.0f):", o.path[i], j.x, j.y, o.path[i + 1], J[o.path[i + 1]].x, J[o.path[i + 1]].y); for (int k = 0; k < j.edgeCount; k++) printf(" %u/%d%d", E[j.firstEdge + k].target >> 16, E[j.firstEdge + k].lanesA, E[j.firstEdge + k].lanesB); puts(""); } CHECK(ok); } };
          const Junction &A = J[id[N - 1][0]], &B = J[id[0][N - 1]], &C = J[id[N - 2][2]], &D = J[id[3][9]]; memcpy(me, &J[s], 12); memcpy(wp, &J[g], 12); wpOn = true; ticks(300); Out o = run(s, g); CHECK(o.path == b.path && !passes(o, A.x, A.y)); ticks(3500); dropped = 0; sends = 0;
          if (!strcmp(argv[3], "detours")) {
          icon(3, A.x, A.y); icon(4, 0, 0, 0x52262ADB); ticks(800); CHECK(!dropped); ticks(2200); CHECK(dropped == 1 && wpOn); o = run(s, g); show("one marker", o); sound(o); CHECK(passes(o, A.x, A.y)); ticks(600); CHECK(sends == 1 && sent.find("\"via\":1") != sent.npos);
          icon(5, B.x, B.y); ticks(3000); CHECK(dropped == 2); o = run(s, g); show("two, in opposite corners", o); sound(o); CHECK(passes(o, A.x, A.y) && passes(o, B.x, B.y));
          icon(6, C.x, C.y); icon(7, D.x, D.y); ticks(3000); CHECK(dropped == 3); o = run(s, g); show("four: three are used", o); sound(o); CHECK(passes(o, A.x, A.y) + passes(o, B.x, B.y) + passes(o, C.x, C.y) + passes(o, D.x, D.y) >= 3);
          noIcon(5); noIcon(6); noIcon(7); ticks(3000); CHECK(dropped == 4); o = run(s, g); CHECK(passes(o, A.x, A.y) && !passes(o, B.x, B.y)); ticks(2500); CHECK(dropped == 4);
          flag = 1; ticks(300); o = run(s, g); CHECK(o.path == a.path); icon(5, B.x, B.y); ticks(3000); CHECK(dropped == 4); noIcon(5); flag = 0; ticks(6000); CHECK(dropped == 5); o = run(s, g); ticks(2500);          // missions: nothing, after it the detour is back
          CHECK(passes(o, A.x, A.y));
          } else if (argv[3][7] == '3') {
          auto go = [&](float x, float y) { for (;;) { float d = std::hypot(x - me[0], y - me[1]), m = std::fmin(130, d); if (d < 1) break; me[0] += (x - me[0]) * m / d; me[1] += (y - me[1]) * m / d; ticks(300); } };      // a jump looks like another savegame
          { icon(8, 90000, 0); icon(3, A.x, A.y); icon(9, 90000, 500); ticks(3000); run(s, g); CHECK(listed() == 3); keepIcons = true; go(A.x - 100, A.y); ticks(300); CHECK(listed() == 3); go(A.x - 20, A.y); ticks(300);       // removed: from the list and the map, only that one
            CHECK(listed() == 2 && icons[3 * 0x150 + 0x14A] == 1 && !icons[8 * 0x150 + 0x14A] && !icons[9 * 0x150 + 0x14A]); CHECK(at<uint32_t>(list(), 0x20) >> 8 == 8 && at<uint32_t>(list(), 0x40) >> 8 == 9); dropped = 0; keepIcons = false; ticks(3000); CHECK(!dropped && listed() == 2); o = run(s, g); CHECK(o.path == b.path);
            me[0] = 90000; me[1] = 0; ticks(900); CHECK(listed() == 2); noIcon(8); noIcon(9); memcpy(me, &J[s], 12); ticks(3000); run(s, g);                                     // at a marker that was not part of the route: it stays
            const float side = 100; icon(3, A.x - side, A.y + side); ticks(3000); o = run(s, g); CHECK(listed() == 1); go(A.x, A.y); ticks(300); go(A.x + 300, A.y); ticks(300); CHECK(listed() == 0); memcpy(me, &J[s], 12); ticks(600);    // beside the road
            FILE* f = fopen(ini.c_str(), "wb"); fputs("RemoveMarkers=0\r\n", f); fclose(f); ticks(1200); icon(3, A.x, A.y); ticks(3000); run(s, g); go(A.x, A.y); ticks(600); CHECK(listed() == 1); o = run(s, g); CHECK(o.path == b.path); noIcon(3);
            f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); memcpy(me, &J[s], 12); ticks(3000); run(s, g); DWORD old; VirtualProtect(G + 0x22E0AC0, 1, PAGE_EXECUTE_READWRITE, &old); G[0x22E0AC0] ^= 1;
            icon(3, A.x, A.y); ticks(3000); run(s, g); go(A.x, A.y); ticks(600); CHECK(listed() == 1); G[0x22E0AC0] ^= 1; noIcon(3); memcpy(me, &J[s], 12); ticks(3000); run(s, g); }          // another game version: only a line in the log
          } else if (argv[3][7] == '4') {
          puts("  the route is taken away"); auto fresh = [&] { wpOn = true; memcpy(me, &J[s], 12); ticks(1000); icon(3, A.x, A.y); ticks(3000); Out q = run(s, g); ticks(1000); CHECK(passes(q, A.x, A.y)); };
          run(s, g); icon(8, 90000, 0); fresh(); CHECK(listed() == 2); dropped = 0; wpOn = false; ticks(900); CHECK(listed() == 2); ticks(1600); CHECK(listed() == 0 && !dropped && !wpOn);      // the skipped one too
          run(s, g); icon(8, 90000, 0); fresh(); dropped = 0; deleteOnMap(); CHECK(!wpOn && listed() == 0 && icons[3 * 0x150 + 0x14A] == 1 && icons[8 * 0x150 + 0x14A] == 1); ticks(2500); CHECK(!dropped);                        // at once, with the map open
          run(s, g); icon(8, 90000, 0); fresh(); flag = 1; deleteOnMap(); CHECK(listed() == 2); ticks(600); flag = 0; ticks(4000); CHECK(listed() == 2); noIcon(8); noIcon(3);     // in a mission nothing goes
          run(s, g); icon(8, 90000, 0); fresh(); for (int k = 0; k < 60; k++) { float x = J[g].x - me[0], y = J[g].y - me[1], d = std::hypot(x, y), m = std::fmin(100, d); if (d < 1) break; me[0] += x * m / d; me[1] += y * m / d; ticks(300); }
          wpOn = false; ticks(3000); CHECK(listed() == 1 && at<uint32_t>(list(), 0x20) >> 8 == 8); noIcon(8);                                   // arrived: a skipped one stays
          } else if (argv[3][7] == '6') {
          auto fresh = [&] { wpOn = true; memcpy(me, &J[s], 12); ticks(1000); icon(3, A.x, A.y); ticks(3000); Out q = run(s, g); ticks(1000); CHECK(passes(q, A.x, A.y)); }; run(s, g);
          fresh(); wpOn = false; ticks(700); wpOn = true; ticks(3000); CHECK(listed() == 1);                                                    // only moved
          flag = 1; ticks(600); wpOn = false; ticks(2000); flag = 0; ticks(6000); CHECK(listed() == 1); noIcon(3);                              // a mission took it
          run(s, g); fresh(); me[0] += 900; wpOn = false; ticks(3500); CHECK(listed() == 1); noIcon(3);                                         // another savegame
          { run(s, g); fresh(); keyDown = true; ticks(200); keyDown = false; ticks(1500); run(s, g); ticks(500); wpOn = false; ticks(3000); CHECK(listed() == 1); keyDown = true; ticks(200); keyDown = false; ticks(3000); CHECK(listed() == 1); noIcon(3); }     // switched off: no detour, markers stay
          } else if (argv[3][7] && strchr("789abcdefghijklmnopqrstuvwxyzABC", argv[3][7])) {
          puts("  stops, clicked on the map"); static uint8_t kinds[0x200]; at<uint32_t>(kinds, 0x118) = 0x85C4987B; at<void*>(G, 0x74FC260) = kinds; { DWORD old; VirtualProtect(G + 0x66E0090, 64, PAGE_READWRITE, &old); at<void*>(G, 0x66E0090 + 32) = (void*)placeGone; } jumpTo(0xC1C150, (void*)gameIcon); jumpTo(0x4F97130, (void*)gameAlloc); jumpTo(0xC1BB10, (void*)addStyle); jumpTo(0x17F70E0, (void*)takeStyle); jumpTo(0x2A577E0, (void*)colour);
          auto mini = [&](int all) { std::string t = original; size_t k = t.find("MinimapStops=1"); CHECK(k != t.npos); t[k + 13] = char('0' + all); FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); }; if (argv[3][7] != '8') mini(0);
          { uint8_t* body = G + 0x2325166; DWORD old; VirtualProtect(body, 32, PAGE_EXECUTE_READWRITE, &old);      // after the 6 bytes the plugin moved: undo them and go to our map
            const uint8_t undo[] = {0x48, 0x83, 0xC4, 0x68, 0x5F, 0x5E, 0xFF, 0x25, 0, 0, 0, 0}; memcpy(body, undo, 12); at<void*>(body, 12) = (void*)mapPress; }
          const float gx = J[g].x, gy = J[g].y; auto start = [&] { wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(A.x, A.y); CHECK(wpOn && !stopIcons()); };      // the plugin has to know where the player is now
          auto order = [&](const Out& q, float x1, float y1, float x2, float y2) { size_t a = q.path.size(), b2 = a; for (size_t i = 0; i < q.path.size(); i++) { if (a == q.path.size() && std::hypot(J[q.path[i]].x - x1, J[q.path[i]].y - y1) < 60) a = i; if (std::hypot(J[q.path[i]].x - x2, J[q.path[i]].y - y2) < 60) b2 = i; } return a < b2 && b2 < q.path.size(); };
          auto go = [&](float x, float y) { for (;;) { float d = std::hypot(x - me[0], y - me[1]), m = std::fmin(130, d); if (d < 1) break; me[0] += (x - me[0]) * m / d; me[1] += (y - me[1]) * m / d; ticks(300); } };
          const Junction& B = J[b.path[b.path.size() / 2]];
          if (argv[3][7] == '7') {
          start(); run(s, g); shiftDown = true; press(gx, gy); CHECK(stopIcons() == 1 && stopNear(A.x, A.y) && wp[0] == gx); o = run(s, g); CHECK(passes(o, A.x, A.y)); mapSets = 0; mapFrames(900); CHECK(mapSets == 0);      // taken along by the waypoint's own search
          dropped = 0; ticks(2500); CHECK(!dropped && stopIcons() == 1); icon(8, 25, 25); ticks(2500); CHECK(!dropped); noIcon(8);                                                    // markers do nothing by default
          press(0, 0, stopNear(A.x, A.y)); CHECK(!stopIcons() && wpOn && wp[0] == gx); mapFrames(800); CHECK(mapSets == 1); o = run(s, g); CHECK(o.path == b.path);                    // a press on a stop
          puts("  two in the player's order, then driven past"); start(); press(B.x, B.y); press(gx, gy); CHECK(stopIcons() == 2); o = run(s, g); CHECK(order(o, A.x, A.y, B.x, B.y)); Out one = o;
          start(); wpOn = false; ticks(2500); press(B.x, B.y); press(A.x, A.y); press(gx, gy); CHECK(stopIcons() == 2); o = run(s, g); CHECK(order(o, B.x, B.y, A.x, A.y) && o.path != one.path);
          CHECK(onMinimap(stopNear(B.x, B.y)) && !onMinimap(stopNear(A.x, A.y)) && !onMinimap(wpHandle)); ticks(3000); CHECK(stopIcons() == 2 && offMinimap() == 2);        // the next one only; and they stay
          keyDown = true; ticks(200); keyDown = false; ticks(600); wpOn = true; run(s, g); CHECK(offMinimap() == 0); keyDown = true; ticks(200); keyDown = false; ticks(1500); wpOn = true; run(s, g); ticks(300); CHECK(offMinimap() == 2 && stopIcons() == 2);      // the mod off and on
          { char want[200]; snprintf(want, sizeof want, "{\"mode\":1,\"s\":\"%.0f,%.0f,1;%.0f,%.0f,2;%.0f,%.0f\",\"names\":\"||\",\"colours\":\"FFD22E|FF821A|\",\"icons\":\"||\",\"dev\":1,\"since\":", B.x, B.y, A.x, A.y, gx, gy); CHECK(!listText.compare(0, strlen(want), want) && listText.find("-1.00") == listText.npos); listSends = 0; ticks(4500); CHECK(listSends == 2 || listSends == 3); }
          CHECK(colourAt(stopNear(B.x, B.y)) == 0xFF2ED2FF && colourAt(stopNear(A.x, A.y)) == 0xFF1A82FF); mini(1); CHECK(offMinimap() == 0 && stopIcons() == 2); mini(0); CHECK(offMinimap() == 2);      // the setting
          dropped = 0; me[0] = B.x; me[1] = B.y; ticks(900); CHECK(colourAt(stopNear(A.x, A.y)) == 0xFF1A82FF && listText.find(",2;") != listText.npos); CHECK(stopIcons() == 1 && stopNear(A.x, A.y) && onMinimap(stopNear(A.x, A.y)) && !onMinimap(wpHandle)); CHECK(listText.find("\"s\":\"" + std::to_string(int(std::lround(A.x))) + ",") != listText.npos); go(A.x, A.y); ticks(900); CHECK(!stopIcons() && onMinimap(wpHandle)); { char want[80]; snprintf(want, sizeof want, "\"mode\":1,\"s\":\"%.0f,%.0f\"", gx, gy); CHECK(listText.find(want) != listText.npos); } ticks(2000); CHECK(!dropped); wpOn = false; wpShow(); ticks(2500); CHECK(listText.find("\"mode\":0,\"s\":\"\"") != listText.npos);      // the end stays in the list until it is reached
          start(); press(gx, gy); ticks(600); CHECK(listText.find(";") != listText.npos); shiftDown = false; Sleep(400); press(B.x, B.y); ticks(600); { char want[80]; snprintf(want, sizeof want, "\"mode\":1,\"s\":\"%.0f,%.0f\"", B.x, B.y); CHECK(listText.find(want) != listText.npos); } shiftDown = true;      // an ordinary click: only that place in the list
          } else if (argv[3][7] == 'c') {
          puts("  a route that comes back past the start keeps its stops"); shiftDown = true; { DWORD old; uint8_t *end = G + 0x2948200, *stub = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)), was[8];
            memcpy(was, end, 8); VirtualProtect(end, 8, PAGE_EXECUTE_READWRITE, &old); const uint8_t out[] = {0x89, 0xCB, 0x89, 0xD8, 0x5E, 0x5B, 0xC3}, in[] = {0x53, 0x56, 0x48, 0x89, 0xCE, 0x31, 0xDB, 0xFF, 0x25, 0, 0, 0, 0}; memcpy(end, out, 7); memcpy(stub, in, 13); at<void*>(stub, 13) = G + 0x29481C8;
            auto first = [&](const void* t, std::vector<uint32_t> v) { return reinterpret_cast<uint32_t (*)(const void*, const uint32_t*, uint32_t)>(stub)(t, v.data(), uint32_t(v.size())); }; uint8_t other[8];      // where the game begins to draw
            start(); press(gx, gy); run(s, g); CHECK(first(task, {1, 2, 3, 1, 4}) == 0 && first(task, {1, 2}) == 0 && first(other, {1, 2, 3, 1, 4}) == 3 && first(other, {1, 2, 3}) == 0 && first(other, {1}) == 0);
            flag = 1; run(s, g); CHECK(first(task, {1, 2, 3, 1, 4}) == 3); flag = 0; run(s, g); CHECK(first(task, {1, 2, 3, 1, 4}) == 0); ask = SLOT1; run(s, g); CHECK(first(task, {1, 2, 3, 1, 4}) == 3); run(g, s); ask = WAYPOINT; run(s, g); CHECK(first(task, {1, 2, 3, 1, 4}) == 0); memcpy(end, was, 8); }
          puts("  a route that passes its end on the way to a stop keeps its stops"); {      // the game's own code, from its start to its end around the step
            uint8_t* fn = static_cast<uint8_t*>(VirtualAlloc(nullptr, 128, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)); memcpy(fn, G + 0x2948460, 43);
            const uint8_t in[] = {0x48, 0x8D, 0x71, 0x50, 0x4C, 0x8B, 0xB9, 0xD0, 0, 0, 0, 0x45, 0x8B, 0x37, 0x49, 0x8D, 0x87, 0x90, 0, 0, 0, 0x48, 0x89, 0x44, 0x24, 0x48, 0xFF, 0x25, 0, 0, 0, 0}; memcpy(fn + 43, in, sizeof in); at<void*>(fn, 43 + sizeof in) = G + 0x2948AC9;
            alignas(32) static uint8_t data[0xC000], other[0x100]; alignas(16) uint8_t was[16]; void* had = at<void*>(task, 0xD0); memcpy(was, task + 0x50, 16);
            auto kept = [&](uint8_t* t, const std::vector<std::array<float, 2>>& v) { float* to = reinterpret_cast<float*>(t + 0x50); to[0] = 1008; to[1] = 500; to[2] = to[3] = 0; at<void*>(t, 0xD0) = data; at<int>(data, 0) = int(v.size());
              for (size_t i = 0; i < v.size(); i++) { float* q = reinterpret_cast<float*>(data + 0x90 + i * 16); q[0] = v[i][0]; q[1] = v[i][1]; q[2] = q[3] = 0; } reinterpret_cast<void (*)(void*)>(fn)(t); return at<int>(data, 0); };
            std::vector<std::array<float, 2>> past, over; for (int x = 800; x <= 1400; x += 10) past.push_back({float(x), 502}); for (int x = 1400; x >= 1000; x -= 10) past.push_back({float(x), 494});      // past the end at 2 m, on to a stop, back on the other side of the road
            over = past; over.push_back({990, 494}); over.push_back({980, 494}); const int all = int(past.size());
            start(); press(gx, gy); run(s, g); const int ours = kept(task, past), ours2 = kept(task, over), game = kept(other, past), few = kept(task, {{900, 500}, {950, 500}});
            printf("    %d points: ours keeps %d, and %d of %d; the game's own %d\n", all, ours, ours2, all + 2, game); CHECK(ours == all && ours2 == all && game < 30 && few == 2);
            flag = 1; run(s, g); CHECK(kept(task, past) == game); flag = 0; run(s, g); CHECK(kept(task, past) == all); at<void*>(task, 0xD0) = had; memcpy(task + 0x50, was, 16); }
          puts("  the list on the open map: dragging its rows"); { uint8_t* pan = G + 0x22DAAC5; DWORD old; VirtualProtect(pan, 8, PAGE_EXECUTE_READWRITE, &old); const uint8_t yes[] = {0x48, 0x83, 0xC4, 0x60, 0x5E, 0xB0, 1, 0xC3}; memcpy(pan, yes, 8); CHECK(G[0x22DAAC0] == 0xE9); }
          auto pans = [&] { float by[4] = {1, 1}; return reinterpret_cast<bool (*)(void*, const void*)>(G + 0x22DAAC0)(wp, by); };
          auto row = [&](int i, int n) { const float k = 1440 / 1080.f; mouse = {LONG((40 + 100) * k), LONG(1440 - (40 + listHeight(n)) * k + (kListHead + kListRow * (i + 0.5f)) * k)}; };
          auto drag = [&](int from, int to, int n) { mapFrames(100); row(from, n); mapFrames(60); CHECK(pans()); mouseDown = true; CHECK(!pans()); mapFrames(60); row(to, n); CHECK(!pans()); mapFrames(60); mouseDown = false; mapSets = 0; mapFrames(60); CHECK(!pans()); mapFrames(1000); CHECK(pans()); };
          auto listed_ = [&](std::vector<const Junction*> v) { ticks(600); std::string w = "\"s\":\""; char t[60]; for (size_t i = 0; i < v.size(); i++) { if (i + 1 < v.size()) snprintf(t, 60, "%.0f,%.0f,%d;", v[i]->x, v[i]->y, int(i) + 1); else snprintf(t, 60, "%.0f,%.0f\"", v[i]->x, v[i]->y); w += t; } bool ok = listText.find(w) != listText.npos; if (!ok) printf("    list %s, wanted %s\n", listText.c_str(), w.c_str()); CHECK(ok); };
          const Junction& Z = J[g]; start(); press(B.x, B.y); press(gx, gy); run(s, g); ticks(600); listed_({&A, &B, &Z});
          { const int n = logged; drag(0, 1, 3); CHECK(logged > n); }      // the log is written while the map is open
          CHECK(mapSets == 1 && wp[0] == gx && stopIcons() == 2); o = run(s, g); CHECK(order(o, B.x, B.y, A.x, A.y)); listed_({&B, &A, &Z}); CHECK(colourAt(stopNear(B.x, B.y)) == 0xFF2ED2FF && colourAt(stopNear(A.x, A.y)) == 0xFF1A82FF);
          drag(1, 1, 3); CHECK(mapSets == 0); listed_({&B, &A, &Z});                                             // let go where it was
          drag(2, 0, 3); CHECK(mapSets == 1 && std::hypot(wp[0] - A.x, wp[1] - A.y) < 1 && stopIcons() == 2 && stopNear(gx, gy) && stopNear(B.x, B.y) && !stopNear(A.x, A.y)); listed_({&Z, &B, &A}); ticks(3000); CHECK(stopIcons() == 2 && wpOn);      // the end becomes the first stop
          drag(0, 2, 3); CHECK(mapSets == 1 && wp[0] == gx && stopIcons() == 2); listed_({&B, &A, &Z}); o = run(s, g); CHECK(order(o, B.x, B.y, A.x, A.y));                                                   // and back
          mapFrames(60); row(0, 3); mouseDown = true; mapFrames(60); { const float x = wp[0]; press(D.x, D.y); CHECK(wp[0] == x && stopIcons() == 2); } mouse = {100, 100}; mouseDown = false; mapFrames(60); Sleep(400); mapFrames(60);      // a press on the list does nothing on the map
          mouse = {100, 100}; mapFrames(60); mouseDown = true; CHECK(pans()); press(D.x, D.y); mouseDown = false; CHECK(std::hypot(wp[0] - D.x, wp[1] - D.y) < 1 && stopIcons() == 3); mapFrames(60);                                                       // beside it the map is itself
          { std::string t = original; size_t k = t.find("MapList=1"); CHECK(k != t.npos); t[k + 8] = '0'; FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); row(0, 4); mapFrames(60); mouseDown = true; CHECK(pans()); mapFrames(60); mouseDown = false; mapFrames(60); f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); }      // switched off
          mouse = {0, 0}; wipe(); CHECK(!stopIcons());
          { const uint32_t P = poi(9, A.x, A.y); uint8_t* p = icons + 9 * 0x150; shiftDown = true; start(); press(0, 0, stopNear(A.x, A.y)); wpOn = false; offIcon(); ticks(2500); shiftDown = false; Sleep(400); press(0, 0, P); shiftDown = true; press(gx, gy); CHECK(wpNow != p && ringed(p)); run(s, g);
            drag(0, 1, 2); CHECK(wpNow == p && wpOn && ringed(p) && stopIcons() == 1 && stopNear(gx, gy)); drag(0, 1, 2); CHECK(wpNow != p && wpOn && wp[0] == gx && !stopIcons() && ringed(p) && iconBy(P)); wipe(); mapFrames(200); CHECK(!ringed(p)); offIcon(); mouse = {0, 0}; }      // an icon of the game's own
          } else if (argv[3][7] == 'p') { shiftDown = true; Out o;
          puts("  moving the list by its title"); { uint8_t* pan = G + 0x22DAAC5; DWORD old; VirtualProtect(pan, 8, PAGE_EXECUTE_READWRITE, &old); const uint8_t yes[] = {0x48, 0x83, 0xC4, 0x60, 0x5E, 0xB0, 1, 0xC3}; memcpy(pan, yes, 8); }
          auto pans = [&] { float by[4] = {1, 1}; return reinterpret_cast<bool (*)(void*, const void*)>(G + 0x22DAAC0)(wp, by); }; const float gx = J[g].x, gy = J[g].y, k = 1440 / 1080.f, H = listHeight(3), W = kListWidth;
          wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(A.x, A.y); press(B.x, B.y); press(gx, gy); run(s, g); ticks(600); mapFrames(60);
          auto title = [&](float left, float top) { return POINT{LONG(left + 50 * k), LONG(top + 20 * k)}; }; float left = 40 * k, top = 1440 - (40 + H) * k;
          auto value = [&](const char* key) { std::string t = slurp(ini); size_t at = t.find(std::string("\n") + key + "="); return at == t.npos ? -9.f : float(atof(t.c_str() + at + strlen(key) + 2)); };
          mouse = title(left, top); mapFrames(60); CHECK(pans()); mouseDown = true; CHECK(!pans()); mapFrames(100); mouseDown = false; mapFrames(60); ticks(900); CHECK(value("MapListX") == -1);                       // only a click
          mapFrames(60); mouse = title(left, top); mapFrames(60); mouseDown = true; mapFrames(60); mouse.x += 900; mouse.y -= 500; mapFrames(60); CHECK(!pans()); mouseDown = false; mapSets = 0; mapFrames(60); CHECK(!mapSets && stopIcons() == 2); ticks(900); left += 900; top -= 500;
          { const float x = value("MapListX"), y = value("MapListY"); printf("    now at %.1f%%, %.1f%%\n", x, y); CHECK(std::fabs(x - 100 * left / (2560 - W * k)) < 0.3f && std::fabs(y - 100 * top / (1440 - H * k)) < 0.3f); }
          Sleep(400); mapFrames(60); auto rowAt = [&](int i) { mouse = {LONG(left + 100 * k), LONG(top + (kListHead + kListRow * (i + 0.5f)) * k)}; }; rowAt(0); mapFrames(60); mouseDown = true; mapFrames(60); rowAt(1); mapFrames(60); mouseDown = false; mapFrames(1000); o = run(s, g); CHECK(order(o, B.x, B.y, A.x, A.y));      // its rows go along
          puts("  resizing it by its corner"); { auto corner = [&](float size, int rows, int view = kViewRoute) { return POINT{LONG(left + (kListWidth - 6) * k * size), LONG(top + (listHeight(rows, true, view) - 6) * k * size)}; }; const std::string was = listText; const float hx = left, hy = top;
            mouse = corner(1, 3); mapFrames(400); CHECK(pans()); mouseDown = true; CHECK(!pans()); mapFrames(60); mouseDown = false; mapFrames(400); ticks(900); CHECK(value("MapListSize") == 100);      // a click alone changes nothing
            auto drag = [&](float from, float to, int rows = 3, int view = kViewRoute) { mouse = corner(from, rows, view); mapFrames(400); mouseDown = true; mapFrames(60); const POINT p = corner(to, rows, view); for (int i = 1; i <= 5; i++) { mouse.x += (p.x - mouse.x) / (6 - i); mouse.y += (p.y - mouse.y) / (6 - i); mapFrames(20); CHECK(!pans()); } mapFrames(40); mouseDown = false; mapSets = 0; mapFrames(400); CHECK(pans() && !mapSets); ticks(900); printf("    %.2f -> %.2f: %.0f%% at %.1f%%, %.1f%%\n", from, to, value("MapListSize"), value("MapListX"), value("MapListY")); };
            auto still = [&](float size, float tall) { CHECK(std::fabs(value("MapListX") - 100 * hx / (2560 - W * k * size)) < 0.4f && std::fabs(value("MapListY") - 100 * hy / (1440 - tall * k * size)) < 0.4f); };      // the top left stays
            drag(1, 1.3f); CHECK(std::fabs(value("MapListSize") - 130) <= 1); still(1.3f, H); const float is = value("MapListSize") / 100;
            { auto rowIn = [&](int i) { mouse = {LONG(left + 100 * k * is), LONG(top + (kListHead + kListRow * (i + 0.5f)) * k * is)}; }; const std::string had = listText; rowIn(0); mapFrames(60); mouseDown = true; mapFrames(60); rowIn(1); mapFrames(60); mouseDown = false; mapFrames(1000); run(s, g); ticks(600); CHECK(listText.substr(listText.find("\"s\"")) != had.substr(had.find("\"s\"")));      // the rows are where they are drawn
              rowIn(0); mapFrames(400); mouseDown = true; mapFrames(60); rowIn(1); mapFrames(60); mouseDown = false; mapFrames(1000); run(s, g); }
            drag(is, 0.3f); CHECK(value("MapListSize") == 70); drag(0.7f, 3); CHECK(value("MapListSize") == 140); drag(1.4f, 1); CHECK(std::fabs(value("MapListSize") - 100) <= 1); (void)was;
            { FILE* f = fopen(ini.c_str(), "rb"); std::string t = slurp(ini); fclose(f); size_t p = t.find("MapListSize="); t.replace(p, t.find_first_of("\r\n", p) - p, "MapListSize=900"); f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); mapFrames(60); mouse = title(left, top); mapFrames(400); mouseDown = true; CHECK(!pans()); mapFrames(60); mouseDown = false; mapFrames(400); } }      // nonsense in the file: 100
          mouse = title(left, top); mapFrames(60); mouseDown = true; mapFrames(60); mouse = {2559, 1439}; mapFrames(60); mouseDown = false; mapFrames(60); ticks(900); CHECK(value("MapListX") == 100 && value("MapListY") == 100);                       // not off the screen
          mouse = {0, 0}; wipe(); { FILE* f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); } CHECK(value("MapListX") == -1);
          puts("  a route with one place, and the end clicked away on the map"); { ticks(2500); CHECK(listText.find("\"mode\":0,\"s\":\"\"") != listText.npos);
            auto listIs = [&](std::vector<const Junction*> v) { ticks(600); std::string w = "\"s\":\""; char t[60]; for (size_t i = 0; i < v.size(); i++) { if (i + 1 < v.size()) snprintf(t, 60, "%.0f,%.0f,%d;", v[i]->x, v[i]->y, int(i) + 1); else snprintf(t, 60, "%.0f,%.0f\"", v[i]->x, v[i]->y); w += t; } const bool ok = listText.find("\"mode\":1") != listText.npos && listText.find(w) != listText.npos; if (!ok) printf("    list %s, wanted %s\n", listText.c_str(), w.c_str()); CHECK(ok); };
            auto endAt = [&](const Junction& j) { return wpOn && std::hypot(wp[0] - j.x, wp[1] - j.y) < 1; };
            auto oneX = [&](int n) { mouse = {LONG((40 + kListWidth - 18) * k), LONG(1440 - (40 + listHeight(n)) * k + (kListHead + kListRow * (n - 0.5f)) * k)}; mapFrames(400); CHECK(pans()); mouseDown = true; CHECK(!pans()); mapFrames(60); mouseDown = false; mapFrames(500); mouse = {0, 0}; };      // the X of the last row of n
            memcpy(me, &J[s], 12); ticks(600); shiftDown = false; Sleep(400); press(A.x, A.y); listIs({&A}); CHECK(!stopIcons()); shiftDown = true; mapFrames(60); oneX(1); CHECK(!wpOn && !stopIcons()); ticks(2500); CHECK(listText.find("\"mode\":0,\"s\":\"\"") != listText.npos);      // its X deletes the route
            press(A.x, A.y); press(B.x, B.y); press(C.x, C.y); press(gx, gy); run(s, g); listIs({&A, &B, &C, &J[g]});
            clickEnd(); CHECK(endAt(C) && stopIcons() == 2 && !stopNear(C.x, C.y)); { const Out q = run(s, id[N - 2][2]); CHECK(q.found && order(q, A.x, A.y, B.x, B.y)); } listIs({&A, &B, &C}); ticks(2500); CHECK(endAt(C) && stopIcons() == 2);
            mapFrames(60); oneX(3); CHECK(endAt(B) && stopIcons() == 1); listIs({&A, &B}); mapFrames(60); oneX(2); CHECK(endAt(A) && !stopIcons()); listIs({&A}); press(B.x, B.y); CHECK(endAt(B) && stopIcons() == 1); listIs({&A, &B});      // from the list, and on again from what is left
            clickEnd(); CHECK(endAt(A) && !stopIcons()); listIs({&A}); clickEnd(); CHECK(!wpOn); ticks(2500); CHECK(!wpOn && listText.find("\"mode\":0,\"s\":\"\"") != listText.npos);
            puts("  the button that clears the route"); { auto button = [&](float x, int n) { mouse = {LONG((40 + x) * k), LONG((1440 - (40 + kListTabs + 15) * k))}; (void)n; mapFrames(400); CHECK(pans()); mouseDown = true; CHECK(!pans()); mapFrames(60); mouseDown = false; mapFrames(500); mouse = {0, 0}; };
              press(A.x, A.y); press(B.x, B.y); press(gx, gy); listIs({&A, &B, &J[g]}); mapFrames(60); button(270, 3); CHECK(endAt(J[g]) && stopIcons() == 2); mapFrames(4200); button(270, 3); CHECK(endAt(J[g]) && stopIcons() == 2);      // one click only asks, and forgets that
              button(60, 3); CHECK(wpOn && stopIcons() == 2); button(270, 3); CHECK(!wpOn && !stopIcons()); dropped = placed = 0; ticks(3000); CHECK(!wpOn && !dropped && !placed && listText.find("\"mode\":0,\"s\":\"\"") != listText.npos);      // the other half is still the shortest order
              press(A.x, A.y); listIs({&A}); mapFrames(60); button(60, 1); CHECK(!wpOn); ticks(2500); press(B.x, B.y); listIs({&B}); CHECK(!stopIcons()); wipe(); ticks(2500); }      // one place: at once, the button is as wide as the window
            const uint32_t P = poi(9, A.x, A.y); uint8_t* p = icons + 9 * 0x150; press(0, 0, P); press(gx, gy); CHECK(wpNow != p && ringed(p) && !stopIcons()); clickEnd(); mapFrames(400); CHECK(wpNow == p && wpOn && ringed(p) && iconBy(P)); listText.clear(); ticks(2500); listIs({&A}); clickEnd(); mapFrames(400); CHECK(!wpOn && !ringed(p) && iconBy(P)); offIcon();      // the stop is on an icon of the game's own
            press(A.x, A.y); press(gx, gy); flag = 1; clickEnd(); CHECK(!wpOn && !stopIcons()); flag = 0; ticks(2500); }      // in a mission nothing is put back
          } else if (argv[3][7] == 'd') {
          puts("  the end lies on the road between two stops"); shiftDown = true;
          auto between = [&](int r, int c) { uint32_t b = 0; float d = 1e9f, x = (J[id[r][c]].x + J[id[r][c + 1]].x) / 2, y = (J[id[r][c]].y + J[id[r][c + 1]].y) / 2; for (uint32_t m : mids) { float e = std::hypot(J[m].x - x, J[m].y - y); if (e < d) d = e, b = m; } return b; };
          const uint32_t e1 = between(4, 4); const Junction &P = J[between(4, 2)], &Q = J[between(4, 6)], &M = J[e1]; auto to = [&](float x, float y) { me[0] = x; me[1] = y; ticks(600); };
          wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(P.x, P.y); press(Q.x, Q.y); press(M.x, M.y); CHECK(stopIcons() == 2); Out o = run(s, e1); ticks(600);
          { size_t p = 0, q = 0, m = 0; int seen = 0; for (size_t i = 0; i < o.path.size(); i++) { const Junction& j = J[o.path[i]]; if (std::hypot(j.x - P.x, j.y - P.y) < 5 && !p) p = i; if (std::hypot(j.x - Q.x, j.y - Q.y) < 5) q = i; if (o.path[i] == e1) { seen++; if (!m) m = i; } } printf("    first stop at %zu, end at %zu, second stop at %zu, %d times at the end, %zu points\n", p, m, q, seen, o.path.size()); CHECK(o.found && p && p < m && m < q && seen == 2 && o.path.back() == e1); }
          to(P.x, P.y); ticks(1500); CHECK(stopIcons() == 1); run(between(4, 2), e1); ticks(1500); run(between(4, 2), e1); ticks(600); placed = 0; const float ex = M.x, ey = M.y;
          to(M.x - 150, M.y); to(M.x - 10, M.y); wpOn = false; ticks(3000); CHECK(!wpOn && !placed && stopIcons() == 1);             // the game takes the waypoint away as we pass
          to(M.x + 90, M.y); ticks(1500); CHECK(wpOn && placed >= 1 && std::hypot(wp[0] - ex, wp[1] - ey) < 1 && stopIcons() == 1); run(between(4, 5), e1); ticks(1500);
          to(Q.x, Q.y); ticks(2000); CHECK(!stopIcons() && wpOn && std::hypot(wp[0] - ex, wp[1] - ey) < 1); wipe();
          puts("  you are on the road too: stop, end, you, stop"); { const uint32_t me5 = between(4, 5); const Junction& S5 = J[me5]; wpOn = false; ticks(2500); to(S5.x, S5.y); press(P.x, P.y); press(Q.x, Q.y); press(M.x, M.y); CHECK(stopIcons() == 2); o = run(me5, e1); float l = 0; int here = 0; std::string way;
            for (size_t i = 0; i < o.path.size(); i++) { if (i) l += std::hypot(J[o.path[i]].x - J[o.path[i - 1]].x, J[o.path[i]].y - J[o.path[i - 1]].y); here += o.path[i] == id[4][5]; way += " " + std::to_string(int(J[o.path[i]].x)); }
            const float best = (S5.x - P.x) + (Q.x - P.x) + (Q.x - M.x); printf("    %.0f m, shortest possible %.0f m, %d times past the junction between:%s\n", l, best, here, way.c_str()); CHECK(o.found && l < best + 5 && here == 3); wipe(); ticks(600); }
          puts("  a middle stop removed, then another one added: the pins keep the colours of the list"); { wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(A.x, A.y); press(B.x, B.y); press(C.x, C.y); press(D.x, D.y); press(M.x, M.y); mapFrames(400); CHECK(stopIcons() == 4 && colourAt(stopNear(D.x, D.y)) == 0xFFC864FF);
            press(0, 0, stopNear(B.x, B.y)); mapFrames(400); CHECK(stopIcons() == 3 && colourAt(stopNear(A.x, A.y)) == 0xFF2ED2FF && colourAt(stopNear(C.x, C.y)) == 0xFF1A82FF && colourAt(stopNear(D.x, D.y)) == 0xFF3C3CF0);
            press(J[g].x, J[g].y); mapFrames(400); CHECK(stopIcons() == 4 && colourAt(stopNear(D.x, D.y)) == 0xFF3C3CF0 && colourAt(stopNear(M.x, M.y)) == 0xFFC864FF); wipe(); ticks(600); CHECK(!stopIcons()); }
          const float gx = J[g].x, gy = J[g].y;
          puts("  a stop in a park, on small roads the game's routes never come out of"); { mouse = {0, 0}; const uint32_t from = id[6][N - 1], out = id[9][N - 1], p1 = add(J[from].x + 150, J[from].y), p2 = add(J[out].x + 150, J[out].y); J[p1].flagsC = J[p2].flagsC = 0x1000;
            for (auto r : {std::pair<uint32_t, uint32_t>{from, p1}, {p1, p2}, {p2, out}}) { road(r.first, r.second); J.back().flagsC = 0x1000; } publish(); const uint32_t pm = mids[mids.size() - 2]; const float X = J[pm].x, Y = J[pm].y; shiftDown = true; ticks(600);
            wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(X, Y); press(B.x, B.y); press(gx, gy); CHECK(stopIcons() == 2); o = run(s, g); CHECK(o.found && o.path.back() == g && order(o, X, Y, B.x, B.y)); ticks(600);
            to(X, Y); ticks(1500); CHECK(stopIcons() == 1); 
            // From inside the park. With the rule the game itself finds nothing, and then there is nothing for the mod to change; without it the next stop counts.
            o = run(p1, g); CHECK(!o.found); smallRoads = true; o = run(p1, g); smallRoads = false; CHECK(o.found && passes(o, B.x, B.y)); wipe(); ticks(2500); CHECK(!stopIcons());      // from inside the park to the next stop
            wpOn = false; memcpy(wp, &J[g], 12); memcpy(me, &J[s], 12); wpOn = true; ticks(600); }
          puts("  a stop in a park, the next one outside it, the end in the park again"); { mouse = {0, 0}; const uint32_t from = id[2][N - 1], out = id[5][N - 1], p1 = add(J[from].x + 150, J[from].y), p2 = add(J[out].x + 150, J[out].y); J[p1].flagsC = J[p2].flagsC = 0x1000;
            for (auto r : {std::pair<uint32_t, uint32_t>{from, p1}, {p1, p2}, {p2, out}}) { road(r.first, r.second); J.back().flagsC = 0x1000; } publish(); const uint32_t pm = mids[mids.size() - 2]; const float X = J[p1].x, Y = J[p1].y + 25; shiftDown = true; ticks(600);
            wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(X, Y); press(B.x, B.y); press(J[pm].x, J[pm].y); CHECK(stopIcons() == 2); o = run(s, pm); CHECK(o.found && o.path.back() == pm && order(o, X, Y, B.x, B.y)); ticks(600); wipe(); ticks(2500); CHECK(!stopIcons());
            wpOn = false; memcpy(wp, &J[g], 12); memcpy(me, &J[s], 12); wpOn = true; ticks(600); }
          puts("  a stop on a bend, far from the straight line the map has for it"); { mouse = {0, 0}; const uint32_t from = id[6][N - 1], out = id[11][N - 1]; const float x0 = std::fmax(J[from].x, J[out].x), y0 = J[from].y, y1 = J[out].y;
            const uint32_t e1 = add(x0 + 100, y0), e2 = add(x0 + 100, y1); road(from, e1); road1(e1, e2); { const uint16_t l = uint16_t((y1 - y0) * 1.6f); L[e1].back().length = L[e2].back().length = l; } road(e2, out);
            const float X = x0 + 100 + (y1 - y0) * 0.55f, Y = (y0 + y1) / 2; const uint32_t near1 = add(X + 60, Y - 80), near2 = add(X + 60, Y + 80); road(from, near1); road(near1, near2); road(near2, out);      // another road, nearer to the stop than the straight line
            bends.push_back({e1, e2, {{x0 + 100 + (X - x0 - 100) * 0.7f, y0 + 40}, {X, Y - 60}, {X, Y}, {X, Y + 60}, {x0 + 100 + (X - x0 - 100) * 0.7f, y1 - 40}}});
            for (bool on : {true, false}) { bendsLoaded = on; publish(); shiftDown = true; ticks(600); wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(X, Y); press(gx, gy); CHECK(stopIcons() == 1); o = run(s, g); CHECK(o.found && o.path.back() == g);
              size_t a = 0, b = 0, c = 0; for (size_t i = 0; i < o.path.size(); i++) { if (o.path[i] == e1 || o.path[i] == e2) a++; if (o.path[i] >= J.size()) b++; if (o.path[i] == near1 || o.path[i] == near2) c++; }
              CHECK(a && !c && (!on || b)); wipe(); ticks(2500); CHECK(!stopIcons()); }
            bends.clear(); bendsLoaded = true; publish(); wpOn = false; memcpy(wp, &J[g], 12); memcpy(me, &J[s], 12); wpOn = true; ticks(600); }
          } else if (argv[3][7] == 'g' || argv[3][7] == 'h' || argv[3][7] == 'w' || argv[3][7] == 'x' || argv[3][7] == 'y' || (argv[3][7] >= 'A' && argv[3][7] <= 'C') || argv[3][7] == 'z') {
          puts("  saved routes"); shiftDown = true; { uint8_t* pan = G + 0x22DAAC5; DWORD old; VirtualProtect(pan, 8, PAGE_EXECUTE_READWRITE, &old); const uint8_t yes[] = {0x48, 0x83, 0xC4, 0x60, 0x5E, 0xB0, 1, 0xC3}; memcpy(pan, yes, 8); }
          auto pans = [&] { float by[4] = {1, 1}; return reinterpret_cast<bool (*)(void*, const void*)>(G + 0x22DAAC0)(wp, by); }; const float k = 1440 / 1080.f; const std::string file = ini.substr(0, ini.size() - 4) + "-routes.txt"; remove(file.c_str());
          bool other_ = false;      // the tab with the saved routes is open
          auto high = [&](int n) { return listHeight(n, other_ ? wpOn && !flag : n > 0, other_ ? kViewSaved : kViewRoute); }; auto spot = [&](float x, float y, int n) { mouse = {LONG((40 + x) * k), LONG(1440 - (40 + high(n)) * k + y * k)}; }; auto row = [&](int i, int n) { spot(100, kListHead + kListRow * (i + 0.5f), n); }; auto cross = [&](int i, int n) { spot(kListWidth - 18, kListHead + kListRow * (i + 0.5f), n); };
          auto left = [&](int n) { spot(60, high(n) - kListTabs - 15, n); }; auto right = [&](int n) { other_ = !other_; spot(tabMiddle(other_ ? kViewSaved : kViewRoute), high(n) - 24, n); };      // the button; the other tab
          auto click = [&](bool ours = true) { mapFrames(400); CHECK(pans()); mapSets = 0; mouseDown = true; CHECK(pans() == !ours); mapFrames(60); mouseDown = false; mapFrames(60); mapFrames(400); CHECK(pans()); };
          auto load = [&](int i, int n) { row(i, n); click(); other_ = false; }; auto text = [&] { return slurp(file); }; auto count = [&] { const std::string t = text(); int n = 0; for (size_t i = 0; (i = t.find("\nroute: ", i)) != t.npos; i++) n++; return n; };
          auto away = [&] { mouse = {0, 0}; wpOn = false; offIcon(); wpShow(); ticks(3000); CHECK(!stopIcons()); other_ = false; };
          if (argv[3][7] == 'g') { mapFrames(60); right(0); click(); row(0, 1); click(); CHECK(text().empty()); right(1); click(); mapFrames(1200);                   // no route and nothing saved: only the tabs
          start(); press(B.x, B.y); press(gx, gy); o = run(s, g); const std::vector<uint32_t> first = o.path; CHECK(order(o, A.x, A.y, B.x, B.y));
          right(3); click(); CHECK(!mapSets && text().empty()); row(0, 1); click(); cross(0, 1); click(); CHECK(!mapSets && stopIcons() == 2 && text().empty());      // the other view, with only a line that says so
          left(1); click(); CHECK(count() == 1 && !mapSets && stopIcons() == 2); printf("%s", text().c_str()); left(1); click(); CHECK(count() == 1);      // saved, and not twice
          right(1); click(); mouse = {0, 0}; mapFrames(400); press(C.x, C.y); CHECK(stopIcons() == 3);
          away(); mapFrames(1200); right(0); click(); CHECK(!wpOn); right(0); click(); right(0); click(); CHECK(!wpOn && count() == 1);      // without a route: a window with only the button, nothing to save
          load(0, 1); CHECK(wpOn && mapSets == 1 && wp[0] == gx && stopIcons() == 2 && stopNear(A.x, A.y) && stopNear(B.x, B.y) && colourAt(stopNear(A.x, A.y)) == 0xFF2ED2FF); o = run(s, g); CHECK(o.path == first); ticks(3000); CHECK(stopIcons() == 2 && wpOn);
          mapFrames(300); right(3); click(); cross(0, 1); click(); CHECK(count() == 1); right(1); click(); right(3); click(); cross(0, 1); click(); CHECK(count() == 1 && stopIcons() == 2);      // one click on the X only asks, and Back forgets that
          mapFrames(4200); cross(0, 1); click(); CHECK(count() == 1); cross(0, 1); click(); CHECK(!count() && stopIcons() == 2 && wpOn); right(1); click(); 
          puts("    a waypoint alone"); { away(); remove(file.c_str()); mapFrames(1200); start(); FILE* f = fopen(file.c_str(), "wb"); fputs("route: x\n5, 5, 0\n", f); fclose(f); mapFrames(1300); right(0); click(); left(1); click(); CHECK(count() == 2); away(); mapFrames(1200); right(0); click(); load(1, 2); CHECK(wpOn && !stopIcons() && std::hypot(wp[0] - A.x, wp[1] - A.y) < 1); }
          } else if (argv[3][7] == 'w' || argv[3][7] == 'x') {
          auto undo = [&](int n) { spot((kUndoLeft + kUndoRight) / 2.f, 20, n); click(); }; auto pen = [&](int i, int n) { spot(kListWidth - kListCross - kListPen / 2.f, kListHead + kListRow * (i + 0.5f), n); click(); };
          auto typed = [&](const char* t) { Str n{"gps_tools:named", 15}, j{t, strlen(t)}; CHECK(hearsName != nullptr); if (hearsName) hearsName(nullptr, &n, &j); }; auto idle = [&] { mouse = {0, 0}; };
          if (argv[3][7] == 'w') { puts("    undo"); start(); press(B.x, B.y); press(gx, gy); mapFrames(400); o = run(s, g); const std::vector<uint32_t> first = o.path; CHECK(order(o, A.x, A.y, B.x, B.y) && stopIcons() == 2);
          cross(0, 3); click(); CHECK(stopIcons() == 1 && !stopNear(A.x, A.y)); undo(2); CHECK(stopIcons() == 2 && stopNear(A.x, A.y) && stopNear(B.x, B.y) && wpOn && wp[0] == gx); o = run(s, g); CHECK(o.path == first);      // a stop removed
          cross(2, 3); click(); CHECK(stopIcons() == 1 && std::hypot(wp[0] - B.x, wp[1] - B.y) < 1); undo(2); CHECK(stopIcons() == 2 && wp[0] == gx); o = run(s, g); CHECK(o.path == first);      // the end removed
          { row(0, 3); mapFrames(60); mouseDown = true; mapFrames(60); row(1, 3); mapFrames(60); mouseDown = false; mapFrames(1000); o = run(s, g); CHECK(order(o, B.x, B.y, A.x, A.y)); undo(3); o = run(s, g); CHECK(o.path == first); }      // dragged
          auto clear = [&](int n) { for (int i = 0; i < 2; i++) { spot(270, high(n) - kListTabs - 15, n); click(); } }; clear(3); CHECK(!wpOn && !stopIcons()); undo(0); CHECK(wpOn && wp[0] == gx && stopIcons() == 2); o = run(s, g); CHECK(o.path == first);      // all of it
          clear(3); CHECK(!wpOn); idle(); ticks(2500); mapFrames(400); undo(0); CHECK(wpOn && stopIcons() == 2); o = run(s, g); CHECK(o.path == first); mapFrames(400);      // also when the map was closed in between
          { int n = 3, k = 0; while (wpOn && k < 6) { undo(n); k++; n = wpOn ? int(stopIcons()) + 1 : 0; } printf("    %d times back: %s\n", k, wpOn ? "a route is left" : "nothing left"); const bool was = wpOn; mapSets = 0; undo(n); CHECK(k <= 6 && (was || !wpOn)); }      // the first steps too, and no further than there is
          puts("    the stops passed since do not come back"); away(); mapFrames(1200); start(); press(B.x, B.y); press(gx, gy); mapFrames(400); idle(); run(s, g); ticks(600); memcpy(me, &A, 8); ticks(2500); const int left_ = stopIcons(); CHECK(left_ == 1); mapFrames(1300); undo(left_ + 1); CHECK(stopIcons() == left_ && wpOn); memcpy(me, &J[s], 12);
          } else { puts("    what is left of the trip"); start(); press(B.x, B.y); press(gx, gy); mapFrames(400); idle(); o = run(s, g); tripSaid.clear(); ticks(2500); printf("    %s for %.0f m\n", tripSaid.c_str(), o.length); { float km = 0; int min = 0; const int got = sscanf(tripSaid.c_str(), "\"%f km, about %d min\"", &km, &min); CHECK(got == 2 && std::fabs(km * 1000 - o.length) < 120 + o.length * 0.05f && min > 0 && min < o.length / 100); }
          flag = 1; tripSaid.clear(); ticks(2500); CHECK(tripSaid.empty()); flag = 0;
          puts("    a name of your own, after closing the map"); noHook = true; mapFrames(1300); right(3); click(); left(0); click(); CHECK(count() == 1); const std::string auto_ = text(); nameAsked.clear();
          pen(0, 1); CHECK(!mapSets && stopIcons() == 2 && nameAsked.empty()); idle(); ticks(2500); printf("    asked: %s\n", nameAsked.c_str()); CHECK(!nameAsked.empty() && text() == auto_); typed("\" My \\\"round\\\", 2 \""); CHECK(count() == 1 && text().find("route: My round, 2\r\n") != std::string::npos);
          typed("\"Again\""); CHECK(text().find("Again") == std::string::npos);      // nobody asked for that one
          other_ = false; mapFrames(1300); right(3); click(); nameAsked.clear(); pen(0, 1); idle(); ticks(2500); CHECK(!nameAsked.empty()); typed("\"\""); CHECK(text().find("route: My round, 2\r\n") != std::string::npos);      // cancelled
          other_ = false; mapFrames(1300); right(3); click(); nameAsked.clear(); pen(0, 1); pen(0, 1); idle(); ticks(2500); CHECK(nameAsked.empty());      // a second click takes it back
          other_ = false; mapFrames(1300); right(3); click(); load(0, 1); CHECK(wpOn && stopIcons() == 2 && wp[0] == gx); }
          } else if (argv[3][7] == 'z') {
          puts("    a name typed on the open map"); auto pen = [&](int i, int n) { spot(kListWidth - kListCross - kListPen / 2.f, kListHead + kListRow * (i + 0.5f), n); click(); }; auto name = [&](const char* t) { return text().find(std::string("route: ") + t + "\r\n") != std::string::npos; };
          auto type = [&](const char* t) { bool all = true; for (; *t; t++) { const bool up = isupper(*t); const int v = VkKeyScanA(*t) & 0xFF; if (up) all &= keyTo(VK_LSHIFT, true); all &= keyTo(v, true); all &= keyTo(v, false); if (up) all &= keyTo(VK_LSHIFT, false); } return all; }; auto tap = [&](int v) { const bool a = keyTo(v, true), b2 = keyTo(v, false); mapFrames(400); return a && b2; };
          start(); press(B.x, B.y); press(gx, gy); mapFrames(400); run(s, g); right(3); click(); left(0); click(); CHECK(count() == 1); const std::string first = text(); CHECK(!hookProc);
          pen(0, 1); Sleep(60); CHECK(hookProc && !mapSets && text() == first); CHECK(type("Rob 2") && text() == first); CHECK(!keyTo(VK_LMENU, true) && !keyTo(VK_TAB, true) == false); keyTo(VK_TAB, false); keyTo(VK_LMENU, false); CHECK(!keyTo(VK_F11, true) && !keyTo(VK_LWIN, true)); CHECK(tap(VK_BACK) && tap(VK_RETURN)); mapFrames(400); CHECK(name("Rob") && count() == 1); Sleep(100); CHECK(!hookProc);      // the old name went with the first letter, no key reached the game, and the keyboard is free again
          pen(0, 1); Sleep(60); CHECK(type("xyz") && tap(VK_ESCAPE)); CHECK(name("Rob")); Sleep(100); CHECK(!hookProc);      // cancelled
          pen(0, 1); Sleep(60); CHECK(type("Shops")); row(0, 1); click(); CHECK(name("Shops") && !mapSets); Sleep(100); CHECK(!hookProc);      // a click keeps it, and does nothing else
          pen(0, 1); Sleep(60); CHECK(type("abcdefghijklmnopqrstuvwxyzabcdefghijklmnop") && tap(VK_RETURN)); CHECK(name("abcdefghijklmnopqrstuvwxyzabcdef"));      // no longer than fits
          pen(0, 1); Sleep(60); CHECK(tap(VK_BACK) && tap(VK_RETURN)); CHECK(name("abcdefghijklmnopqrstuvwxyzabcdef"));      // empty: the old one stays
          pen(0, 1); Sleep(60); CHECK(keyTo('R', true)); CHECK(keyTo(VK_RETURN, true)); mapFrames(200); CHECK(hookProc && keyTo('R', false) && keyTo(VK_RETURN, false)); mapFrames(100); Sleep(100); CHECK(!hookProc && (name("r") || name("R")));      // still held after Enter: the game does not get the end of it either
          nameAsked.clear(); pen(0, 1); Sleep(60); mouse = {0, 0}; ticks(3500); CHECK(!hookProc && !nameAsked.empty());      // the map closed all the same: the other way
          printf("    let go of the keyboard %d times\n", unhooked); CHECK(unhooked == 7);
          } else if (argv[3][7] == 'y' || (argv[3][7] >= 'A' && argv[3][7] <= 'C')) {
          puts("    the finder"); int rows_ = 1; auto fspot = [&](float x, float y) { mouse = {LONG((40 + x) * k), LONG(1440 - (40 + listHeight(rows_, true, kViewFind)) * k + y * k)}; }; auto kind = [&](int i, bool plus = false) { fspot(plus ? kListWidth - 18 : 100, kListHead + kSettingRow * (i + 0.5f)); click(); run(s, g); mapFrames(300); };
          auto finder = [&](int n) { spot(tabMiddle(kViewFind), high(n) - 24, n); click(); }; auto shop = [&](int i, float x, float y, uint32_t picture) { const uint32_t h = poi(i, x, y); at<uint32_t>(icons + i * 0x150, 0x100) = picture; return h; };
          struct Plain : World { bool passable(const Junction&, const Edge& e) override { return e.lanesB != 0; } bool allowed(const Junction&, const Junction&, const Edge&, bool) override { return true; } uint32_t cost(const Junction&, const Edge&) override { return 0; } Dir direction(uint32_t, uint32_t) override { return {}; } } w; w.junctions = J.data(); w.junctionCount = J.size(); w.edges = E.data(); w.edgeCount = E.size(); std::vector<Dir> at_{{J[s].x, J[s].y}}; std::vector<uint32_t> which{s}; for (uint32_t j = 0; j < J.size() && at_.size() < 200; j += 3) if (std::hypot(J[j].x - J[s].x, J[j].y - J[s].y) > 150) { at_.push_back({J[j].x, J[j].y}); which.push_back(j); }
          const auto d = Router::roadLengths(w, at_, 1); uint32_t U = 0, W = 0; auto crow = [&](uint32_t j) { return std::hypot(J[j].x - J[s].x, J[j].y - J[s].y); }; float most = 0; for (size_t a = 1; a < at_.size(); a++) for (size_t c = 1; c < at_.size(); c++) if (crow(which[a]) + 30 < crow(which[c]) && d[0][a] - d[0][c] > most && d[0][a] < 1e5f) { most = d[0][a] - d[0][c]; U = which[a]; W = which[c]; }
          printf("    a shop %.0f m away that is %.0f m further by road than one %.0f m away\n", crow(U), most, crow(W)); CHECK(most > 60);
          start(); wpOn = false; wpShow(); ticks(2500); mapFrames(1300); const uint32_t gun = 0x66DB6F9D, gas = 0x6A226E4E;
          shop(8, J[U].x, J[U].y, gun); shop(9, J[W].x, J[W].y, gun); shop(7, gx, gy, gas); const uint32_t hid = shop(6, J[s].x + 90, J[s].y, gas); static uint32_t hidden[2] = {0xFF09764C, 0xB946AEF0}; at<uint32_t>(icons + 6 * 0x150, 0x44) = 2; at<uint32_t*>(icons + 6 * 0x150, 0x48) = hidden; shop(5, J[s].x + 60, J[s].y, 0x12345678); (void)hid;      // one the game hides, and one of no kind
          uint8_t *near_ = icons + 8 * 0x150, *road_ = icons + 9 * 0x150, *fuel = icons + 7 * 0x150;
          if (argv[3][7] == 'y') { finder(0); rows_ = 2; mapFrames(700); kind(0); CHECK(wpOn && wpNow == road_ && !stopIcons());      // guns: the nearest by road
          kind(0); CHECK(wpOn && wpNow == near_); kind(0); CHECK(wpOn && wpNow == road_);                      // again: the next one, and round
          kind(1); CHECK(wpOn && wpNow == fuel && !stopIcons());                                                 // not the hidden one
          kind(0, true); CHECK(wpOn && wpNow == fuel && ringed(road_)); o = run(s, g); CHECK(order(o, J[W].x, J[W].y, gx, gy));      // the plus: first there, then on
          kind(1); CHECK(wpNow == fuel && ringed(road_));                                                        // all there are, are in the route: nothing changes
          { uint8_t* far_ = near_; kind(0, true); kind(0, true); kind(0); CHECK(wpNow == fuel && ringed(road_) && !ringed(far_) && stopIcons() == 0); }      // nor does the next gun store come before the one that is in it
          { spot(tabMiddle(kViewRoute), 0, 0); mouse.y = LONG(1440 - (40 + 24) * k); click(); mouse = {LONG((40 + (kUndoLeft + kUndoRight) / 2.f) * k), LONG(1440 - (40 + listHeight(2)) * k + 20 * k)}; click(); CHECK(wpNow == fuel && !ringed(road_)); }      // undo takes the added one away again, in one step
          } else if (argv[3][7] == 'A' || argv[3][7] == 'C') { finder(0); mapFrames(700); rows_ = 2; kind(1); ticks(1300);
          if (argv[3][7] == 'A') { puts("    the buttons of the route, in the finder"); { finder(1); mapFrames(700); rows_ = 2; auto low = [&](float x) { fspot(x, listHeight(2, true, kViewFind) - kListTabs - 15); click(); mapFrames(300); };
            low(100); CHECK(!wpOn); low(300); CHECK(!wpOn);      // one place: the whole row is Clear route, at the first click
            low(100); low(300); CHECK(!wpOn && !stopIcons()); kind(1); CHECK(wpOn && wpNow == fuel); kind(0, true); CHECK(ringed(road_)); low(300); CHECK(wpOn && ringed(road_)); low(300); CHECK(!wpOn && !ringed(road_));      // with a stop: at the second click
            kind(0); CHECK(wpOn && wpNow == road_); kind(1, true); CHECK(ringed(fuel)); g_shortFind = logged; low(100); run(s, g); mapFrames(700); CHECK(wpOn && logged > g_shortFind); }
          } else { puts("    auto drive"); { ticks(1300); mapFrames(100); if (!wpOn) { finder(0); mapFrames(700); rows_ = 2; kind(1); } CHECK(wpOn && !stopIcons()); const int n = 1; auto auto_ = [&](bool f) { ticks(1300); mapFrames(100); if (f) { finder(n); mapFrames(700); rows_ = 2; fspot((kDriveLeft + kDriveRight) / 2.f, 20); } else spot((kDriveLeft + kDriveRight) / 2.f, 20, n); click(); mouse = {0, 0}; };
            driveSends = 0; driveSaid.clear(); auto_(false); CHECK(!driveSends); ticks(1500); CHECK(driveSaid == "\"1\"" && driveSends >= 2 && driveSends <= 4);      // only once the map is closed
            auto_(true); ticks(600); CHECK(driveSaid == "\"0\""); driveSends = 0; ticks(1500); CHECK(!driveSends);      // taken back, in the finder: said once
            auto on = [&] { auto_(false); ticks(700); CHECK(driveSaid == "\"1\""); };
            on(); CHECK(hearsDriven != nullptr); if (hearsDriven) { Str e{"gps_tools:driven", 16}, j{"\"0\"", 3}; hearsDriven(nullptr, &e, &j); } ticks(600); CHECK(driveSaid == "\"0\"");      // the player took over
            on(); flag = 1; ticks(600); CHECK(driveSaid == "\"0\""); flag = 0; driveSends = 0; ticks(1500); CHECK(!driveSends);      // a mission ends it, and it does not come back by itself
            on(); wpOn = false; wpShow(); ticks(500); CHECK(driveSaid == "\"1\""); ticks(2500); CHECK(driveSaid == "\"0\""); wpOn = true; wpShow(); ticks(600); puts("    auto drive done"); } }
          if (argv[3][7] == 'A') { puts("    a new one appears once the game has its icon"); ticks(1300); mapFrames(100); finder(wpOn ? 1 + int(ringed(road_) || ringed(near_) || ringed(fuel)) : 0); mapFrames(700); shop(4, A.x, A.y, 0x48B01986); mapFrames(1200); ticks(1300); mapFrames(100); finder(1); mapFrames(700); rows_ = 3; kind(2); CHECK(wpOn && wpNow == icons + 4 * 0x150);
          at<uint32_t>(icons + 4 * 0x150, 0x110) = 0; mapFrames(1200); ticks(1300); mapFrames(100); finder(1); mapFrames(700); rows_ = 2; kind(0); CHECK(wpOn && (wpNow == road_ || wpNow == near_)); }      // and goes with it
          } else {
          puts("    places of other mods"); { static uint8_t table[2][0x20]; static const void* tables[2] = {table[0], table[1]}; static const uint64_t which[2] = {uint64_t(1) << 32 | 7, 3}; for (auto& t : table) { at<uint32_t>(t, 4) = 2; at<void*>(t, 8) = &ownText; } ownText = 0x9999; jumpTo(0x3758400, (void*)inTable);
            uint8_t *mod = icons + 4 * 0x150, *own = icons + 3 * 0x150, *mission = icons + 2 * 0x150; shop(4, B.x, B.y, 0x12340001); at<uint32_t>(mod, 0xC8) = 0xDB91E746; shop(3, B.x + 20, B.y, 0x12340001); at<uint32_t>(own, 0xC8) = 0x9999; shop(2, B.x + 40, B.y, 0x4444); at<uint32_t>(mission, 0xC8) = 0xDB91E746;
            finder(0); mapFrames(1200); rows_ = 2; kind(0); CHECK(wpOn && (wpNow == road_ || wpNow == near_));      // the texts of the game are not known: nothing is taken for a mod's
            at<uint32_t>(G, 0xAB4449C) = 2; at<const void*>(G, 0xAB444A0) = which; at<const void*>(G, 0xAB44480) = tables; ticks(1300); mapFrames(100); finder(wpOn ? 1 + int(ringed(road_) || ringed(near_) || ringed(fuel)) : 0); mapFrames(700); rows_ = 3; kind(2); CHECK(wpOn && wpNow == mod); kind(2); CHECK(wpOn && wpNow == mod);      // only that one, not the game's own and not the mission
            at<uint32_t>(mod, 0x100) = gas; ticks(1300); mapFrames(100); finder(wpOn ? 1 + int(ringed(road_) || ringed(near_) || ringed(fuel)) : 0); mapFrames(700); rows_ = 2; kind(1); kind(1); CHECK(wpOn && (wpNow == mod || wpNow == fuel)); }      // with a picture the finder knows it is one of that kind
          } } else {
          puts("    on icons of the map, in place of another route"); { away(); const uint32_t P = poi(9, A.x, A.y), Q = poi(8, gx, gy); uint8_t *p = icons + 9 * 0x150, *q = icons + 8 * 0x150; memcpy(me, &J[s], 12); ticks(600); shiftDown = false; Sleep(400); press(0, 0, P); shiftDown = true; press(B.x, B.y); press(0, 0, Q); CHECK(wpNow == q && ringed(p) && stopIcons() == 1); run(s, g);
            right(3); click(); left(1); click(); CHECK(count() == 1 && text().find(", icon") != std::string::npos); right(1); click(); mouse = {0, 0}; shiftDown = false; Sleep(400); press(D.x, D.y); shiftDown = true; press(C.x, C.y); mapFrames(400); CHECK(stopIcons() == 1 && !ringed(p) && !ringed(q));
            right(2); click(); load(0, 1); CHECK(wpNow == q && wpOn && ringed(q) && ringed(p) && stopIcons() == 1 && stopNear(B.x, B.y) && !stopNear(D.x, D.y)); o = run(s, g); CHECK(order(o, A.x, A.y, B.x, B.y));
            right(3); click(); load(0, 1); CHECK(wpNow == q && ringed(q) && ringed(p) && stopIcons() == 1); run(s, g); ticks(3000); CHECK(wpOn && stopIcons() == 1 && ringed(p) && ringed(q));      // the same one again
            away(); taken[9] = 7; taken[8] = 7; mapFrames(1200); right(0); click(); load(0, 1); CHECK(wpOn && wpNow == wpIcon && wp[0] == gx && stopIcons() == 2 && stopNear(A.x, A.y)); o = run(s, g); CHECK(order(o, A.x, A.y, B.x, B.y)); }      // the icons are gone: pins
          puts("    a changed, a full and a broken file"); { away(); auto write = [&](const std::string& t) { FILE* f = fopen(file.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); mapFrames(1300); };
            char t[200]; snprintf(t, sizeof t, "route: Mine\n%.1f, %.1f, 0\n%.1f, %.1f, 0\n", A.x, A.y, gx, gy); std::string many; for (int i = 0; i < 14; i++) many += t; write(many); right(0); click(); load(11, 12); CHECK(wpOn && stopIcons() == 1 && wp[0] == gx); run(s, g); mouse = {0, 0}; press(C.x, C.y); CHECK(stopIcons() == 2);
            right(3); click(); left(12); click(); CHECK(slurp(file) == many); cross(0, 12); click(); cross(0, 12); click(); CHECK(count() == 13); right(12); click();      // more than fit: none are lost
            write("nothing in here"); right(3); click(); left(1); click(); CHECK(count() == 1 && stopIcons() == 2); right(1); click(); flag = 1; right(3); click(false); flag = 0; }      // not during missions
          } mouse = {0, 0}; remove(file.c_str()); away();
          } else if (argv[3][7] == 'i' || argv[3][7] == 'j') {
          puts("  the settings in the window on the map"); shiftDown = true; { uint8_t* pan = G + 0x22DAAC5; DWORD old; VirtualProtect(pan, 8, PAGE_EXECUTE_READWRITE, &old); const uint8_t yes[] = {0x48, 0x83, 0xC4, 0x60, 0x5E, 0xB0, 1, 0xC3}; memcpy(pan, yes, 8); }
          auto pans = [&] { float by[4] = {1, 1}; return reinterpret_cast<bool (*)(void*, const void*)>(G + 0x22DAAC0)(wp, by); }; const float k = 1440 / 1080.f; float low = 1440 - 40 * k, left = 40 * k; const std::vector<int> every = settingRows(~0u); const int high = listHeight(every.size(), true, kViewSettings); bool opened = false;      // every category open
          auto spot = [&](float x, float up) { mouse = {LONG(left + x * k), LONG(low - up * k)}; };      // from the bottom, where the tabs stay
          auto click = [&](int after = 60) { mapFrames(60); CHECK(pans()); mapSets = 0; mouseDown = true; CHECK(!pans()); mapFrames(40); mouseDown = false; mapFrames(40); mapFrames(320); CHECK(pans()); if (after > 60) mapFrames(after); };
          auto tab = [&](int i) { spot(tabMiddle(i), 24); click(); }; auto set = [&](int i, float x) { const int at_ = int(std::find(every.begin(), every.end(), i) - every.begin()); CHECK(at_ < int(every.size())); spot(x, high - kListHead - kSettingRow * (at_ + 0.5f)); click(); }; auto button = [&] { spot(180, kListTabs + 15); click(); };
          auto file = [&](const char* key) { std::string t = slurp(ini); size_t p = t.find(std::string("\n") + key + "="); return p == t.npos ? -9.f : float(atof(t.c_str() + p + strlen(key) + 2)); }; auto fold = [&](unsigned is, int g, int after = 60) { const std::vector<int> v = settingRows(is); const int at_ = int(std::find(v.begin(), v.end(), kGroupRow + g) - v.begin()); spot(100, listHeight(v.size(), true, kViewSettings) - kListHead - kSettingRow * (at_ + 0.5f)); click(after); };
          auto open = [&] { mapFrames(60); tab(2); if (opened) return; opened = true; for (int g = 0; g < int(kSettingGroups.size()); g++) { fold((1u << g) - 1, g); const float tallNow = listHeight(settingRows((2u << g) - 1).size(), true, kViewSettings) * k, was = low - int(listHeight(settingRows((1u << g) - 1).size(), true, kViewSettings) * k); mouse = {LONG(left + 66 * k), LONG(std::fmin(was + tallNow, 1440) - 24 * k)}; click(); tab(2); } };      // the other tab and back: hangs from its bottom again. They stay open while the game runs
          start(); press(B.x, B.y); press(gx, gy); run(s, g); if (argv[3][7] == 'i') {
          puts("    categories"); { std::vector<int> seen = every; std::sort(seen.begin(), seen.end()); for (int i = 0; i < kSettings; i++) CHECK(seen[i] == i); CHECK(seen.size() == size_t(kSettings) + kSettingGroups.size());      // every setting once
            // no window in here, so its edges are felt with the mouse: a press inside is not for the map. Let go outside, so nothing is clicked
            auto inside = [&](float y) { mouse = {LONG(left + 100 * k), LONG(y)}; mapFrames(40); mouseDown = true; const bool in = !pans(); mouse = {2500, 5}; mapFrames(30); mouseDown = false; mapFrames(360); return in; };
            auto tall = [&](unsigned is) { return int(listHeight(settingRows(is).size(), true, kViewSettings) * k); }; auto lies = [&](int top, unsigned is) { const int end = top + tall(is); const bool ok = !inside(top - 4) && inside(end - 5) && (end > 1435 || !inside(end + 4)); if (!ok) printf("    not from %d to %d\n", top, end); return ok; };
            auto group = [&](int top, int row) { mouse = {LONG(left + 100 * k), LONG(top + (kListHead + kSettingRow * (row + 0.5f)) * k)}; click(100); };
            mapFrames(60); tab(2); const int shut = int(low) - tall(0); CHECK(lies(shut, 0)); group(shut, 4); const int one = std::min(shut, 1440 - tall(1u << 2)); CHECK(lies(one, 1u << 2));      // it grows down as far as there is room
            group(one, 4); CHECK(lies(one, 0)); int top = one; for (int g = 0; g < int(kSettingGroups.size()); g++) { const std::vector<int> v = settingRows((1u << g) - 1); group(top, int(std::find(v.begin(), v.end(), kGroupRow + g) - v.begin())); top = std::min(top, 1440 - tall((2u << g) - 1)); }      // closed: the top stays where it is, and so what is under the mouse
            CHECK(!mapSets && top >= 0 && top == 1440 - tall(~0u)); CHECK(lies(top, ~0u)); opened = true;      // all of them fit
            mouse = {LONG(left + 66 * k), LONG(1440 - 24 * k)}; click(); }
          open(); struct { int row; const char* key; float was, is; } sw[] = {{6, "HoldStopKey", 1, 0}, {10, "MinimapStops", 0, 1}, {11, "ShortestKeepsEnd", 0, 1}, {12, "LineColours", 1, 0}, {13, "IconColours", 1, 0}, {14, "RoadArrows", 1, 2}, {15, "RoadGlow", 1, 2}, {17, "RemoveMarkers", 1, 0}, {18, "AvoidWantedAreas", 1, 0}, {19, "MarkersInView", 1, 0}, {20, "MarkerSize", 0, 1}, {21, "MapLineWidth", 0, 1}, {22, "DevMode", 1, 0}, {23, "MapLineOutline", 0, 1}, {9, "StopList", 1, 2}};
          for (auto& w : sw) { CHECK(file(w.key) == w.was); set(w.row, w.row == 9 || w.row == 14 || w.row == 15 || w.row == 20 || w.row == 21 || w.row == 23 ? kListWidth - 20 : 100); } CHECK(!mapSets); ticks(900); for (auto& w : sw) { if (file(w.key) != w.is) printf("    %s\n", w.key); CHECK(file(w.key) == w.is); }      // written once the map is closed
          { puts("    without Dev mode nothing is written down"); const int n = logged; run(s, g); ticks(600); CHECK(logged == n); }
          CHECK(stopIcons() == 2); open(); for (auto& w : sw) set(w.row, w.row == 9 || w.row == 14 || w.row == 15 || w.row == 20 || w.row == 21 || w.row == 23 ? 200 : 100); ticks(900); for (auto& w : sw) CHECK(file(w.key) == w.was); { const int n = logged; run(s, g); ticks(600); CHECK(logged > n); }
          puts("    numbers: only on their arrows, and the route is drawn again on the map"); { const Out had = run(s, g); open(); set(2, 260); mapFrames(700); CHECK(!mapSets); set(2, kListWidth - 20); set(2, kListWidth - 20); set(3, 200); set(4, kListWidth - 20); set(5, kListWidth - 20); mapFrames(900); CHECK(mapSets == 1 && stopIcons() == 2 && wpOn && wp[0] == gx); Out n = run(s, g); CHECK(order(n, A.x, A.y, B.x, B.y)); mapSets = 0; mapFrames(900); CHECK(!mapSets);
            ticks(900); CHECK(file("CornerMetres") == 1750 && file("PreferHighways") == 1.5f && file("MaxDetour") == 2.75f && std::fabs(file("MaxStraight") - 1.7f) < 0.001f); ticks(1500); CHECK(!mapSets);
            open(); set(1, kListWidth - 20); set(1, kListWidth - 20); mapFrames(900); CHECK(mapSets == 1); ticks(900); CHECK(file("CornerMetres") == 4000 && file("PreferHighways") == 0.5f); open(); set(1, 200); ticks(900); CHECK(file("CornerMetres") == 1250 && file("PreferHighways") == 2 && file("MaxStraight") == 1.6f); (void)had; }      // from Custom to the first, the second, and back
          } else {
          puts("    switching off and on"); { ticks(2500); open(); set(0, 100); mapFrames(700); CHECK(mapSets == 1 && wpOn); Out n = run(s, g); CHECK(n.path == a.path); set(0, 100); mapFrames(700); CHECK(mapSets == 1); n = run(s, g); CHECK(order(n, A.x, A.y, B.x, B.y) && stopIcons() == 2); mapSets = 0; ticks(2500); CHECK(!mapSets);      // the window stays there while it is off
            open(); set(0, 100); ticks(4000); CHECK(file("Enabled") == 0); mapFrames(60); tab(1); spot(100, kListTabs + 16); click(); CHECK(!mapSets); tab(2); set(0, 100); ticks(4000); CHECK(file("Enabled") == 1 && wpOn); }
          puts("    keys (not F3: the menu test has that one in its bindings.ini, which all tests share)"); { auto hit = [&](int key) { keyCode = key; keyDown = true; mapFrames(100); keyDown = false; mapFrames(100); }; const int was = keyCode; shiftDown = false; open(); set(8, 280); hit('W'); hit(VK_F9); ticks(900); CHECK(file("SwitchKey") == VK_F9 && file("Enabled") == 1);      // a key of the game is refused
            open(); set(8, 280); ticks(1200); hit(VK_F7); ticks(900); CHECK(file("SwitchKey") == VK_F9); open(); set(8, 280); spot(100, high - 20); click(); hit(VK_F7); ticks(900); CHECK(file("SwitchKey") == VK_F9);      // the map closed, or a click elsewhere: no longer waiting
            open(); set(8, 280); hit(VK_F7); tab(0); ticks(900); CHECK(file("SwitchKey") == VK_F7); keyCode = was; shiftDown = true; }
          puts("    moving it, and the defaults"); { open(); spot(150, high - 20); mapFrames(60); mouseDown = true; mapFrames(60); mouse.x += 400; mouse.y -= 40; mapFrames(60); mouseDown = false; mapFrames(400); left += 400; low -= 40; tab(0); tab(2);
            button(); mapFrames(4200); button(); CHECK(pans()); ticks(900); CHECK(file("SwitchKey") == VK_F7 && file("MapListX") > 5); open(); button(); button(); mapFrames(700); CHECK(mapSets == 1); ticks(900); CHECK(file("SwitchKey") == VK_F11 && file("MinimapStops") == 1 && file("MapListX") > 5); }      // two clicks, and the window stays there
          } mouse = {0, 0}; { FILE* f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); } wpOn = false; offIcon(); ticks(3000);
          } else if (argv[3][7] == 'k' || argv[3][7] == 'r') {
            puts("  arrows on the road"); jumpTo(0x39FF910, (void*)showMarker); jumpTo(0x19AFE80, (void*)groundUnder); start(); shiftDown = true; press(B.x, B.y); press(gx, gy); shiftDown = false; Out o = run(s, g); CHECK(stopIcons() == 2);
            std::vector<std::array<float, 3>> way; for (uint32_t v : o.path) way.push_back({J[v].x, J[v].y, J[v].x * 0.1f}); float all = 0; for (size_t i = 1; i < way.size(); i++) all += std::hypot(way[i][0] - way[i - 1][0], way[i][1] - way[i - 1][1]);
            auto place = [&](float done, float side = 0) {      // the player so far on the route; the game has taken off what lies behind
                size_t i = 1; float left = done; for (; i + 1 < way.size(); i++) { const float l = std::hypot(way[i][0] - way[i - 1][0], way[i][1] - way[i - 1][1]); if (left <= l) break; left -= l; }
                const float dx = way[i][0] - way[i - 1][0], dy = way[i][1] - way[i - 1][1], l = std::hypot(dx, dy); me[0] = way[i - 1][0] + dx * left / l - dy / l * side; me[1] = way[i - 1][1] + dy * left / l + dx / l * side;
                float* p = reinterpret_cast<float*>(slots_ + 0xA0); for (size_t k = i - 1; k < way.size(); k++, p += 4) { p[0] = way[k][0]; p[1] = way[k][1]; p[2] = way[k][2]; p[3] = 4; } at<int>(slots_, 0x10) = int(way.size() - i + 1); };
            auto frames = [&](int n) { for (int k = 0; k < n; k++) frame(); }; std::vector<uint32_t> colours; std::vector<std::array<float, 2>> spots; float worst = 0, tilt = 0; int most = 0;
            auto look = [&] { most = std::max(most, int(shownLast.size())); for (const Shown& m : shownLast) {
                float d = 1e9f, fx = 0, fy = 0; for (size_t i = 1; i < way.size(); i++) { const float ax = way[i - 1][0], ay = way[i - 1][1], dx = way[i][0] - ax, dy = way[i][1] - ay, l = std::hypot(dx, dy), q = std::fmax(0.f, std::fmin(1.f, ((m.at[0] - ax) * dx + (m.at[1] - ay) * dy) / l / l)), e = std::hypot(ax + q * dx - m.at[0], ay + q * dy - m.at[1]);
                    const double tx = std::sin(m.turn[2]), c = std::cos(m.turn[2]), sx = std::sin(m.turn[0]), cx = std::cos(m.turn[0]), sy = std::sin(m.turn[1]), cy = std::cos(m.turn[1]); (void)cy; const float zx = float(c * sy + tx * sx * cy), zy = float(tx * sy - c * sx * cy); if (e < 0.1f && (d > 0.1f || zx * dx / l + zy * dy / l > fx)) { d = e; fx = zx * dx / l + zy * dy / l; fy = float(-tx * cx); const float ny = float(c * cx), nz = float(sx); tilt = std::fmax(tilt, std::fabs(fy - 0.0995f) + std::fabs(ny) + std::fabs(nz + 0.995f)); } }
                worst = std::fmax(worst, d); CHECK(fx > 0.6f && std::fabs(m.at[2] - (m.at[0] * 0.1f + 0.23f)) < 0.01f && m.kind == 0x0C5B4035 && m.size[1] < 0.25f); const float ahead = std::hypot(m.at[0] - me[0], m.at[1] - me[1]); CHECK(ahead < 170);
                const uint32_t tint = m.colour & 0xFFFFFF; if (std::find(colours.begin(), colours.end(), tint) == colours.end()) colours.push_back(tint);
                bool old = false; for (auto& q : spots) old |= std::hypot(q[0] - m.at[0], q[1] - m.at[1]) < 0.3f; if (!old) spots.push_back({m.at[0], m.at[1]}); } };
            place(5); frames(12); CHECK(shownLast.size() == 3); look(); CHECK(colours.size() == 1 && worst < 0.1f); printf("    %zu arrows, first colour %06X\n", shownLast.size(), colours[0]);
            if (argv[3][7] == 'k') {
            auto hidden = [&](const char* what, auto on, auto off) { on(); const bool otherArrowsWere = otherArrows; frames(12); if (!shownLast.empty()) printf("    %s: %zu\n", what, shownLast.size()); CHECK(shownLast.empty()); off(); frames(12 + (otherArrowsWere ? 40 : 0)); if (shownLast.size() != 3) printf("    after %s: %zu\n", what, shownLast.size()); CHECK(shownLast.size() == 3); };
            hidden("a mission", [&] { flag = 1; }, [&] { flag = 0; }); hidden("on foot", [&] { inCar = false; }, [&] { inCar = true; });
            hidden("a script's route", [&] { slots_[0x2F990] = 1; }, [&] { slots_[0x2F990] = 4; }); hidden("next to a script's route", [&] { other = 2; }, [&] { other = 0; }); hidden("another mod's arrows", [&] { otherArrows = true; }, [&] { otherArrows = false; });
            hidden("away from the road", [&] { place(5, 45); }, [&] { place(5); }); hidden("no player known", [&] { silent = true; frames(35); }, [&] { silent = false; }); hidden("a broken route", [&] { at<int>(slots_, 0x10) = 70000; }, [&] { place(5); }); hidden("no route", [&] { at<int>(slots_, 0x10) = 0; }, [&] { place(5); });
            hidden("switched off", [&] { keyDown = true; ticks(200); keyDown = false; }, [&] { keyDown = true; ticks(200); keyDown = false; }); const float to = wp[0]; CHECK(to == gx);
            noRoad = true; place(700); frames(12); CHECK(shownLast.size() >= 3); for (const Shown& m : shownLast) CHECK(std::fabs(m.at[2] - m.at[0] * 0.1f - 0.08f) < 0.02f && std::fabs(-std::sin(m.turn[2]) * std::cos(m.turn[0])) < 0.11f); noRoad = false; frames(12);      // the ground is not there yet: the height of the road points
            look(); place(5); frames(12); colours.clear(); spots.clear(); groundAsks = 0;
            for (float at_ = 5; at_ < all; at_ += 5) { place(at_); frame(); if (at_ > 30) look(); } printf("    a drive of %.0f m: %zu places, %zu colours, at most %d at a time, %.2f m off, tilt %.3f off, %d looks at the ground\n", all, spots.size(), colours.size(), most, worst, tilt, groundAsks);
            CHECK(colours.size() == 3 && worst < 0.1f && tilt < 0.02f && most >= 6 && most <= 9 && spots.size() > size_t(all / 20) - 8 && spots.size() < size_t(all / 20) + 3 && groundAsks < int(spots.size()) + 12);
            } else {
            puts("  the other looks, and the glow"); const std::string ini_ = argv[2]; const std::string ini = ini_.substr(0, ini_.find_last_of("/\\") + 1) + "GpsTools.ini", original = slurp(ini); auto write = [&](int look, int glow, int arrows) { (void)arrows; std::string t = original; size_t q = t.find("RoadArrows="); CHECK(q != t.npos); t[q + 11] = char('0' + look); q = t.find("RoadGlow="); CHECK(q != t.npos); t[q + 9] = char('0' + glow); FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); frames(34); };
              place(5); frames(12); auto near_ = [&] { for (const Lit& l : litLast) { const float d = std::hypot(l.at[0] - me[0], l.at[1] - me[1]); CHECK(d < 56 && std::fabs(l.at[2] - l.at[0] * 0.1f - 0.8f) < 0.05f && l.wide == 4 && l.strong > 0); } }; CHECK(litLast.size() >= 1 && litLast.size() <= 3); near_(); float slight = 0; for (const Lit& l : litLast) { slight = std::fmax(slight, l.strong); CHECK(l.colour == (shownLast[0].colour & 0xFFFFFF)); } CHECK(slight <= 1.5f);
              write(1, 0, 0); CHECK(litLast.empty() && shownLast.size() == 3); write(1, 3, 0); float strong = 0; for (const Lit& l : litLast) strong = std::fmax(strong, l.strong); CHECK(strong > 5 && strong <= 15);
              for (int look : {2, 3}) { write(look, 1, 0); int most_ = 0; float wide = 0, long_ = 0; for (float at_ = 5; at_ < 400; at_ += 7) { place(at_); frame(); most_ = std::max(most_, int(shownLast.size())); CHECK(litLast.size() <= 7); near_(); for (const Shown& m : shownLast) { wide = m.size[0]; long_ = m.size[2]; CHECK(m.size[1] < 0.25f && m.kind == 0x0C5B4035); } } printf("    look %d: at most %d at a time, %.2f wide, %.2f long, %zu lights\n", look, most_, wide, long_, litLast.size()); CHECK(most_ >= 7 && most_ <= 9 && (look == 2 ? wide > 2 : wide < 0.6f && long_ > 4)); place(5); }
              write(4, 2, 0); frames(20); CHECK(litLast.size() >= 6 && litLast.size() <= 7); for (size_t i = 0; i < litLast.size(); i++) { const Lit& l = litLast[i]; CHECK(l.wide == 7 && l.strong > 0 && l.strong <= 10 && std::fabs(l.at[2] - l.at[0] * 0.1f - 2.7f) < 0.1f); if (i) { const float d = std::hypot(l.at[0] - litLast[i - 1].at[0], l.at[1] - litLast[i - 1].at[1]); if (!(d > 2.5f && d < 6.2f)) printf("    lights %d: %.2f m apart, strong %.2f\n", int(i), d, l.strong); CHECK(d > 2.5f && d < 6.2f); } }
              { struct End { float x, y, z; }; auto ends = [&](const Shown& m, End& a, End& b) {      // where the model's straight ends come out
                    const float tx = std::sin(m.turn[2]), c = std::cos(m.turn[2]), sx = std::sin(m.turn[0]), cx = std::cos(m.turn[0]), sy = std::sin(m.turn[1]), cy = std::cos(m.turn[1]); const float X[3] = {c * cy - tx * sx * sy, tx * cy + c * sx * sy, -cx * sy}, Z[3] = {c * sy + tx * sx * cy, tx * sy - c * sx * cy, cx * cy};
                    const float h = 0.4985f * m.size[0], q = -0.1305f * m.size[2]; a = {m.at[0] - X[0] * h + Z[0] * q, m.at[1] - X[1] * h + Z[1] * q, m.at[2] - X[2] * h + Z[2] * q}; b = {m.at[0] + X[0] * h + Z[0] * q, m.at[1] + X[1] * h + Z[1] * q, m.at[2] + X[2] * h + Z[2] * q}; CHECK(std::fabs(Z[2]) < 0.12f); };
                auto off = [&](const End& e) { float d = 1e9f; for (size_t i = 1; i < way.size(); i++) { const float ax = way[i - 1][0], ay = way[i - 1][1], dx = way[i][0] - ax, dy = way[i][1] - ay, l = std::hypot(dx, dy), q = std::fmax(0.f, std::fmin(1.f, ((e.x - ax) * dx + (e.y - ay) * dy) / l / l)); d = std::fmin(d, std::hypot(ax + q * dx - e.x, ay + q * dy - e.y)); } return d; };
                float gap = 0, away = 0, height = 0, least = 1e9f, most_ = 0, begin = 0; float sharp = 0; int many = 0, moved = 0, kept = 0; std::vector<End> before;
                for (float at_ = 5; at_ < 1500; at_ += 4) { place(at_); frame(); const std::vector<Shown> v = shownLast; many = std::max(many, int(v.size())); if (at_ < 40) continue; CHECK(!v.empty()); if (v.empty()) continue;
                    std::vector<End> now, bends; float whole = 0; End me_{me[0], me[1], 0}, last = me_; for (size_t i = 0; i < v.size(); i++) { CHECK(v[i].size[1] < 0.1f && v[i].kind == 0x0C5B4035 && v[i].size[0] < 25); End a, b; ends(v[i], a, b); bool turned = std::hypot(b.x - last.x, b.y - last.y) < std::hypot(a.x - last.x, a.y - last.y);
                        if (!i && v.size() > 1) { End c, d; ends(v[1], c, d); auto to = [&](const End& e) { return std::fmin(std::hypot(e.x - c.x, e.y - c.y), std::hypot(e.x - d.x, e.y - d.y)); }; const bool right = to(a) < to(b);      // the first one may begin behind the player: the end that joins the second is its far one
                            if (right != turned) printf("    at %.0f the first strip, %.2f m long, has its far end nearer to the player; joins the second within %.3f m\n", at_, std::hypot(a.x - b.x, a.y - b.y), std::fmin(to(a), to(b))); turned = right; }
                        if (turned) std::swap(a, b);
                        const float g_ = std::hypot(a.x - last.x, a.y - last.y); if (i && g_ > 0.15f) { printf("    gap %.2f at %.0f, strip %d of %d, %.0f m ahead; pieces:", g_, at_, int(i), int(v.size()), std::hypot(a.x - me[0], a.y - me[1])); for (const Shown& m : v) printf(" %.1f", m.size[0]); puts(""); } if (i) gap = std::fmax(gap, g_); else begin = std::fmax(begin, g_); whole += std::hypot(b.x - a.x, b.y - a.y); for (const End& e : {a, b}) { away = std::fmax(away, off(e)); height = std::fmax(height, std::fabs(e.z - e.x * 0.1f - 0.25f)); } last = b; if (i + 1 < v.size()) now.push_back(b); if (i) { const float tx = std::sin(v[i].turn[2]), c = std::cos(v[i].turn[2]), sx = std::sin(v[i].turn[0]), sy = std::sin(v[i].turn[1]), cy = std::cos(v[i].turn[1]), q = 0.141f * v[i].size[2]; bends.push_back(a); bends.push_back({v[i].at[0] + (c * sy + tx * sx * cy) * q, v[i].at[1] + (tx * sy - c * sx * cy) * q, 0}); if (i + 1 == v.size()) bends.push_back(b); } }
                    for (size_t i = 2; i < bends.size(); i++) { const float ax = bends[i - 1].x - bends[i - 2].x, ay = bends[i - 1].y - bends[i - 2].y, bx = bends[i].x - bends[i - 1].x, by = bends[i].y - bends[i - 1].y; sharp = std::fmax(sharp, std::fabs(std::atan2(ax * by - ay * bx, ax * bx + ay * by)) * 57.3f); }
                    for (const End& e : before) { if (std::hypot(e.x - me[0], e.y - me[1]) < 12) continue; float d = 1e9f; for (const End& q : now) d = std::fmin(d, std::hypot(q.x - e.x, q.y - e.y)); d < 0.05f ? kept++ : moved++; } before = now; least = std::fmin(least, whole); most_ = std::fmax(most_, whole); }
                printf("    strips: at most %d, %.0f to %.0f m of line, gaps up to %.2f m, %.2f m off the route, heights %.2f off, begins %.1f m from the player, %d joints stayed, %d did not, sharpest %.0f degrees\n", many, least, most_, gap, away, height, begin, kept, moved, sharp);
                CHECK(many <= 9 && least > 30 && most_ > 100 && gap < 0.15f && away < 2.6f && sharp < 30 && height < 0.12f && begin < 3 && moved * 50 < kept); place(5); frames(12); }
              inCar = false; frames(12); CHECK(shownLast.empty() && litLast.empty()); inCar = true; frames(12); CHECK(!shownLast.empty());
              write(0, 1, 0); CHECK(shownLast.empty() && litLast.empty()); write(1, 1, 0); CHECK(shownLast.size() == 3); noLights = true; frames(5); CHECK(shownLast.size() == 3 && litLast.empty()); noLights = false; FILE* f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); }
            for (float at_ = 400; at_ < all - 12 && argv[3][7] == 'r'; at_ += 25) { place(at_); frame(); }      // past the stops
            place(all - 12); frames(10); CHECK(shownLast.empty());
          } else if ((argv[3][7] >= 'l' && argv[3][7] <= 'n') || argv[3][7] == 'u' || argv[3][7] == 'v') {
            puts("  red wanted areas"); jumpTo(0x39FF910, (void*)showMarker); jumpTo(0x19AFE80, (void*)groundUnder); jumpTo(0x4B40, (void*)heatLock); jumpTo(0x4D9DAB0, (void*)heatUnlock);
            // Two characters' records as the game keeps them: a table by victim, in it one by faction, in that lists of crimes. Two empty places in between.
            alignas(16) static uint8_t items[4 * 0x108], all_[0x40], victims[2][0x110], factions[2][0x110], byWhom[2][0x10], crimeList[2][0x10], crime[2][0x140], other_[0x200]; static uint32_t use[4] = {0x5FFFF, 0x1C0013, 0x7FFFF, 0x1C0001}; static void* crimes_[2];
            alignas(16) static uint8_t shape[0xC0], outline[0x40]; static float corner_[8][4]; static void *shapeAt = shape, *shapes[1] = {&shapeAt}; static uint8_t defs[2][0x50]; alignas(16) static uint8_t table[4 * 16];
            at<void*>(all_, 0) = items; at<uint32_t>(all_, 8) = 0x108; at<uint32_t>(all_, 0xC) = 4; at<void*>(all_, 0x28) = use; at<uint32_t>(all_, 0x30) = 0x1FFFF;
            for (int k = 0; k < 2; k++) { uint8_t* r = items + (k ? 2 : 0) * 0x108; at<uint64_t>(r, 8) = uint64_t(other_ + k * 0x100) | 3; at<uint32_t>(r, 0x58) = 1; at<void*>(r, 0x60) = victims[k]; memset(victims[k], 0x80, 16); memset(factions[k], 0x80, 16); victims[k][5] = 0x11; at<uint32_t>(victims[k], 0x10 + 5 * 16) = 7; at<void*>(victims[k], 0x18 + 5 * 16) = byWhom[k];
                at<uint32_t>(byWhom[k], 0) = 1; at<void*>(byWhom[k], 8) = factions[k]; factions[k][3] = 0x22; at<uint32_t>(factions[k], 0x10 + 3 * 16) = 0x11CA4541; at<void*>(factions[k], 0x18 + 3 * 16) = crimeList[k]; at<uint32_t>(crimeList[k], 4) = 1; crimes_[k] = crime[k]; at<void*>(crimeList[k], 8) = &crimes_[k]; }
            at<uint32_t>(G, 0xA9E8AE0) = 4; at<void*>(G, 0xA9E8AE8) = table; at<uint32_t>(table, (0x11CA4541 & 3) * 16) = 0x11CA4541; at<void*>(table, (0x11CA4541 & 3) * 16 + 8) = defs[0]; at<uint32_t>(table, 2 * 16) = 0x22222222; at<void*>(table, 2 * 16 + 8) = defs[1]; at<uint32_t>(defs[1], 0) = 2;      // a gang
            const uint32_t clock[7] = {5, 9, 7, 0x7E3, 0xE, 0x31, 0xD}; memcpy(G + 0xAB5CDC0, clock, sizeof clock); const uint32_t is = 0x5D4D87E9; CHECK(reinterpret_cast<uint32_t (*)(void*, int)>(G + 0x5351DC0)(G + 0xAB5CDC0, 1970) == is);      // 9 August 2019, 14:49:13, as read from the running game
            wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(gx, gy); const Out plain = run(s, g); sound(plain); CHECK(plain.path.size() > 12); const Junction& M = J[plain.path[plain.path.size() / 2]]; const float R_ = 260; printf("    the area is around %.0f %.0f\n", M.x, M.y);
            uint8_t* c = crime[0]; auto circle = [&] { at<uint32_t>(c, 4) = 0; at<float>(c, 0x100) = M.x; at<float>(c, 0x104) = M.y; at<float>(c, 0x110) = R_; }; auto crossed = [&](const Out& o) { float in = 0; for (size_t i = 1; i < o.path.size(); i++) { const Junction &a_ = J[o.path[i - 1]], &b_ = J[o.path[i]]; if (std::hypot((a_.x + b_.x) / 2 - M.x, (a_.y + b_.y) / 2 - M.y) < R_) in += std::hypot(a_.x - b_.x, a_.y - b_.y); } return in; };
            at<uint32_t>(c, 0xD0) = 0x622EEB4E; at<uint32_t>(c, 0xE8) = is + 500; circle(); CHECK(crossed(plain) > 100); const bool search_ = argv[3][7] >= 'u'; at<void*>(G, 0x99AB288) = search_ ? nullptr : all_; at<void*>(G, 0xAB56E38) = other_; dropped = 0;
            auto line = [&](const Out& o) { float* p = reinterpret_cast<float*>(slots_ + 0xA0); for (uint32_t v : o.path) { p[0] = J[v].x; p[1] = J[v].y; p[2] = 0; p[3] = 4; p += 4; } at<int>(slots_, 0x10) = int(o.path.size()); }; line(plain);
            Out o = plain; if (!search_) { puts("    it turns up on the route: drawn again once, round it"); ticks(5500); CHECK(dropped == 1 && wpOn); o = run(s, g); sound(o); show("round it", o); CHECK(crossed(o) < 1 && o.path != plain.path); line(o); ticks(3000); CHECK(dropped == 1 && heatLocks > 5 && !heatHeld); }
            auto routeIs = [&](const char* what, bool round, auto set, auto back) { set(); ticks(1300); const Out r = run(s, g); sound(r); if ((crossed(r) < 1) != round) printf("    %s: %.0f m inside\n", what, crossed(r)); CHECK((crossed(r) < 1) == round); if (!round) CHECK(r.path == plain.path); back(); ticks(1300); const Out again = run(s, g); CHECK(crossed(again) < 1); };
            if (search_) {
              puts("    the circle where the police search, during a chase"); 
              static uint8_t pool[0x40]; static std::vector<uint8_t> inc(3 * 0xB2C0); static uint32_t used[3] = {0x20000, 1, 0x20001}; at<void*>(pool, 0) = inc.data(); at<uint32_t>(pool, 8) = 0xB2C0; at<uint32_t>(pool, 0xC) = 3; at<void*>(pool, 0x28) = used; at<uint32_t>(pool, 0x30) = 0x20000;
              uint8_t* p = inc.data() + 2 * 0xB2C0; float* onMap = reinterpret_cast<float*>(G + 0x74F6A40); auto place = [&](float x, float y, float r) { at<float>(p, 0x2AD0) = onMap[0] = x; at<float>(p, 0x2AD4) = onMap[1] = y; onMap[4] = r; };
              place(M.x, M.y, R_); at<uint32_t>(p, 0x2B58) = 1; at<uint32_t>(p, 0xB22C) = 1; at<uint32_t>(p, 0xB26C) = 0x121C00FF; at<uint32_t>(inc.data(), 0x2B58) = 3;
              puts("    they see you: nothing changes"); stars = 2; dropped = 0; at<void*>(G, 0xA02CEB8) = pool; ticks(6000); CHECK(!dropped && run(s, g).path == plain.path);
              puts("    out of sight: drawn again once, round the circle"); at<uint32_t>(p, 0xB26C) = 0x902800FF; ticks(5500); CHECK(dropped == 1); o = run(s, g); sound(o); show("round the circle", o); CHECK(crossed(o) < 1 && o.path != plain.path); line(o); ticks(3000); CHECK(dropped == 1);
              if (argv[3][7] == 'v') {
              routeIs("seen again", false, [&] { at<uint32_t>(p, 0xB26C) = 0x121C00FF; }, [&] { at<uint32_t>(p, 0xB26C) = 0x902800FF; }); routeIs("the chase is over, all left behind", false, [&] { at<uint32_t>(p, 0xB22C) = 0; }, [&] { at<uint32_t>(p, 0xB22C) = 1; }); routeIs("no stars", false, [&] { stars = 0; ticks(600); }, [&] { stars = 3; ticks(600); });
              routeIs("a circle of something else", false, [&] { onMap[0] += 50; }, [&] { onMap[0] -= 50; }); routeIs("an incident that has ended", false, [&] { at<uint32_t>(p, 0x2B58) = 3; }, [&] { at<uint32_t>(p, 0x2B58) = 1; }); routeIs("a free place", false, [&] { used[2] = 1; }, [&] { used[2] = 0x20001; });
              routeIs("no radius", false, [&] { onMap[4] = 0; }, [&] { onMap[4] = R_; }); routeIs("a radius that makes no sense", false, [&] { onMap[4] = NAN; }, [&] { onMap[4] = R_; }); routeIs("no incidents", false, [&] { at<void*>(G, 0xA02CEB8) = nullptr; }, [&] { at<void*>(G, 0xA02CEB8) = pool; });
              { const char* key = "AvoidWantedAreas="; auto setting = [&](char v) { std::string q = slurp(ini); const size_t k = q.find(key); CHECK(k != q.npos); if (k == q.npos) return; q[k + strlen(key)] = v; FILE* f = fopen(ini.c_str(), "wb"); fwrite(q.data(), 1, q.size(), f); fclose(f); ticks(1300); }; routeIs("switched off", false, [&] { setting('0'); }, [&] { setting('1'); }); }
              } else {
              puts("    you are in the middle of it: the short way out"); memcpy(me, &M, 12); ticks(1300); const uint32_t mid = uint32_t(&M - J.data()); const Out out_ = run(mid, g); CHECK(out_.found && !out_.path.empty() && out_.path.front() == mid && out_.path.back() == g); CHECK(crossed(out_) < 2.5f * R_); memcpy(me, &J[s], 12); ticks(1300);
              puts("    it is over: the short way again"); o = run(s, g); line(o); ticks(21000); dropped = 0; stars = 0; at<uint32_t>(p, 0xB22C) = 0; ticks(5500); CHECK(dropped == 1 && run(s, g).path == plain.path); }
              at<void*>(G, 0xA02CEB8) = nullptr; stars = 0;
            } else {
            if (argv[3][7] == 'l') {
            routeIs("it is over", false, [&] { at<uint32_t>(c, 0xE8) = is - 1; }, [&] { at<uint32_t>(c, 0xE8) = 0; }); routeIs("without an end", true, [&] { at<uint32_t>(c, 0xE8) = 0; }, [&] { at<uint32_t>(c, 0xE8) = is + 1; }); routeIs("a crime taken back", false, [&] { at<uint32_t>(c, 0xD0) = 0; }, [&] { at<uint32_t>(c, 0xD0) = 1; });
            routeIs("a gang's", false, [&] { at<uint32_t>(factions[0], 0x10 + 3 * 16) = 0x22222222; }, [&] { at<uint32_t>(factions[0], 0x10 + 3 * 16) = 0x11CA4541; }); routeIs("a faction nobody knows", false, [&] { at<uint32_t>(factions[0], 0x10 + 3 * 16) = 0x33333333; }, [&] { at<uint32_t>(factions[0], 0x10 + 3 * 16) = 0x11CA4541; });
            routeIs("the other character plays", false, [&] { at<void*>(G, 0xAB56E38) = other_ + 0x100; }, [&] { at<void*>(G, 0xAB56E38) = other_; }); routeIs("nobody plays yet", false, [&] { at<void*>(G, 0xAB56E38) = nullptr; }, [&] { at<void*>(G, 0xAB56E38) = other_; }); routeIs("no records", false, [&] { at<void*>(G, 0x99AB288) = nullptr; }, [&] { at<void*>(G, 0x99AB288) = all_; });
            routeIs("a place set free", false, [&] { use[0] = 0x1C0013; }, [&] { use[0] = 0x5FFFF; }); routeIs("a radius that makes no sense", false, [&] { at<float>(c, 0x110) = NAN; }, circle); routeIs("a place that makes no sense", false, [&] { at<float>(c, 0x100) = 1e20f; }, circle);
            const char* key = "AvoidWantedAreas="; auto setting = [&](char v) { std::string q = slurp(ini); const size_t k = q.find(key); CHECK(k != q.npos); if (k == q.npos) return; q[k + strlen(key)] = v; FILE* f = fopen(ini.c_str(), "wb"); fwrite(q.data(), 1, q.size(), f); fclose(f); ticks(1300); }; routeIs("switched off", false, [&] { setting('0'); }, [&] { setting('1'); });
            }
            puts("    outlines, as the ones read from the game"); auto square = [&](float h) { const float q[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}}; for (int i = 0; i < 8; i++) { corner_[i][0] = M.x + q[i][0] * h; corner_[i][1] = M.y + q[i][1] * h; } at<void*>(outline, 8) = corner_; at<uint16_t>(outline, 0x10) = 8; at<void*>(shape, 0x18) = outline;
                at<float>(shape, 0x90) = M.x - h; at<float>(shape, 0x94) = M.y - h; at<float>(shape, 0xA0) = M.x + h; at<float>(shape, 0xA4) = M.y + h; at<uint32_t>(c, 4) = 1; at<void*>(c, 8) = shapes; at<float>(c, 0x110) = 0; };
            if (argv[3][7] == 'l') { routeIs("an outline", true, [&] { square(R_); }, [&] { square(R_); }); routeIs("an outline that is not there", false, [&] { at<void*>(shape, 0x18) = nullptr; }, [&] { square(R_); }); routeIs("far too many points", false, [&] { at<uint16_t>(outline, 0x10) = 0xFFFF; }, [&] { square(R_); }); routeIs("the place is not loaded", false, [&] { shapeAt = nullptr; }, [&] { shapeAt = shape; });
            } else {
            if (argv[3][7] == 'm') { square(R_); puts("    during a chase the route stays, after it the new area counts"); at<uint32_t>(c, 0xD0) = 0; ticks(26000); const Out back = run(s, g); CHECK(back.path == plain.path); line(back); ticks(1500); dropped = 0; stars = 2; at<uint32_t>(c, 0xD0) = 1; ticks(6000); CHECK(!dropped); stars = 0; ticks(3500); CHECK(dropped == 1); o = run(s, g); CHECK(crossed(o) < 1); line(o);
            } else { puts("    it goes away: the short way again"); ticks(21000); dropped = 0; at<uint32_t>(c, 0xD0) = 0; ticks(5000); CHECK(dropped == 1); CHECK(run(s, g).path == plain.path); line(plain);
            puts("    one that is not on the way draws nothing again"); ticks(1500); dropped = 0; at<uint32_t>(c, 4) = 0; at<float>(c, 0x100) = 9000; at<float>(c, 0x104) = 9000; at<float>(c, 0x110) = 200; at<uint32_t>(c, 0xD0) = 1; ticks(5000); CHECK(!dropped && run(s, g).path == plain.path);
            puts("    the end inside it, and stops"); at<float>(c, 0x100) = gx; at<float>(c, 0x104) = gy; at<float>(c, 0x110) = 400; ticks(1300); sound(run(s, g)); circle(); ticks(1300); start(); shiftDown = true; press(B.x, B.y); press(gx, gy); shiftDown = false; o = run(s, g); sound(o); CHECK(crossed(o) < 2 * R_ + 30 && passes(o, A.x, A.y) && passes(o, B.x, B.y))      /* B lies in the middle of it: straight in and straight out */; } } }
            at<void*>(G, 0x99AB288) = nullptr; at<void*>(G, 0xAB56E38) = nullptr; CHECK(!heatHeld);
            if (stopIcons()) { mouse = {0, 0}; wipe(); wpOn = false; ticks(2500); CHECK(!stopIcons()); memcpy(me, &J[s], 12); ticks(600); }
          } else if (argv[3][7] == 'q') {
            puts("  stops with a controller"); char dir[MAX_PATH]; GetModuleFileNameA(nullptr, dir, MAX_PATH); strcpy(strrchr(dir, '\\') + 1, "pad\\SDL3.dll"); HMODULE sdl = LoadLibraryA(dir); CHECK(sdl != nullptr); int& buttons = *reinterpret_cast<int*>(GetProcAddress(sdl, "padButtons")); int& virt = *reinterpret_cast<int*>(GetProcAddress(sdl, "padVirtual"));
            jumpTo(0x2324150, (void*)mapAsk);
            at<void*>(mapView, 0) = G + 0x619E740; at<uint64_t>(mapView, 0x1C0) = 1; shiftDown = false; Out o; uint8_t* w = at<uint8_t*>(G, 0x74FC268); static uint8_t c[0x200]; at<void*>(c, 0x30) = mapOwner; at<void*>(mapOwner, 0x10) = mapView; auto update = reinterpret_cast<void (*)(void*)>(G + 0x2325160);
            auto frames = [&](int ms) { for (int t = 0; t < ms; t += 20) { at<void*>(w, 8) = wpOn ? wpNow : nullptr; at<uint32_t>(w, 0x10) = 0x1FFFF; memcpy(w + 0x14, wp, 8); update(c); memcpy(wpIcon + 0xD0, wp, 12); cleanIcons(); Sleep(20); } };
            bool onUp = false; auto event = [&] { at<uint32_t>(wpIcon, 0x140) = wpHandle; c[0xB0] = c[0xB1] = 1; };
            auto padPress_ = [&](float x, float y, int ms, int button = 0, uint32_t hover = 0) { frames(200); pressAt[0] = x; pressAt[1] = y; at<uint32_t>(c, 0x7C) = hover; buttons = 1 << button; if (!onUp) event(); frames(ms); buttons = 0; if (onUp) { frames(20); event(); } frames(120); at<uint32_t>(c, 0x7C) = 0; CHECK(!c[0xB0] && !c[0xB1]); };
            auto reset = [&] { wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); CHECK(!stopIcons()); }; ticks(2500);
            for (int up = 0; up < 2; up++) for (int button : {0, 2}) { onUp = up; printf("    the game reports a press when button %d %s\n", button, up ? "comes up" : "goes down"); reset();
                padPress_(B.x, B.y, 100, button); CHECK(wpOn && wp[0] == B.x && !stopIcons()); padPress_(gx, gy, 700, button); CHECK(stopIcons() == 1 && stopNear(B.x, B.y) && wp[0] == gx); o = run(s, g); CHECK(passes(o, B.x, B.y));
                padPress_(0, 0, 100, button, stopNear(B.x, B.y)); CHECK(!stopIcons() && wpOn && wp[0] == gx); padPress_(B.x, B.y, 700, button); CHECK(stopIcons() == 1); padPress_(gx, gy, 100, button); CHECK(!stopIcons() && wp[0] == gx); }
            onUp = false; puts("    held on and on, pressed twice while it waits, and the mouse"); reset(); padPress_(B.x, B.y, 100);
            frames(200); pressAt[0] = gx; pressAt[1] = gy; buttons = 1; event(); frames(100); CHECK(wp[0] == B.x); event(); frames(100); CHECK(wp[0] == B.x && !stopIcons()); frames(400); CHECK(wp[0] == gx && stopIcons() == 1); event(); frames(300); CHECK(wp[0] == gx && stopIcons() == 1); buttons = 0; frames(200);
            pressAt[0] = A.x; pressAt[1] = A.y; mouseDown = true; mouse = {1200, 300}; buttons = 1; frames(40); event(); frames(20); CHECK(wp[0] == A.x && !stopIcons()); frames(600); CHECK(!stopIcons()); mouseDown = false; buttons = 0; frames(400);      // a click is never kept back
            puts("    another press, or closing the map, ends the wait"); pressAt[0] = gx; pressAt[1] = gy; buttons = 1; event(); frames(60); c[0xB0] = c[0xB2] = 1; frames(20); CHECK(!c[0xB0]); c[0xB2] = 0; frames(600); CHECK(wp[0] == A.x && !stopIcons()); buttons = 0; frames(100);
            buttons = 1; event(); frames(60); ticks(900); frames(300); CHECK(wp[0] == A.x && !stopIcons()); buttons = 0; frames(200);
            buttons = 1; event(); frames(60); viewGone = true; at<void*>(mapOwner, 0x10) = nullptr; frames(600); CHECK(wp[0] == A.x && !stopIcons()); viewGone = false; at<void*>(mapOwner, 0x10) = mapView; buttons = 0; frames(200);
            puts("    a made-up controller does not count, and without the setting every press adds a stop"); virt = 1; ticks(2100); buttons = 1; pressAt[0] = gx; event(); frames(20); CHECK(wp[0] == gx && !stopIcons()); frames(600); CHECK(!stopIcons()); buttons = 0; virt = 0; ticks(2100);
            { std::string t = slurp(ini); size_t p = t.find("\nHoldStopKey=1"); CHECK(p != t.npos); t[p + 13] = '0'; FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); padPress_(B.x, B.y, 100); CHECK(stopIcons() == 1 && wp[0] == B.x); padPress_(A.x, A.y, 700); CHECK(stopIcons() == 2 && wp[0] == A.x);
              t[p + 13] = '1'; f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); }
            buttons = 1 << 12; ticks(300); CHECK(listText.find("\"held\":1") != listText.npos); buttons = 0; ticks(300); CHECK(listText.find("\"held\":0") != listText.npos); reset();
          } else if (argv[3][7] == 'o') {
            puts("  a click on a row moves the map there"); { uint8_t* pan = G + 0x22DAAC5; DWORD old; VirtualProtect(pan, 24, PAGE_EXECUTE_READWRITE, &old); const uint8_t undo[] = {0x48, 0x83, 0xC4, 0x60, 0x5E, 0xFF, 0x25, 0, 0, 0, 0}; memcpy(pan, undo, 11); at<void*>(pan, 11) = (void*)moveView; } 
            at<void*>(mapView, 0) = G + 0x619E740; at<uint64_t>(mapView, 0x1C0) = 1; const float k = 1440 / 1080.f; float* centre = &at<float>(mapView, 0x300); auto pan = reinterpret_cast<bool (*)(void*, const void*)>(G + 0x22DAAC0);
            auto row = [&](int i, float x = 100) { mouse = {LONG((40 + x) * k), LONG(1440 - (40 + listHeight(3)) * k + (kListHead + kListRow * (i + 0.5f)) * k)}; };
            auto put = [&](float x, float y) { centre[0] = x; centre[1] = y; mapPans = 0; steps.clear(); mapSets = 0; }; auto order = [&] { ticks(600); return listText.substr(listText.find("\"s\":")); };
            const Junction* P[3] = {&A, &B, &J[g]}; shiftDown = true; start(); press(B.x, B.y); press(gx, gy); run(s, g); mapFrames(400); const std::string was = order(); const float at0[3] = {wp[0], wp[1], wp[2]};
            for (int i : {0, 1, 2, 0}) { put(-3000, 5000); row(i); mapFrames(400); mouseDown = true; mapFrames(80); CHECK(!mapPans); mouseDown = false; mapFrames(900); printf("    row %d: %.0f %.0f after %d steps\n", i, centre[0], centre[1], mapPans); CHECK(std::hypot(centre[0] - P[i]->x, centre[1] - P[i]->y) < 0.5f && mapPans > 8 && mapPans < 60);
                for (size_t j = 1; j < steps.size(); j++) CHECK(steps[j] < 6500); const int n = mapPans; mapFrames(500); CHECK(mapPans == n); }      // it glides, and then lets the map go
            CHECK(!mapSets && order() == was && wp[0] == at0[0] && wp[1] == at0[1] && stopIcons() == 2);
            puts("    dragging still changes the order and does not move the map"); put(-3000, 5000); row(0); mapFrames(400); mouseDown = true; mapFrames(80); row(1); mapFrames(80); mouseDown = false; mapFrames(900); CHECK(!mapPans && order() != was); run(s, g);
            put(-3000, 5000); row(0); mapFrames(400); mouseDown = true; mapFrames(80); row(1); mapFrames(80); mouseDown = false; mapFrames(900); CHECK(!mapPans && order() == was); run(s, g);
            row(0); mapFrames(400); mouseDown = true; mapFrames(80); row(1); mapFrames(80); row(0); mapFrames(80); mouseDown = false; mapFrames(900); CHECK(!mapPans && order() == was);      // there and back: nothing
            row(0); mapFrames(400); mouseDown = true; mapFrames(80); mouse.x += 900; mapFrames(80); mouseDown = false; mapFrames(900); CHECK(!mapPans && order() == was);                    // let go beside the list
            puts("    the player moves the map meanwhile, its edge, and views it cannot move"); auto click = [&](int i, int ms) { row(i); mapFrames(400); mouseDown = true; mapFrames(60); mouseDown = false; mapFrames(ms); };
            put(-3000, 5000); click(0, 60); mouse = {1200, 300}; Sleep(400); alignas(16) const float by[4] = {5, 0, 0, 0}; CHECK(pan(mapView, by)); const int n = mapPans; mapFrames(600); CHECK(mapPans == n && std::hypot(centre[0] - A.x, centre[1] - A.y) > 100);
            put(-3000, A.y); edgeX = -2500; click(0, 900); CHECK(centre[0] == -2500 && mapPans < 40); edgeX = 1e9f; const int m = mapPans; mapFrames(400); CHECK(mapPans == m);
            viewGone = true; put(-3000, 5000); click(0, 500); viewGone = false; mapFrames(500); CHECK(!mapPans); at<uint32_t>(mapView, 0x450) = 1; click(0, 500); at<uint32_t>(mapView, 0x450) = 0; mapFrames(300); CHECK(!mapPans); at<uint64_t>(mapView, 0x1C0) = 0; click(0, 500); at<uint64_t>(mapView, 0x1C0) = 1; mapFrames(300); CHECK(!mapPans);
            at<void*>(mapView, 0) = G + 0x619E748; click(0, 500); at<void*>(mapView, 0) = G + 0x619E740; CHECK(!mapPans); centre[0] = NAN; click(0, 500); CHECK(!mapPans); put(-3000, 5000); click(0, 40); ticks(1500); put(-3000, 5000); mapFrames(500); CHECK(!mapPans);      // the map closed on the way: not at the next opening
            click(2, 900); CHECK(std::hypot(centre[0] - gx, centre[1] - gy) < 0.5f && order() == was); mouse = {0, 0};
            puts("    the stops in the world: heights from the route, and hidden while the game shows its own"); { jumpTo(0x39FF910, (void*)showMarker); jumpTo(0x19AFE80, (void*)groundUnder); auto says = [&](const char* w) { const bool ok = listText.find(w) != listText.npos; if (!ok) printf("    list %s, wanted %s\n", listText.c_str(), w); return ok; };
                auto setting = [&](const char* key, char v) { std::string t = slurp(ini); size_t p = t.find(std::string("\n") + key + "="); CHECK(p != t.npos); t[p + strlen(key) + 2] = v; FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); };
                const float q[3][4] = {{A.x + 20, A.y, 77.4f, 5}, {B.x, B.y - 30, -4.2f, 5}, {gx, gy, 31, 5}}; at<uint32_t>(slots_, 0x10) = 3; memcpy(slots_ + 0xA0, q, sizeof q); ticks(2600); CHECK(says("\"heights\":\"77|-4|31\",\"held\":0}"));
                const int sent_ = listSends; ticks(1000); CHECK(listSends - sent_ <= 2);      // not every frame
                const int was_ = keyCode; keyCode = VK_DOWN; keyDown = true; ticks(100); CHECK(says("\"held\":1}")); keyDown = false; ticks(100); CHECK(says("\"held\":0}")); keyCode = was_;
                setting("MarkerSize", '2'); CHECK(says("\"size\":2,\"heights\"")); setting("MarkerSize", '0'); CHECK(says("\"size\":0,\"heights\"")); setting("StopList", '0'); CHECK(says("\"mode\":0,\"s\":\"") && says("\"heights\":\"77|-4|31\"") && !says("\"s\":\"\"")); setting("MarkersInView", '0'); CHECK(says("\"s\":\"\"") && listText.find("heights") == listText.npos); setting("StopList", '1'); CHECK(says("\"mode\":1") && listText.find("heights") == listText.npos);
                setting("MarkersInView", '1'); at<uint32_t>(slots_, 0x10) = 0xFFFFFFFF; ticks(1500); CHECK(says("\"heights\":\"")); at<uint32_t>(slots_, 0x10) = 0; flag = 1; ticks(600); CHECK(says("\"s\":\"\"") && listText.find("heights") == listText.npos); flag = 0; }      // a broken count; during a mission nothing
            wipe(); wpOn = false; ticks(2500); CHECK(!stopIcons()); memcpy(me, &J[s], 12); ticks(600);
          } else if (argv[3][7] == 'f' || argv[3][7] == 's' || argv[3][7] == 't') {
          puts("  the X and the button of the list"); shiftDown = true; { uint8_t* pan = G + 0x22DAAC5; DWORD old; VirtualProtect(pan, 8, PAGE_EXECUTE_READWRITE, &old); const uint8_t yes[] = {0x48, 0x83, 0xC4, 0x60, 0x5E, 0xB0, 1, 0xC3}; memcpy(pan, yes, 8); }
          auto pans = [&] { float by[4] = {1, 1}; return reinterpret_cast<bool (*)(void*, const void*)>(G + 0x22DAAC0)(wp, by); }; const float k = 1440 / 1080.f;
          auto spot = [&](float x, float y, int n) { mouse = {LONG((40 + x) * k), LONG(1440 - (40 + listHeight(n)) * k + y * k)}; }; auto cross = [&](int i, int n) { spot(kListWidth - 18, kListHead + kListRow * (i + 0.5f), n); };
          auto click = [&](bool away = false) { mapFrames(400); CHECK(pans()); mouseDown = true; CHECK(!pans()); mapFrames(60); if (away) mouse.x -= 120; mouseDown = false; mapSets = 0; mapFrames(60); mapFrames(900); CHECK(pans()); };
          auto listIs = [&](std::vector<const Junction*> v) { ticks(600); std::string w = "\"s\":\""; char t[60]; for (size_t i = 0; i < v.size(); i++) { if (i + 1 < v.size()) snprintf(t, 60, "%.0f,%.0f,%d;", v[i]->x, v[i]->y, int(i) + 1); else snprintf(t, 60, "%.0f,%.0f\"", v[i]->x, v[i]->y); w += t; } bool ok = listText.find(w) != listText.npos; if (!ok) printf("    list %s, wanted %s\n", listText.c_str(), w.c_str()); return ok; };
          const Junction& Z = J[g]; start(); press(B.x, B.y); press(gx, gy); run(s, g); CHECK(listIs({&A, &B, &Z}));
          puts("  the names of the streets"); { CHECK(named("||")); auto streets = [&](uint32_t at_, uint32_t rest) { for (size_t i = 0; i < J.size(); i++) at<uint32_t>(&nodes[i * 0x34], 0x20) = J[i].x == A.x && J[i].y == A.y ? at_ : rest; };
            streets(0xF75FAD83, 0xEF838D1F); ticks(2600); CHECK(named("Sycamore Ave|SR-45|SR-45")); asks = 0; ticks(2600); mapFrames(400); CHECK(!asks);      // found once the roads are there, and not looked up again
            streets(0, 0x12345678); void* there = at<void*>(region, 0); at<void*>(region, 0) = (void*)0x10; press(C.x, C.y); ticks(2600); CHECK(named("Sycamore Ave|SR-45|SR-45|")); at<void*>(region, 0) = there; ticks(2600); CHECK(named("Sycamore Ave|SR-45|SR-45|"));      // roads just taken away by the game, a code we do not know
            streets(0, 0); start(); press(B.x, B.y); press(gx, gy); run(s, g); }
          cross(0, 3); click(true); CHECK(!mapSets && listIs({&A, &B, &Z}));                                       // let go beside the X
          cross(0, 3); click(); CHECK(mapSets == 1 && stopIcons() == 1 && !stopNear(A.x, A.y) && listIs({&B, &Z}) && colourAt(stopNear(B.x, B.y)) == 0xFF2ED2FF); o = run(s, g); CHECK(passes(o, B.x, B.y));
          cross(1, 2); click(); CHECK(mapSets == 1 && !stopIcons() && wpOn && std::hypot(wp[0] - B.x, wp[1] - B.y) < 1);  // the end: the last stop is the end now
          mouse = {0, 0}; wipe(); wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600);
          const Junction *P[4] = {&J[id[2][2]], &J[id[6][6]], &J[id[9][9]], &J[id[12][12]]}; const uint32_t mid = id[6][6], end = id[12][12];
          auto clicked = [&] { wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); for (int i : {2, 0, 3, 1}) press(P[i]->x, P[i]->y); CHECK(stopIcons() == 3); run(s, mid); CHECK(listIs({P[2], P[0], P[3], P[1]})); };
          if (argv[3][7] == 'f') { clicked(); spot(100, listHeight(4) - kListTabs - 15, 4); click(); CHECK(mapSets == 1 && listIs({P[2], P[0], P[3], P[1]})); run(s, mid); mapSets = 0; mapFrames(200); CHECK(mapSets == 1 && std::hypot(wp[0] - P[3]->x, wp[1] - P[3]->y) < 1 && listIs({P[0], P[1], P[2], P[3]})); o = run(s, end); CHECK(o.found && o.path.back() == end && passes(o, P[0]->x, P[0]->y) && passes(o, P[2]->x, P[2]->y));
          mapFrames(900); CHECK(mapSets == 1); click(); run(s, end); mapSets = 0; mapFrames(900); CHECK(!mapSets && stopIcons() == 3 && listIs({P[0], P[1], P[2], P[3]}));      // it is the shortest already
          { std::string t = original; size_t at_ = t.find("ShortestKeepsEnd=0"); CHECK(at_ != t.npos); t[at_ + 17] = '1'; FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); mouse = {0, 0}; ticks(1500); clicked(); spot(100, listHeight(4) - kListTabs - 15, 4); click(); run(s, mid); mapSets = 0; mapFrames(900); CHECK(mapSets == 1 && std::hypot(wp[0] - P[1]->x, wp[1] - P[1]->y) < 1); ticks(600); printf("    list %s\n", listText.c_str());
            CHECK(listText.find(std::to_string(int(std::lround(P[1]->x))) + "," + std::to_string(int(std::lround(P[1]->y))) + "\"") != listText.npos); f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); } }
          if (argv[3][7] == 'f') { mouse = {0, 0}; wipe(); wpOn = false; ticks(2500); }
          if (argv[3][7] != 'f') { puts("  the route line in the colours of the stops"); mouse = {0, 0}; clicked(); mapFrames(400); { uint8_t* body = G + 0x226ABE8; DWORD old; VirtualProtect(body, 32, PAGE_EXECUTE_READWRITE, &old); const uint8_t undo[] = {0x48, 0x83, 0xC4, 0x20, 0xFF, 0x25, 0, 0, 0, 0}; memcpy(body, undo, 10); at<void*>(body, 10) = (void*)lineDraw; }
            alignas(16) static uint8_t frame[0x400], made[4 * 0xA8], shown_[4 * 0xA8], lines[0x60], styles[0x200]; static float points[600][8]; uint8_t *F = frame + 0x80, *buffer = F - 0x60; int n = 0;
            const Junction* way[] = {&J[s], P[2], P[0], P[3], P[1]}; float total = 0; uint32_t corner[5] = {}; for (int a = 0; a < 4; a++) for (int i = 0; i < 100; i++) { if (!i) corner[a] = n; points[n][0] = way[a]->x + (way[a + 1]->x - way[a]->x) * i / 100; points[n][1] = way[a]->y + (way[a + 1]->y - way[a]->y) * i / 100; if (n) total += std::hypot(points[n][0] - points[n - 1][0], points[n][1] - points[n - 1][1]); points[n++][3] = total; }
            corner[4] = n - 1; at<void*>(buffer, 0) = points; at<uint32_t>(buffer, 0xC) = sizeof points; at<uint32_t>(F, 0x48) = n + 20; at<void*>(F, 0x180) = slots_; at<void*>(F, 0x1A0) = lines; at<void*>(F, 0x130) = made; at<void*>(F, 0xF8) = styles; at<float>(styles, 0xA8) = 1; at<float>(styles, 0xAC) = 0.5f;
            at<void*>(lines, 0x10) = made; at<void*>(lines, 0x20) = shown_; at<uint16_t>(lines, 0x28) = 4; at<uint32_t>(lines, 0x54) = 0x1234; linesReal = lines; for (int i = 0; i < 4; i++) made[i * 0xA8 + 0xA4] = 1; at<float>(made, 0) = 0.13f; at<float>(made, 4) = 0.91f; at<float>(made, 8) = 0.8f; at<uint32_t>(made, 0x70) = n; at<float>(made, 0x38) = total; at<uint32_t>(made, 0x74) = 7; at<uint32_t>(made, 0x84) = 9;
            auto ready = [&] { reinterpret_cast<void (*)(void*)>(G + 0x2267DB8 + at<int>(G, 0x2267DB4))(buffer); memcpy(shown_, made, sizeof made); }; auto draw = [&] { drawn.clear(); uint8_t was[sizeof shown_]; memcpy(was, shown_, sizeof was); reinterpret_cast<void (*)(void*, void*, void*, void*, float, bool)>(G + 0x226ABE0)(lines, (void*)1, (void*)2, (void*)3, 0.5f, true); CHECK(!memcmp(was, shown_, sizeof was)); };
            ready(); draw(); for (auto& d : drawn) printf("    from %u, %u points, before %u, after %u, colour %.2f %.2f %.2f, %d others\n", d.first, d.count, d.before, d.after, d.r, d.g, d.b, d.others);
            CHECK(drawn.size() == 4); if (drawn.size() == 4) { for (int i = 0; i < 4; i++) { const Drawn& d = drawn[i]; CHECK(std::abs(int(d.first) - int(corner[i])) <= 1 && d.first + d.count == (i < 3 ? drawn[i + 1].first + 2 : unsigned(n)) && d.before == (i ? 0u : 7u) && d.after == (i < 3 ? 0u : 9u) && d.others == (i < 3 ? 0 : 3) && !d.own); }
              CHECK(std::fabs(drawn[0].r - 1) < 0.01f && std::fabs(drawn[0].g - 0xD2 / 255.f) < 0.01f && std::fabs(drawn[0].b - 0x2E / 255.f) < 0.01f && std::fabs(drawn[0].edge - 0x2E / 510.f) < 0.01f && std::fabs(drawn[3].r - 0.13f) < 0.01f); }      // yellow, orange, red, the game's own
            at<float>(shown_, 0x38) += 5; draw(); CHECK(drawn.size() == 1 && drawn[0].own); at<float>(shown_, 0x38) = total;      // another line than the one we know
            draw(); CHECK(drawn.size() == 4); shown_[0xA4] = 0; draw(); CHECK(drawn.size() == 1); shown_[0xA4] = 1; flag = 1; at<uint32_t>(made, 0x70) = n - 1; ready(); draw(); CHECK(drawn.size() == 1); flag = 0; ready(); draw(); CHECK(drawn.size() == 4);
            if (argv[3][7] == 't') {
            { std::string t = original; size_t at_ = t.find("LineColours=1"); CHECK(at_ != t.npos); t[at_ + 12] = '0'; FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); draw(); CHECK(drawn.size() == 1 && drawn[0].own); f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); }      // live
            puts("    a dotted bit before the line: the game counts that from 0 again"); at<uint32_t>(made, 0x70) = n; at<uint32_t>(F, 0x48) = 6; at<uint32_t>(F, 0x4C) = n; at<float>(made, 0x38) = total + 9; ready(); draw(); CHECK(drawn.size() == 4 && drawn[0].before == 7 && drawn[3].after == 9);
            puts("    a stop on an icon of the map has the colour of its number too"); { at<uint32_t>(F, 0x48) = n + 20; at<uint32_t>(F, 0x4C) = 0; const uint32_t shop = poi(9, P[0]->x, P[0]->y); at<uint32_t>(icons + 9 * 0x150, 0xC8) = 0x1111; const uint32_t last = poi(8, P[1]->x, P[1]->y); uint32_t *paint = &at<uint32_t>(icons + 9 * 0x150, 0xF0), *paint2 = &at<uint32_t>(icons + 8 * 0x150, 0xF0); wpOn = false; offIcon(); ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(P[2]->x, P[2]->y); press(0, 0, shop); press(P[3]->x, P[3]->y); press(0, 0, last); CHECK(stopIcons() == 2 && wpNow == icons + 8 * 0x150); run(s, mid); ticks(600); CHECK(named("|Burger 'Shot'   Caf\xC3\xA9||"));
              ready(); draw(); CHECK(drawn.size() == 4 && std::fabs(drawn[1].r - 1) < 0.01f && std::fabs(drawn[1].g - 0x82 / 255.f) < 0.01f && std::fabs(drawn[1].b - 0x1A / 255.f) < 0.01f);
              puts("    or of the icon itself"); auto is = [&](size_t i, uint32_t c) { return i < drawn.size() && std::fabs(drawn[i].r - (c & 0xFF) / 255.f) < 0.01f && std::fabs(drawn[i].g - (c >> 8 & 0xFF) / 255.f) < 0.01f && std::fabs(drawn[i].b - (c >> 16 & 0xFF) / 255.f) < 0.01f; };
              auto usual = [&] { return is(0, 0xFF2ED2FF) && is(2, 0xFF3C3CF0); }; const std::string plainEnd = "\"colours\":\"FFD22E|FF821A|F03C3C|\"";
              paint[0] = 0xFF404040; paint[1] = 0xFF888888; paint2[0] = 0xFF111111; paint2[1] = 0xFF888888; ticks(600); draw(); CHECK(usual() && is(1, 0xFF1A82FF) && std::fabs(drawn[3].r - 0.13f) < 0.01f && listText.find(plainEnd) != listText.npos);      // grey: no colour to take
              paint[0] = 0xFF111111; paint[1] = 0xFFA674FF; paint2[1] = 0xFF77D777; at<uint32_t>(icons + 9 * 0x150, 0x100) = 0xB634C66C; at<uint32_t>(icons + 8 * 0x150, 0x100) = 0x6A1DF6AB; const std::string looks = "\"icons\":\"|B634C66C111111FF74A6||6A1DF6AB11111177D777\""; ticks(600); draw(); CHECK(usual() && is(1, 0xFFA674FF) && is(3, 0xFF77D777) && listText.find("\"colours\":\"FFD22E|FF74A6|F03C3C|77D777\"") != listText.npos); CHECK(listText.find(looks) != listText.npos);      // at once, without another route
              paint[0] = 0xFF64D4FF; paint[1] = 0xFF111111; ticks(600); draw(); CHECK(usual() && is(1, 0xFF64D4FF));      // a black icon: its drawing
              { std::string t = original; size_t at_ = t.find("IconColours=1"); CHECK(at_ != t.npos); t[at_ + 12] = '0'; FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); draw(); CHECK(usual() && is(1, 0xFF1A82FF) && std::fabs(drawn[3].r - 0.13f) < 0.01f && listText.find(plainEnd) != listText.npos); CHECK(listText.find("|B634C66C64D4FF"+0) == listText.npos && listText.find("|B634C66CFFD464111111||6A1DF6AB11111177D777\"") != listText.npos); f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); draw(); CHECK(is(1, 0xFF64D4FF)); }
              puts("    a title from the progress page"); { static uint8_t groups[4 * 0x490], root[0x40]; const uint32_t number = 0x2B | 3 << 7; for (int i = 0; i < 4; i++) memset(groups + i * 0x490, 0x80, 16); auto put = [&](int g, int k, uint32_t n, uint32_t title) { uint8_t* q = groups + g * 0x490; q[k] = n & 0x7F; at<uint32_t>(q, 16 + k * 0x48) = n; at<uint32_t>(q, 16 + k * 0x48 + 0x20) = title; };
                for (int k = 0; k < 16; k++) put(3, k, number + ((k + 1) << 9), 0x6666); put(0, 15, number, 0x8888);      // a full group, then the next: the first one again
                at<uint32_t>(icons + 8 * 0x150, 0xC8) = number; at<void*>(G, 0x9E24E78) = (void*)0x10; ticks(2600); CHECK(named("|Burger 'Shot'   Caf\xC3\xA9||")); at<void*>(G, 0x9E24E78) = root; ticks(2600); CHECK(named("|Burger 'Shot'   Caf\xC3\xA9||"));      // nothing there
                at<uint32_t>(root, 0x10) = 4; at<void*>(root, 0x18) = groups; ticks(2600); CHECK(named("|Burger 'Shot'   Caf\xC3\xA9||Swamp Meditation")); at<void*>(G, 0x9E24E78) = nullptr; } }
              puts("    arrived: the game takes the waypoint away, the end keeps its name, icon and colour as long as it is listed"); { wpOn = false; offIcon(); wpShow(); for (int i = 0; i < 4; i++) { ticks(200); CHECK(named("|Burger 'Shot'   Caf\xC3\xA9||Swamp Meditation") && listText.find("6A1DF6AB11111177D777\"") != listText.npos && listText.find("|77D777\"") != listText.npos); } wpNow = icons + 8 * 0x150; wpOn = picked = true; wpShow(); ticks(100); }
              wipe(); offIcon(); ticks(600); CHECK(!stopIcons());
            } else {
            puts("    thicker on the open map only"); { auto set_ = [&](const char* from, const char* to) { std::string t = slurp(ini); const size_t p = t.find(from); CHECK(p != t.npos); if (p != t.npos) t.replace(p, strlen(from), to); FILE* f = fopen(ini.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); ticks(1500); };
              for (int i = 0; i < 4; i++) at<float>(made, i * 0xA8 + 0x30) = 3.5f; auto all = [&](float h) { bool ok = !drawn.empty(); for (const Drawn& d : drawn) ok &= std::fabs(d.half - h) < 0.01f && d.half2 == 3.5f; return ok; };
              ready(); draw(); CHECK(drawn.size() == 4 && all(3.5f)); set_("MapLineWidth=0", "MapLineWidth=2"); draw(); CHECK(drawn.size() == 4 && all(3.5f)); mapFrames(100); draw(); CHECK(drawn.size() == 4 && all(8.75f)); CHECK(at<float>(shown_, 0x30) == 3.5f);      // the game's own stays
              set_("MapLineOutline=0", "MapLineOutline=2"); draw(); CHECK(drawn.size() == 4); mapFrames(100); draw(); CHECK(drawn.size() == 5); if (drawn.size() == 5) { const Drawn& d = drawn[4]; CHECK(!d.own && !d.others && !d.first && d.count == at<uint32_t>(made, 0x70) && std::fabs(d.half - (8.75f * 1.1f + 2)) < 0.01f && d.half2 == 3.5f && d.r < 0.1f && d.g < 0.1f && d.b < 0.1f); drawn.pop_back(); CHECK(all(8.75f) && drawn[3].others == 3); } CHECK(at<float>(shown_, 0x30) == 3.5f && at<float>(shown_, 0) != 0.05f); set_("MapLineOutline=2", "MapLineOutline=0");      // last, as the game keeps what was drawn first
              set_("LineColours=1", "LineColours=0"); draw(); CHECK(drawn.size() == 1 && drawn[0].own); mapFrames(100); draw(); CHECK(drawn.size() == 1 && !drawn[0].own && all(8.75f) && !drawn[0].first && drawn[0].count == at<uint32_t>(made, 0x70) && drawn[0].before == 7 && drawn[0].after == 9 && drawn[0].others == 3 && std::fabs(drawn[0].r - 0.13f) < 0.01f);
              flag = 1; at<uint32_t>(made, 0x70) = n - 5; ready(); mapFrames(100); draw(); CHECK(drawn.size() == 1 && drawn[0].own && all(3.5f)); flag = 0; at<uint32_t>(made, 0x70) = n;      // the route of a mission
              FILE* f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); ticks(1500); ready(); draw(); CHECK(drawn.size() == 4 && all(3.5f)); }
            at<uint32_t>(made, 0x70) = 0; at<uint32_t>(F, 0x48) = 0; ready(); draw(); CHECK(drawn.size() == 1); at<uint32_t>(F, 0x48) = n; wipe(); ticks(600); CHECK(!stopIcons()); offIcon(); at<uint32_t>(made, 0x70) = n - 2; ready(); draw(); CHECK(drawn.size() == 1);
            puts("    one place only: the line has the colour of its icon"); { const uint32_t shop = poi(8, P[1]->x, P[1]->y); uint32_t* paint = &at<uint32_t>(icons + 8 * 0x150, 0xF0); paint[0] = 0xFF111111; paint[1] = 0xFF77D777; wpOn = false; offIcon(); ticks(2500); press(0, 0, shop); CHECK(wpOn && !stopIcons()); mapFrames(200);
              auto green = [&] { return drawn.size() == 1 && std::fabs(drawn[0].r - 0x77 / 255.f) < 0.01f && std::fabs(drawn[0].g - 0xD7 / 255.f) < 0.01f && std::fabs(drawn[0].b - 0x77 / 255.f) < 0.01f; }; auto plain_ = [&] { return drawn.size() == 1 && std::fabs(drawn[0].r - 0.13f) < 0.01f; };
              ready(); draw(); CHECK(green() && !drawn[0].first && drawn[0].count == unsigned(n - 2) && drawn[0].before == 7 && drawn[0].after == 9 && drawn[0].others == 3); ticks(600); draw(); CHECK(green());      // on the open map, and while driving
              flag = 1; at<uint32_t>(made, 0x70) = n - 3; ready(); draw(); CHECK(plain_()); flag = 0; ready(); draw(); CHECK(green()); wipe(); offIcon(); press(B.x, B.y); mapFrames(200); ready(); draw(); CHECK(plain_()); wipe(); ticks(600); } } }      // not in a mission; a place without an icon has the game's colour
          } else if (argv[3][7] == 'e') {
          puts("  close by the end on the way to a stop: it stays the end"); { auto to = [&](float x, float y) { me[0] = x; me[1] = y; ticks(600); }; mouse = {0, 0}; const uint32_t from = id[4][N - 1], k = add(J[from].x + 200, J[from].y), away = add(J[from].x + 600, J[from].y), e = add(J[k].x, J[k].y + 30); road(from, k); road(k, away); road1(k, e); publish();
            const float X = J[away].x - 20, Y = J[away].y; shiftDown = true; ticks(600); wpOn = false; ticks(2500); memcpy(me, &J[s], 12); ticks(600); press(X, Y); press(J[e].x, J[e].y); CHECK(stopIcons() == 1); o = run(s, e); CHECK(o.found && o.path.back() == e && passes(o, X, Y)); ticks(600);
            to(J[k].x - 150, Y); ticks(600); to(J[k].x, Y); ticks(2500); CHECK(stopIcons() == 1 && std::hypot(wp[0] - J[e].x, wp[1] - J[e].y) < 1);      // 30 m from the end, with the stop to go
            to(J[k].x + 200, Y); ticks(600); CHECK(stopIcons() == 1 && wpOn); to(X, Y); ticks(1500); CHECK(!stopIcons() && wpOn && std::hypot(wp[0] - J[e].x, wp[1] - J[e].y) < 1);
            wpOn = false; ticks(2500); memcpy(wp, &J[g], 12); memcpy(me, &J[s], 12); wpOn = true; ticks(600); }
          puts("  a route with more road points than the game has room for"); { std::vector<uint32_t> k; const float x0 = J[id[4][N - 1]].x + 3000, y0 = 3000; auto wave = [](float x) { return 60 * std::sin(x / 700); };      // 12 km there, a stop, and back over another road: 10 m between the points
            for (int side = 0; side < 2; side++) for (int i = 0; i <= 8; i++) { const float x = side ? 12000 - i * 1500.f : i * 1500.f; k.push_back(add(x0 + x, y0 + side * 900 + wave(x))); }
            for (size_t i = 0; i + 1 < k.size(); i++) { road1(k[i], k[i + 1]); Bend b{k[i], k[i + 1], {}}; const Junction p = J[k[i]], q = J[k[i + 1]]; const int n = int(std::hypot(q.x - p.x, q.y - p.y) / 7); for (int j = 1; j < n; j++) { const float x = p.x + (q.x - p.x) * j / n; b.points.push_back({x, i == 8 ? p.y + (q.y - p.y) * j / n : (i > 8 ? 900 : 0) + y0 + wave(x - x0)}); } bends.push_back(b); }
            const uint32_t spur = add(J[k[4]].x, J[k[4]].y - 200); road1(k[4], spur); const bool was = bendsLoaded; bendsLoaded = true; publish(); size_t points = k.size(); for (const Bend& b : bends) points += b.points.size();
            const Junction &from = J[k[0]], &stop = J[k[8]], &end = J[k[17]]; shiftDown = true; wpOn = false; ticks(2500); memcpy(me, &from, 12); ticks(600); press(stop.x, stop.y); press(end.x, end.y); CHECK(stopIcons() == 1); o = run(k[0], k[17]);
            auto at_ = [&](uint32_t i) { return Dir{at<float>(&nodes[i * 0x34], 0), at<float>(&nodes[i * 0x34], 4)}; };
            printf("    %zu points in all, the game gets %zu, ends at %u (%u)\n", points, o.path.size(), o.path.back(), k[17]); CHECK(points > 3000 && o.found && o.path.size() <= 2560 && o.path.size() > 2000 && o.path.back() == k[17]);
            for (uint32_t j : k) CHECK(std::count(o.path.begin(), o.path.end(), j) == 1);                                                      // every junction is still there
            size_t w = 0; float worst = 0, gap = 0; for (const Bend& b : bends) if (b.a >= k[0]) for (auto& q : b.points) { float d = 1e9f; for (size_t i = w; i + 1 < o.path.size() && i < w + 60; i++) { const Dir a = at_(o.path[i]), c = at_(o.path[i + 1]); const float vx = c.x - a.x, vy = c.y - a.y, l = vx * vx + vy * vy; float t = l > 0 ? ((q.first - a.x) * vx + (q.second - a.y) * vy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; const float e_ = std::hypot(q.first - a.x - t * vx, q.second - a.y - t * vy); if (e_ < d) { d = e_; if (e_ < 0.01f) w = i; } } worst = std::fmax(worst, d); }
            for (size_t i = 0; i + 1 < o.path.size(); i++) { const Dir a = at_(o.path[i]), c = at_(o.path[i + 1]); gap = std::fmax(gap, std::hypot(c.x - a.x, c.y - a.y)); } printf("    at most %.2f m beside the road, %.0f m between two points\n", worst, gap); CHECK(worst < 1.1f && gap > 20 && gap < 81);
            wpOn = false; ticks(2500); const Out own = run(k[0], k[17]); CHECK(own.path.size() == 2560 || own.path.back() == k[17]);      // the game's own routes are left alone
            bendsLoaded = was; publish(); memcpy(wp, &J[g], 12); memcpy(me, &J[s], 12); wpOn = true; ticks(3000); }
          } else if (argv[3][7] == 'a') {
          puts("  deleting, moving, missions"); shiftDown = true; start(); press(gx, gy); run(s, g); wipe(); CHECK(!wpOn && !stopIcons()); ticks(500);
          start(); press(gx, gy); shiftDown = false; mapFrames(100); CHECK(stopIcons() == 1); Sleep(400); press(B.x, B.y); CHECK(!stopIcons() && wpOn && wp[0] == B.x);                                                                      // an ordinary click: a new route
          shiftDown = true; start(); press(gx, gy); wpOn = false; ticks(900); CHECK(stopIcons() == 1); ticks(1500); CHECK(!stopIcons());                                              // taken away by the game
          start(); press(gx, gy); wp[0] += 400; memcpy(at<uint8_t*>(G, 0x74FC268) + 0x14, wp, 8); ticks(2500); CHECK(!stopIcons()); wp[0] = gx;                                                            // moved by a script
          start(); flag = 1; press(gx, gy); CHECK(!stopIcons() && wp[0] == gx); flag = 0;
          start(); noGround = true; press(gx, gy); CHECK(stopIcons() == 1); shiftDown = true;                                                                                         // Shift counts when the button goes down
          start(); press(gx, gy); taken[(stopNear(A.x, A.y) >> 8)] = 7; ticks(600); run(s, g); press(gx + 1000, gy); CHECK(stopIcons() == 1); start();                                   // the game took the icon
          } else if (argv[3][7] == 'b') {
          puts("  stops on icons of the map"); shiftDown = true; const uint32_t P = poi(9, A.x, A.y), Q = poi(8, gx, gy); uint8_t *p = icons + 9 * 0x150, *q = icons + 8 * 0x150;
          auto both = [&] { wpOn = false; offIcon(); ticks(2500); memcpy(me, &J[s], 12); ticks(600); shiftDown = false; Sleep(400); press(0, 0, P); shiftDown = true; CHECK(wpNow == p && ringed(p)); press(0, 0, Q); CHECK(wpNow == q && ringed(q) && ringed(p) && !stopIcons()); Out z = run(s, g); CHECK(passes(z, A.x, A.y)); ticks(600); };
          auto whole = [&] { return !p[0x14A] && !q[0x14A] && iconBy(P) && iconBy(Q); };
          at<uint32_t>(p, 0x100) = 0x1111; at<uint32_t>(p, 0xC8) = 0x2222; at<uint32_t>(q, 0xC8) = 0x3333; both(); CHECK(named("|")); at<uint32_t>(p, 0xC8) = 0x4444; ticks(2600); CHECK(named("Dre'Quan|"));
          { puts("    the title of the game's box"); static uint8_t groups[4 * 0x110], record[0xE0], shop[0xE0]; const uint32_t n1 = 0x5555 | 3 << 7, n2 = 0x3333; for (int i = 0; i < 4; i++) memset(groups + i * 0x110, 0x80, 16);
            auto put = [&](int g, int k, uint32_t n, void* r) { groups[g * 0x110 + k] = n & 0x7F; at<uint32_t>(groups, g * 0x110 + 16 + k * 16) = n; at<void*>(groups, g * 0x110 + 24 + k * 16) = r; };
            for (int k = 0; k < 16; k++) put(3, k, n1 + ((k + 1) << 9), (void*)0x10); put(0, 5, n1, record); at<uint32_t>(record, 0x18) = 0x6666; put((n2 >> 7) & 3, 9, n2, shop); at<uint32_t>(shop, 0x18) = 0x7777;      // the first is one group further on, past a full one; the second has a title without a text
            at<uint32_t>(G, 0xA922C18) = 4; at<void*>(G, 0xA922C20) = groups; at<uint32_t>(p, 0xC8) = n1; both(); CHECK(named("Dre'Quan|"));      // a name once found stays
            at<uint32_t>(q, 0xC8) = n1; ticks(2600); CHECK(named("Dre'Quan|The Unknown Stuntman")); at<void*>(G, 0xA922C20) = (void*)0x10; ticks(2600); CHECK(named("Dre'Quan|The Unknown Stuntman")); } CHECK(onMinimap(P) && !onMinimap(Q)); ring(p, false); ticks(1000); CHECK(ringed(p)); ticks(2500); CHECK(ringed(p) && ringed(q) && whole());                           // also when the game takes its ring off later
          dropped = 0; keyDown = true; ticks(200); keyDown = false; ticks(1500); run(s, g); CHECK(dropped == 1 && wpOn && wpNow == q && ringed(q) && ringed(p)); keyDown = true; ticks(200); keyDown = false; ticks(1500); o = run(s, g); CHECK(passes(o, A.x, A.y) && wpNow == q && ringed(q));      // redrawn: the end keeps its ring
          mapSets = 0; press(0, 0, P); CHECK(!ringed(p) && whole() && onMinimap(P)); mapFrames(800); CHECK(mapSets == 1 && wpNow == q && ringed(q)); o = run(s, g); CHECK(o.path == b.path); press(0, 0, Q); CHECK(!wpOn); mapFrames(200); CHECK(!ringed(q) && whole());      // a stop removed, then the route
          both(); auto at2 = [&](float x, float y) { memcpy(me, &J[s], 12); ticks(300); me[0] = x; me[1] = y; ticks(600); };
          at2(gx, gy); ticks(1500); CHECK(wpOn && wpNow == p && ringed(p) && !ringed(q) && whole() && onMinimap(P) && onMinimap(Q)); ticks(2000); at2(A.x, A.y); wpOn = false; offIcon(); wpShow(); ticks(3000); CHECK(!wpOn && !ringed(p) && !ringed(q) && whole());      // the end first, then the stop
          both(); at2(A.x, A.y); ticks(300); CHECK(!ringed(p) && ringed(q) && whole() && onMinimap(P) && onMinimap(Q)); shiftDown = false; Sleep(400); press(B.x, B.y); ticks(600); CHECK(wpNow == wpIcon && !ringed(q) && whole());      // passed; an ordinary click
          both(); dropped = 0; taken[9] = 7; ticks(900); CHECK(stopIcons() == 1 && stopNear(A.x, A.y) && ringed(q)); ticks(3000); CHECK(!dropped && stopIcons() == 1); o = run(s, g); CHECK(passes(o, A.x, A.y)); press(0, 0, Q); CHECK(wpOn && !stopIcons() && std::hypot(wp[0] - A.x, wp[1] - A.y) < 1); wipe(); offIcon();      // the game took the icon away
          } else if (argv[3][7] == '8') {
          puts("  every click, too many, and off the road"); shiftDown = false; Sleep(400);
          { FILE* f = fopen(ini.c_str(), "wb"); fputs("HoldStopKey=0\r\n", f); fclose(f); } start(); press(gx, gy); CHECK(stopIcons() == 1); { FILE* f = fopen(ini.c_str(), "wb"); fwrite(original.data(), 1, original.size(), f); fclose(f); }
          shiftDown = true; start(); for (int k = 0; k < 4; k++) press(k % 2 ? A.x : B.x, k % 2 ? A.y : B.y); press(gx, gy); CHECK(stopIcons() == 5); o = run(s, g); CHECK(passes(o, A.x, A.y) && passes(o, B.x, B.y));      // to and fro: roads used three times
          dropped = 0; ticks(2500); CHECK(!dropped); go(A.x, A.y); ticks(2500); CHECK(stopIcons() == 4 && !dropped); o = run(s, g); CHECK(passes(o, A.x, A.y) && passes(o, B.x, B.y));                        // one passed: the line holds the others already
          start(); press(90000, 90000); press(gx, gy); CHECK(stopIcons() == 2); ticks(600); CHECK(offMinimap() == 0 && colourAt(stopNear(90000, 90000)) == 0xFF1A82FF); press(0, 0, stopNear(A.x, A.y)); ticks(700); CHECK(colourAt(stopNear(90000, 90000)) == 0xFF2ED2FF); start(); press(90000, 90000); press(gx, gy); CHECK(stopIcons() == 2);      // all on the minimap; one removed: the later ones move up
          o = run(s, g); CHECK(passes(o, A.x, A.y));
          wipe(); CHECK(!stopIcons()); }
          else if (argv[3][7] == '9') { shiftDown = true;
          puts("  driven in another order"); { auto at2 = [&](float x, float y) { memcpy(me, &J[s], 12); ticks(300); me[0] = x; me[1] = y; ticks(600); };
          start(); press(B.x, B.y); press(gx, gy); run(s, g); ticks(600); dropped = 0; at2(B.x, B.y); CHECK(stopIcons() == 1 && stopNear(A.x, A.y)); CHECK(onMinimap(stopNear(A.x, A.y))); ticks(1500); CHECK(dropped == 1); o = run(s, g); CHECK(passes(o, A.x, A.y) && !passes(o, B.x, B.y)); ticks(1200);      // the second one first
          dropped = placed = 0; at2(gx, gy); ticks(1500); CHECK(wpOn && placed == 1 && dropped == 1 && !stopIcons() && std::hypot(wp[0] - A.x, wp[1] - A.y) < 1 && onMinimap(wpHandle)); ticks(3000); CHECK(wpOn && placed == 1);      // then the end: on to the first
          at2(A.x, A.y); wpOn = false; ticks(3000); CHECK(!wpOn && placed == 1);                                                                  // and there it is over
          start(); press(B.x, B.y); press(gx, gy); run(s, g); ticks(600); placed = 0; dropped = 0; memcpy(me, &J[s], 12); ticks(300); me[0] = gx; me[1] = gy; wpOn = false; ticks(2100); CHECK(!dropped && wpOn && placed == 1 && stopIcons() == 1 && stopNear(A.x, A.y) && std::hypot(wp[0] - B.x, wp[1] - B.y) < 1); ticks(3000); CHECK(stopIcons() == 1);      // the end before both: their order stays
          start(); press(gx, gy); run(s, g); ticks(600); placed = dropped = 0; flag = 1; at2(gx, gy); CHECK(!dropped); wpOn = false; ticks(3000); CHECK(!wpOn && !placed && !stopIcons()); flag = 0; ticks(4000);      // not in a mission
          start(); press(gx, gy); run(s, g); ticks(600); wipe(); me[0] = gx; me[1] = gy; placed = 0; ticks(2500); CHECK(!wpOn && !placed && !stopIcons());
          wpOn = false; ticks(1000); press(A.x, A.y); press(gx, gy); run(s, g); dropped = 0; ticks(3000); CHECK(!dropped && wpOn && stopIcons() == 1); me[0] = A.x; me[1] = A.y; ticks(900); CHECK(!stopIcons() && wpOn && !dropped); } }      // a round trip: the end is where you start
          shiftDown = false; memcpy(wp, &J[g], 12); wpOn = true; memcpy(me, &J[s], 12); ticks(1000);
          if (argv[3][7] == '8') { puts("  a dead end twice: its road four times, that does not fit"); wipe(); shiftDown = true; ticks(2500); const uint32_t from = id[6][N - 1], end = add(J[from].x + 480, J[from].y); uint32_t last = from; for (int k = 1; k < 6; k++) { const uint32_t next = k == 5 ? end : add(J[from].x + 96 * k, J[from].y); road(last, next); last = next; } publish(); const float ex = J[end].x, ey = J[end].y;
            start(); press(ex, ey); press(B.x, B.y); press(ex, ey); press(gx, gy); CHECK(stopIcons() == 4); o = run(s, g); int times = 0; for (uint32_t p : o.path) times += p == end; CHECK(o.found && passes(o, A.x, A.y) && times == 1 && o.path.back() == g); dropped = 0;
            ticks(2500); CHECK(!dropped); go(A.x, A.y); ticks(2500); CHECK(stopIcons() == 3 && dropped >= 1); o = run(s, g); go(ex, ey); ticks(2500); CHECK(stopIcons() == 2); o = run(end, g); times = 0; for (size_t k = 1; k < o.path.size(); k++) times += o.path[k] == end; CHECK(o.found && passes(o, B.x, B.y) && times == 1); wipe(); ticks(2500); CHECK(!stopIcons()); wpOn = false; memcpy(wp, &J[g], 12); memcpy(me, &J[s], 12); wpOn = true; ticks(600); }      // the rest follows on the way
          } else if (argv[3][7] == '5') {
          puts("  the route follows the markers on the open map"); wpOn = true; memcpy(me, &J[s], 12); ticks(3000); run(s, g); mapSets = dropped = 0; mapFrames(600); CHECK(mapSets == 0);
          icon(3, A.x, A.y); mapFrames(200); CHECK(mapSets == 0); mapFrames(500); CHECK(mapSets == 1 && !memcmp(mapSetAt, wp, 12)); o = run(s, g); CHECK(passes(o, A.x, A.y)); mapFrames(800); CHECK(mapSets == 1);
          noIcon(3); mapFrames(800); CHECK(mapSets == 2); o = run(s, g); CHECK(o.path == b.path); mapFrames(800); CHECK(mapSets == 2); ticks(3000); CHECK(!dropped);          // closing the map draws nothing again
          flag = 1; icon(3, A.x, A.y); mapFrames(800); CHECK(mapSets == 2); flag = 0; mapFrames(800); CHECK(mapSets == 3); run(s, g); deleteOnMap(); cleanIcons(); mapFrames(800); CHECK(mapSets == 3 && listed() == 0); ticks(3000);
          icon(3, A.x, A.y); mapFrames(800); CHECK(mapSets == 3); noIcon(3); wpOn = true; ticks(3000); run(s, g);                                  // no route: nothing to draw
          puts("  a marker placed on the way starts a new drive in the data"); DeleteFileA(csv.c_str());
          { Out q = begin(); drive(q, 0.2f, 300); icon(3, A.x, A.y); ticks(2500); q = run(s, g); ticks(500); CHECK(lines() == 2 && last().find(",rerouted,mod,") != std::string::npos); float x = J[g].x, y = J[g].y;
            for (int k = 0; k < 400 && std::hypot(me[0] - x, me[1] - y) > 10; k++) { float d = std::hypot(me[0] - x, me[1] - y), m = std::fmin(15, d); me[0] += (x - me[0]) * m / d; me[1] += (y - me[1]) * m / d; ticks(50); } ticks(500);
            printf("  %s\n", last().c_str()); CHECK(lines() == 3 && last().find(",arrived,detour,") != std::string::npos); wpOn = false; ticks(2500); noIcon(3); wpOn = true; memcpy(me, &J[s], 12); ticks(1000); DeleteFileA(csv.c_str()); }
          } else {
          icon(3, A.x, A.y); ticks(3000); o = run(s, g); dropped = 5; CHECK(passes(o, A.x, A.y)); me[0] = A.x - 60; me[1] = A.y; ticks(600); o = run(s, g); CHECK(passes(o, A.x, A.y)); me[0] = A.x; ticks(600); o = run(s, g); CHECK(o.path == b.path); noIcon(3); ticks(2500); CHECK(dropped == 5);          // visited: no longer needed
          memcpy(me, &J[s], 12); ticks(600); icon(3, A.x, A.y); ticks(3000); CHECK(dropped == 6); o = run(s, g); CHECK(passes(o, A.x, A.y)); me[0] = A.x - 90; me[1] = A.y; ticks(600); noIcon(3); ticks(2500); CHECK(dropped == 6);                            // the game takes it away near by
          memcpy(me, &J[s], 12); ticks(600); sends = 0; icon(3, 90000, 90000); ticks(3000); CHECK(dropped == 7); o = run(s, g); CHECK(o.path == b.path); ticks(600); CHECK(sends == 1 && sent.find("too far out of the way") != sent.npos); ticks(2500); CHECK(dropped == 7);
          icon(3, J[id[0][0]].x - 900, J[id[0][0]].y); ticks(3000); o = run(s, g); CHECK(o.path == b.path); ticks(600); CHECK(sent.find("not near a road") != sent.npos);
          noIcon(3); ticks(3000); run(s, g); wpOn = false; dropped = 0; icon(3, A.x, A.y); ticks(3000); CHECK(!dropped && !wpOn); noIcon(3); wpOn = true; ticks(3000); run(s, g); ticks(1000);                                                   // no waypoint: a marker does nothing
          at<uint32_t>(pool, 8) = 0x140; icon(3, A.x, A.y); o = run(s, g); CHECK(o.path == b.path); at<uint32_t>(pool, 8) = 0x150; noIcon(3); ticks(3000); run(s, g); ticks(1000); }
          for (int i = 3; i < 8; i++) noIcon(i);
          if (!strcmp(argv[3], "detours")) {           // a marker in a dead end: in, turn round, and out again
              uint32_t from = id[6][N - 1], end = add(J[from].x + 200, J[from].y), end2 = add(J[id[N - 1][5]].x, J[id[N - 1][5]].y + 150); road(from, end); road(id[N - 1][5], end2); publish(); memcpy(me, &J[s], 12);
              o = run(s, g); CHECK(!passes(o, J[end].x, J[end].y)); icon(3, J[end].x, J[end].y); o = run(s, g); show("dead end", o); sound(o); CHECK(passes(o, J[end].x, J[end].y)); int times = 0; for (uint32_t p : o.path) times += p == from; CHECK(times == 2);
              icon(4, J[end2].x, J[end2].y); o = run(s, g); show("two dead ends", o); sound(o); CHECK(passes(o, J[end].x, J[end].y) && passes(o, J[end2].x, J[end2].y)); noIcon(3); noIcon(4); }
          }                                                              // another game version
    }
    if (argc == 4 && !detours) {              // a 4th argument skips this part: run it without in parallel
    puts("F11 and its popup"); nativeFails = false; memcpy(wp, &J[g], 12); wpOn = true; run(s, g); ticks(300);
    auto f11 = [&](bool route) { sends = 0; sent.clear(); keyDown = true; ticks(200); keyDown = false; ticks(100); if (route) { CHECK(sends == 0); run(s, g); } ticks(1200); CHECK(sends == 1); };
    f11(true); CHECK(sent.find("OFF") != sent.npos && sent.find("\"c1\":24.0") != sent.npos && sent.find("\"c0\":5.4") != sent.npos); same_("F11: the game's route", true);
    f11(true); CHECK(sent.find("ON") != sent.npos && sent.find("\"c1\":5.4") != sent.npos && sent.find("\"c0\":24.0") != sent.npos); same_("F11 again: fewer corners", false);
    flag = 1; f11(false); CHECK(sent.find("mission") != sent.npos); f11(false); flag = 0;
    wpOn = false; f11(false); CHECK(sent.find("no waypoint") != sent.npos); f11(false); wpOn = true;
    { sends = 0; keyDown = true; ticks(100); keyDown = false; ticks(9000); CHECK(sends == 1 && sent.find("not drawn") != sent.npos); f11(true); CHECK(sent.find("ON") != sent.npos); }   // the game draws nothing
    }
    nativeFails = false;
    if (argc > 3 && !detours) {
        puts("settings page"); HMODULE menu = LoadLibraryA(argv[3]); CHECK(menu); if (!menu) return 1; ticks(1200);
        Row* rows = reinterpret_cast<Row*>(GetProcAddress(menu, "fake_rows")); int* pages = reinterpret_cast<int*>(GetProcAddress(menu, "fake_pages"));
        if (rows) { CHECK(*reinterpret_cast<int*>(GetProcAddress(menu, "fake_headings")) == 11); CHECK(*reinterpret_cast<int*>(GetProcAddress(menu, "fake_long")) == 0); }
        if (rows) {
            CHECK(*pages == 1); for (int i = 0; i < 18; i++) if (rows[i].used) printf("  row: %-26s %c value %g, %g to %g, step %g\n", rows[i].label, rows[i].kind, rows[i].v, rows[i].lo, rows[i].hi, rows[i].step);
            Row &on = rows[0], &bind = rows[1], &style = rows[2], &shiftRow = rows[3], &stopBind = rows[4], &listRow = rows[5], &miniRow = rows[6], &mapRow = rows[7], &keepRow = rows[8], &lineRow = rows[9], &tintRow = rows[10], &widthRow = rows[11], &outlineRow = rows[12], &arrowRow = rows[13], &glowRow = rows[14], &viewRow = rows[15], &pinRow = rows[16], &viaRow = rows[17], &tidyRow = rows[18], &heatRow = rows[19], &corner = rows[20], &highway = rows[21], &detour = rows[22], &straight = rows[23], &devRow = rows[24], &reset = rows[25]; CHECK(outlineRow.kind == 'l' && !strcmp(outlineRow.label, "Outline around the line on the map")); CHECK(devRow.kind == 't' && !strcmp(devRow.label, "Dev mode")); CHECK(widthRow.kind == 'l' && widthRow.v == 0 && !strcmp(widthRow.label, "Line thickness on the map")); CHECK(pinRow.kind == 'l' && pinRow.v == 0 && !strcmp(pinRow.label, "Size of the stop markers")); CHECK(glowRow.kind == 'l' && glowRow.v == 1 && !strcmp(glowRow.label, "Glow on the road")); CHECK(viewRow.kind == 't' && viewRow.v == 1 && !strcmp(viewRow.label, "Stop markers while you play")); CHECK(heatRow.kind == 't' && heatRow.v == 1 && !strcmp(heatRow.label, "Avoid red wanted areas")); CHECK(arrowRow.kind == 'l' && arrowRow.v == 1 && !strcmp(arrowRow.label, "Route on the road")); CHECK(keepRow.kind == 't' && keepRow.v == 0 && !strcmp(keepRow.label, "Shortest route keeps the end") && lineRow.kind == 't' && lineRow.v == 1 && !strcmp(lineRow.label, "Route line in the stop colours")); CHECK(tintRow.kind == 't' && tintRow.v == 1 && !strcmp(tintRow.label, "Line in the colours of the icons")); CHECK(mapRow.kind == 't' && mapRow.v == 1 && !strcmp(mapRow.label, "Stop list on the open map")); CHECK(miniRow.kind == 't' && miniRow.v == 1 && !strcmp(miniRow.label, "All stops on the minimap")); CHECK(listRow.kind == 'l' && listRow.v == 1 && !strcmp(listRow.label, "Stop list on screen")); CHECK(shiftRow.kind == 't' && shiftRow.v == 1 && !strcmp(shiftRow.label, "Hold a key to add a stop")); CHECK(tidyRow.kind == 't' && tidyRow.v == 1 && !strcmp(tidyRow.label, "Remove markers after use")); CHECK(viaRow.kind == 't' && viaRow.v == 0 && style.kind == 'l' && style.v == 0 && !strcmp(reset.label, "Restore defaults")); CHECK(on.v == 1 && corner.v == 1250 && highway.v == 2 && detour.v == 2.5f);
            auto press = [](Row& r, float v) { r.v = v; if (r.kind == 'a') ((void (*)(void*))r.cb)(r.user); else if (r.kind == 'f') ((void (*)(void*, float))r.cb)(r.user, v); else ((void (*)(void*, int))r.cb)(r.user, int(v)); };
            press(outlineRow, 1); ticks(700); CHECK(slurp(ini).find("MapLineOutline=1") != std::string::npos); press(outlineRow, 0); ticks(700); CHECK(slurp(ini).find("MapLineOutline=0") != std::string::npos);
            press(on, 0); same_("switched off in the menu", true); press(on, 1); same_("switched on again", false);
            { press(straight, 1); Out o = run(s, g); show("limit: straight line", o); float line = std::hypot(J[s].x - J[g].x, J[s].y - J[g].y); printf("  straight %.0f m\n", line); CHECK(o.length <= std::fmax(a.length * 1.1f, line) + 220 && corners(o) < corners(a)); press(straight, 1.6f); }
            puts("  switching redraws the current route");
            auto texts = reinterpret_cast<char (*)[130]>(GetProcAddress(menu, "fake_text")); auto look = [&](const char* n) { ticks(100); printf("  %s\n    On the map now: %s\n    GPS Tools:  %s\n    Game's route:   %s\n", n, texts[0], texts[1], texts[2]); };
            memcpy(wp, &J[g], 12); run(s, g); ticks(2500); dropped = placed = 0;
            auto flip = [&](float v, int d, int p) { dropped = placed = 0; press(on, v); ticks(3500); bool ok = dropped == d && placed == p && wpOn && (!p || (!memcmp(placedAt, &J[g], 8))); if (!ok) printf("    dropped %d placed %d on %d\n", dropped, placed, wpOn); CHECK(ok); };
            const bool keys = argc > 4 && argv[4][0] == 'k';           // "keys" or "menu": half of the menu tests each
            if (!keys) {
            flip(0, 1, 1); { Out o = run(s, g); CHECK(o.path == a.path); } look("off"); CHECK(!strcmp(texts[0], "Game's route") && strstr(texts[1], "corners") && strcmp(texts[1], texts[2]));
            flip(1, 1, 1); { Out o = run(s, g); CHECK(o.path == b.path); } look("on"); CHECK(!strcmp(texts[0], "GPS Tools"));
            setFails = 2; flip(0, 1, 3); flip(1, 1, 1);                             // the game ignores the first attempts
            flag = 1; flip(0, 0, 0); flip(1, 0, 0); run(s, g); look("mission"); CHECK(strstr(texts[1], "mission")); flag = 0; run(s, g);     // never touched in a mission
            wp[0] += 5000; flip(0, 0, 0); flip(1, 0, 0); wp[0] -= 5000;               // not where the route ends
            wpOn = false; press(on, 0); ticks(1500); press(on, 1); ticks(1500); CHECK(!wpOn && placed == 0); wpOn = true;   // no waypoint
            { dropped = placed = 0; press(on, 0); ticks(100); press(on, 1); ticks(3500); CHECK(wpOn && dropped == placed && placed >= 1); Out o = run(s, g); CHECK(o.path == b.path); }   // quickly there and back
            } else {
            puts("  detour switch"); { press(viaRow, 1); ticks(2500); run(s, g); dropped = 0; icon(3, J[id[N - 1][0]].x, J[id[N - 1][0]].y); ticks(2500); CHECK(dropped == 1); Out d = run(s, g); CHECK(d.path != b.path); look("a marker"); CHECK(!strcmp(texts[0], "GPS Tools, detour via 1 marker"));
                dropped = 0; press(shiftRow, 0); ticks(700); CHECK(slurp(ini).find("HoldStopKey=0") != std::string::npos); press(shiftRow, 1); press(listRow, 2); ticks(700); CHECK(slurp(ini).find("StopList=2") != std::string::npos); press(listRow, 1); press(miniRow, 0); ticks(700); CHECK(slurp(ini).find("MinimapStops=0") != std::string::npos); press(miniRow, 1); press(mapRow, 0); ticks(700); CHECK(slurp(ini).find("MapList=0") != std::string::npos); press(mapRow, 1); press(arrowRow, 4); press(glowRow, 3); press(pinRow, 2); press(widthRow, 3); ticks(700); CHECK(slurp(ini).find("MapLineWidth=3") != std::string::npos); press(widthRow, 0); CHECK(slurp(ini).find("MarkerSize=2") != std::string::npos); press(pinRow, 0); CHECK(slurp(ini).find("RoadArrows=4") != std::string::npos && slurp(ini).find("RoadGlow=3") != std::string::npos); press(arrowRow, 1); press(glowRow, 1); press(tintRow, 0); ticks(700); CHECK(slurp(ini).find("IconColours=0") != std::string::npos); press(tintRow, 1); press(viaRow, 0); ticks(2000); CHECK(dropped == 1 && slurp(ini).find("DetourMarkers=0") != std::string::npos); d = run(s, g); CHECK(d.path == b.path); noIcon(3); ticks(2500); CHECK(dropped == 1); press(viaRow, 1); press(tidyRow, 0); ticks(700); CHECK(slurp(ini).find("RemoveMarkers=0") != std::string::npos); press(tidyRow, 1); press(viaRow, 0); ticks(2500); CHECK(slurp(ini) == original); d = run(s, g); CHECK(d.path == b.path); ticks(500); }
            puts("  route styles"); { dropped = placed = 0; ticks(1000);
                press(style, 1); ticks(600); CHECK(!dropped && corner.v == 4000 && highway.v == 0.5f && detour.v == 3 && straight.v == 2); ticks(1500); CHECK(dropped == 1 && placed == 1 && wpOn); run(s, g);
                press(style, 2); ticks(200); press(style, 1); press(style, 2); ticks(2500); CHECK(dropped == 2 && corner.v == 1250 && highway.v == 5); run(s, g); CHECK(slurp(ini).find("PreferHighways=5") != std::string::npos);
                press(style, 3); ticks(2000); CHECK(style.v == 2 && dropped == 2); press(corner, 1500); ticks(200); CHECK(style.v == 3); press(corner, 1250); ticks(200); CHECK(style.v == 2);     // Custom is not a choice
                press(on, 0); ticks(2000); run(s, g); dropped = 0; press(style, 0); ticks(2000); CHECK(!dropped && style.v == 0); press(on, 1); ticks(2000); run(s, g); ticks(800); CHECK(slurp(ini) == original); }
            puts("  picking another switch key");
            auto hit = [&](int k) { keyCode = k; keyDown = true; ticks(200); keyDown = false; ticks(200); }; auto name = [&](const char* n) { bool ok = !strcmp(texts[3], n); printf("    switch key: %-45s %s\n", texts[3], ok ? "ok" : "WRONG"); CHECK(ok); };
            name("F11"); sends = 0; keyCode = VK_RETURN; keyDown = true; press(bind, 0); ticks(300); name("press a key now, Esc cancels"); keyDown = false; ticks(100);     // Enter chose the row
            hit(VK_UP); name("the menu uses that key, press another one"); hit(VK_LBUTTON); hit(VK_F9); name("F9"); CHECK(sends == 0 && on.v == 1);          // picking does not switch
            ticks(800); CHECK(slurp(ini).find("SwitchKey=120") != std::string::npos);
            hit(VK_F11); ticks(1500); CHECK(sends == 0 && on.v == 1); hit(VK_F9); CHECK(on.v == 0); run(s, g); ticks(1500); hit(VK_F9); CHECK(on.v == 1); run(s, g); ticks(1500); CHECK(sends == 2);
            press(bind, 0); ticks(100); hit(VK_ESCAPE); name("F9"); press(bind, 0); ticks(100); hit('K'); name("the game uses that key, press another one"); hit('B'); name("B"); press(bind, 0); ticks(100); hit(VK_NUMPAD5); name("Num 5");
            { std::string d = ini.substr(0, ini.find_last_of('\\') + 1) + "..\\..\\..\\..\\bindings.ini"; FILE* f = fopen(d.c_str(), "rb"); CHECK(!f); if (f) fclose(f); else if ((f = fopen(d.c_str(), "wb"))) { fputs("# Key = B\r\nHorn = N, Mouse5\r\nWave = p, F3\r\nSpeed = 0.5\r\n", f); fclose(f); } bindings = d; }      // a key of the player's own
            auto stopName = [&](const char* n) { bool ok = !strcmp(texts[4], n); printf("    stop key: %-45s %s\n", texts[4], ok ? "ok" : "WRONG"); CHECK(ok); };
            stopName("T"); press(stopBind, 0); ticks(100); hit(VK_NUMPAD5); stopName("that is the switch key, press another one"); hit('Z'); stopName("Z"); name("Num 5"); ticks(800); CHECK(slurp(ini).find("StopKey=90") != std::string::npos);
            press(stopBind, 0); ticks(100); hit(VK_MENU); stopName("press a key now, Esc cancels"); hit('P'); stopName("the game uses that key, press another one"); hit('T'); stopName("T"); press(bind, 0); ticks(100); hit(VK_F3); name("the game uses that key, press another one"); hit(VK_ESCAPE); name("Num 5"); DeleteFileA(bindings.c_str());
            press(bind, 0); ticks(10500); name("Num 5"); press(bind, 0); ticks(100); hit(VK_F11); name("F11"); ticks(800); CHECK(slurp(ini).find("SwitchKey=122") != std::string::npos);
            }
            auto wrong = [&](float v) { misplace = true; flip(v, 1, 1); misplace = false; wp[0] -= 900; }; wrong(0); flip(1, 1, 1);      // put back wrongly, or the player was just quicker: once is no reason to stop
            if (!keys) { wrong(0); wrong(1); wrong(0); flip(1, 0, 0); } CHECK(wpOn); run(s, g);      // three times running: never again
            press(corner, 0); { Out o = run(s, g); show("0 metres per corner", o); CHECK(o.length <= a.length + 1 && corners(o) > corners(b)); }   // no detours any more
            for (int v = 250; v <= 3000; v += 250) press(corner, v); press(highway, 3.5f); press(detour, 3.25f); press(straight, 1.9f); CHECK(slurp(ini) == original); ticks(800); CHECK(straight.v == 1.9f);
            std::string now = slurp(ini); CHECK(now.find("CornerMetres=3000") != now.npos && now.find("PreferHighways=3.5") != now.npos && now.find("MaxDetour=3.25") != now.npos && now.find("MaxStraight=1.9") != now.npos && now.find("Enabled=1") != now.npos);
            std::string back = now; auto swap = [&](const char* a, const char* b) { size_t i = back.find(a); if (i != back.npos) back.replace(i, strlen(a), b); }; swap("CornerMetres=3000", "CornerMetres=1250"); swap("PreferHighways=3.5", "PreferHighways=2"); swap("MaxDetour=3.25", "MaxDetour=2.5"); swap("MaxStraight=1.9", "MaxStraight=1.6"); CHECK(back == original);
            puts("  saved once, comments kept");
            FILE* f = fopen(ini.c_str(), "wb"); fputs("[GpsTools]\r\nEnabled=0\r\nCornerCost=5000\r\nCornerMetres = 750 ; mine\r\n", f); fclose(f); ticks(1200);
            CHECK(on.v == 0 && corner.v == 750 && highway.v == 2 && detour.v == 2.5f); puts("  edits in the file show up in the menu");
            press(reset, 0); ticks(700); CHECK(on.v == 1 && corner.v == 1250 && highway.v == 2 && detour.v == 2.5f); now = slurp(ini); CHECK(now.find("Enabled=1") != now.npos && now.find("MaxDetour=2.5") != now.npos); same_("defaults restored", false);
            DeleteFileA(ini.c_str()); press(corner, 4000); ticks(700); CHECK(slurp(ini).find("CornerMetres=4000") != std::string::npos); puts("  a missing file is made again"); printf("NEW FILE\n%s\nEND FILE\n", slurp(ini).c_str()); press(corner, 1250);
        } else {
            FILE* f = fopen(ini.c_str(), "wb"); fputs("Enabled=1\r\nCornerMetres=4000\r\n", f); fclose(f); ticks(1200);
            struct Ext { uint32_t size; uint16_t a, b; void* fn[14]; }* e = reinterpret_cast<Ext* (*)()>(GetProcAddress(menu, "vise_menu_get_ext_v1"))();
            uint64_t h = 0; int rc2 = reinterpret_cast<int (*)(const char*, const char*, const char*, uint64_t*)>(e->fn[0])("probe", "Probe", "", &h); printf("  real menu: size %x, version %u.%u, own probe page %d\n", e->size, e->a, e->b, rc2); CHECK(rc2 == 0);
            CHECK(reinterpret_cast<int (*)(uint64_t, int)>(e->fn[11])(0xFFFFFF, 1) != 0);      // it does report unknown rows
        }
        if (FILE* f = fopen(ini.c_str(), "wb")) { fwrite(original.data(), 1, original.size(), f); fclose(f); } ticks(1200);
    }
    puts("400 random trips"); double before_ = 0, after_ = 0, lenB = 0, lenA = 0; int better = 0, same = 0, worse = 0, lost = 0; uint32_t rnd = 1; auto real = tick; 
    std::vector<std::pair<uint32_t, uint32_t>> trips; std::vector<Out> with; auto next = [&] { rnd = rnd * 1103515245 + 12345; return (rnd >> 16) % mids.size(); };
    while (trips.size() < 400) { uint32_t u = next(), v = next(); if (u != v) trips.push_back({mids[u], mids[v]}); }
    freopen("NUL", "w", stderr); tick = nullptr;
    for (auto& t : trips) with.push_back(run(t.first, t.second));
    reinterpret_cast<void (*)()>(GetProcAddress(m, "vise_plugin_shutdown"))(); CHECK(!memcmp(before4, G + 0x2948AC8, 8)); CHECK(!memcmp(before5, G + 0x1435C68, 8)); CHECK(!memcmp(before[0], G + 0x531C4A0, 8)); CHECK(!memcmp(before[1], G + 0x531C688, 8)); CHECK(!memcmp(before[2], G + 0x2948150, 8)); CHECK(!memcmp(before[3], G + 0x232547F, 8)); CHECK(!memcmp(before[4], G + 0x2325160, 8)); CHECK(!memcmp(before3[0], G + 0x226ABE0, 8) && !memcmp(before3[1], G + 0x2267DB0, 8)); CHECK(!memcmp(before2[0], G + 0x29481C8, 8) && !memcmp(before2[1], G + 0x22DAAC0, 8));
    for (size_t i = 0; i < trips.size(); i++) { Out o = run(trips[i].first, trips[i].second); if (o.found != with[i].found || (o.found && (with[i].path.empty() || with[i].path.back() != trips[i].second))) { if (lost < 4) printf("  trip %u -> %u: %d/%zu with, %d/%zu without\n", trips[i].first, trips[i].second, with[i].found, with[i].path.size(), o.found, o.path.size()); lost++; continue; }
        float d = corners(with[i]) - corners(o); before_ += corners(o); after_ += corners(with[i]); lenB += o.length; lenA += with[i].length; if (d < -0.01f) better++; else if (d > 0.01f) worse++; else same++; }
    printf("  fewer corners: %d, same: %d, more: %d, broken: %d\n", better, same, worse, lost); printf("  average corners %.1f -> %.1f, average length %.0f -> %.0f m\n", before_ / 400, after_ / 400, lenB / 400, lenA / 400); CHECK(worse == 0 && lost == 0); (void)real;
    printf(fails ? "%d checks FAILED\n" : "all checks passed\n", fails); return fails != 0;
}
