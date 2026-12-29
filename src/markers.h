// Detours: the player's own map markers are places the route has to pass on the way to the waypoint.
// The game keeps all map icons in one pool; markers are those with the icon "personal_waypoint".
// Included by plugin.cpp only. The search thread reads markers when a route is made, the tick follows the player.
#pragma once

constexpr uint32_t kIconPool = 0x7BC6828;         // +0 icons, +8 bytes per icon, +0xC places, +0x28 per place: uses << 24 | 0xFFFFFF when taken
constexpr uint32_t kIconSize = 0x150, kIconPos = 0xD0, kIconSprite = 0x110, kIconHandle = 0x140, kIconGoing = 0x14A;       // going: not 0 once the game is about to clean it up
constexpr uint32_t kMarkerSprite = 0xF03D84C1;    // joaat("personal_waypoint")
constexpr size_t kMaxMarkers = 3;                 // more would make the search slow

struct Marker { uint32_t handle; float x, y; bool poi = false; float z = 0; int n = 0; };      // poi: a stop on an icon of the game's own; n: the number of a stop, from 1, it keeps it
bool operator==(const Marker& a, const Marker& b) { return a.handle == b.handle && std::hypot(a.x - b.x, a.y - b.y) < 1; }
bool has(const std::vector<Marker>& v, const Marker& m) { for (const Marker& o : v) if (o == m) return true; return false; }

std::vector<Marker> readMarkers() {
    std::vector<Marker> out;
    const uint8_t* pool = at<const uint8_t*>(g_base, kIconPool); if (!pool) return out;
    const uint8_t *icons = at<const uint8_t*>(pool, 0), *taken = at<const uint8_t*>(pool, 0x28); uint32_t n = at<uint32_t>(pool, 0xC);
    if (!icons || !taken || at<uint32_t>(pool, 8) != kIconSize || n > 20000) return out;
    for (uint32_t i = 0; i < n && out.size() < 32; i++) {
        uint32_t use = at<uint32_t>(taken, i * 4); if ((use & 0xFFFFFF) != 0xFFFFFF) continue;
        const uint8_t* p = icons + size_t(i) * kIconSize; Marker m{at<uint32_t>(p, kIconHandle), at<float>(p, kIconPos), at<float>(p, kIconPos + 4)};
        if (at<uint32_t>(p, kIconSprite) == kMarkerSprite && !p[kIconGoing] && m.handle == (i << 8 | use >> 24) && std::isfinite(m.x) && std::isfinite(m.y)) out.push_back(m);
    }
    return out;
}

// Removes a marker the way the map does when the player picks it: from the game's own list, which also takes the icon away.
constexpr uint32_t kMarkerLists = 0x74FC268;      // +0x98 number of groups, +0xA0 groups: 16 tags, then 16 lists; tag >= 0x80: no list there
constexpr uint32_t kRemoveMarker = 0x22E0AC0;     // bool(number of groups, groups, list key, icon handle)
constexpr uint32_t kGroupSize = 0x7A10, kListSize = 0x7A0, kListCount = 0x790;   // a list: key, +0x10 places of 0x20 bytes with the handle at +0x10
const uint8_t kRemoveMarkerCode[16] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x85, 0xC9, 0x0F, 0x84, 0xCC, 0x00, 0x00, 0x00, 0x44};
bool removeMarker(const Marker& m) {
    if (memcmp(g_base + kRemoveMarker, kRemoveMarkerCode, sizeof kRemoveMarkerCode)) return false;
    const uint8_t* lists = at<const uint8_t*>(g_base, kMarkerLists); if (!lists) return false;
    uint32_t n = at<uint32_t>(lists, 0x98); uint8_t* groups = at<uint8_t*>(lists, 0xA0); if (!groups || !n || n > 64 || (n & (n - 1))) return false;
    for (uint32_t i = 0; i < n * 16; i++) {
        const uint8_t* g = groups + size_t(i / 16) * kGroupSize; if (g[i % 16] & 0x80) continue;
        const uint8_t* list = g + 0x10 + size_t(i % 16) * kListSize; uint32_t count = at<uint32_t>(list, kListCount); if (count > 60) return false;
        for (uint32_t k = 0; k < count; k++) if (at<uint32_t>(list, 0x10 + k * 0x20 + 0x10) == m.handle)
            return reinterpret_cast<bool (*)(uint32_t, void*, uint32_t, uint32_t)>(g_base + kRemoveMarker)(n, groups, at<uint32_t>(list, 0), m.handle);
    }
    return false;
}

constexpr uint32_t kSetWaypoint = 0x22E06E0;      // void(waypoint, x and y, z, icon to put it on or null); waypoint: +8 its icon, +0x10 what it follows, 0x1FFFF for a place
#include "stops.h"
#include "names.h"
#include "listsettings.h"
// What the route has to pass: the stops the player clicked, in that order, or else the markers if that is switched on.
struct Places { std::vector<Marker> all; bool ordered; };
Places places() {
    Places p{stopsNow(), true}; if (!p.all.empty()) return p;
    AcquireSRWLockShared(&g_cfgLock); const bool markers = g_cfg.markers; ReleaseSRWLockShared(&g_cfgLock);
    p.ordered = false; if (markers) p.all = readMarkers(); return p;
}

SRWLOCK g_markLock = SRWLOCK_INIT;                // guards the next six
std::vector<Marker> g_left;                       // stops the player has been away from: only those can be reached before their turn
std::atomic<unsigned> g_stopsPassed{0};           // since the game started
std::vector<Marker> g_tripPast;                   // the places visited on this trip, in that order: for "Again" in suggest.h. Only used in the tick, summary.h empties it
void visited(const Marker& m) {                    // once each, also when the same route was loaded again on the way
    for (size_t i = 0; i < g_tripPast.size();) if (std::hypot(g_tripPast[i].x - m.x, g_tripPast[i].y - m.y) < 20) g_tripPast.erase(g_tripPast.begin() + i); else i++;
    g_tripPast.push_back(m);
}
std::vector<Marker> g_routed, g_passed;           // markers there were when the route was made / already visited on this trip
std::vector<std::pair<Marker, float>> g_closest;  // how near the player has come to each
std::vector<std::pair<Marker, float>> g_used;     // those a route of this trip goes past, and how far each is from that road
float g_markGoal[2]; std::atomic<bool> g_haveRouted{false};
std::atomic<bool> g_drawAgain{false};   // the same route once more, on the open map; emptying g_routed says nothing when there are no stops, only a destination
std::atomic<bool> g_partial{false};                // the route leaves out the last stops, the game could not draw them all at once
bool g_endClose;                                 // the waypoint goes back while we are still close to it: the game may take it away again
std::atomic<uint64_t> g_endGone{0};              // since when the waypoint is away only because we drive past the end; it comes back in a moment
std::atomic<bool> g_passesEnd{false};            // the route goes past its end on the way to a stop: being there is not the end of it yet
bool g_jumped;                                    // the player was moved since the last route: a waypoint that is gone was not deleted then

// The stops or markers for a route that is being made now, and why others are skipped.
std::vector<Marker> markersFor(const float from[2], const float to[2], const char*& note, bool& ordered) {
    const Places p = places(); const std::vector<Marker>& all = p.all; std::vector<Marker> use; note = nullptr; ordered = p.ordered;
    AcquireSRWLockExclusive(&g_markLock);
    if (std::hypot(to[0] - g_markGoal[0], to[1] - g_markGoal[1]) > 50) { g_passed.clear(); g_closest.clear(); g_used.clear(); g_left.clear(); memcpy(g_markGoal, to, 8); }
    auto way = [&](const Marker& m) { return std::hypot(m.x - from[0], m.y - from[1]) + std::hypot(m.x - to[0], m.y - to[1]); };
    const float line = std::hypot(to[0] - from[0], to[1] - from[1]);
    for (const Marker& m : all) {
        if (!has(g_passed, m) && !(ordered && !use.empty()) && std::hypot(m.x - from[0], m.y - from[1]) < 40) g_passed.push_back(m);
        if (has(g_passed, m)) continue;
        if (ordered) { use.push_back(m); continue; }
        if (way(m) > line * 3 + 2000) { note = "a marker is too far out of the way"; continue; }     // more likely a place to remember
        use.push_back(m);
    }
    while (!ordered && use.size() > kMaxMarkers) {
        size_t most = 0; for (size_t i = 1; i < use.size(); i++) if (way(use[i]) > way(use[most])) most = i;
        use.erase(use.begin() + most); note = "only 3 markers can be used at once";
    }
    g_routed = all; g_haveRouted = true; g_jumped = g_partial = g_drawAgain = false;
    ReleaseSRWLockExclusive(&g_markLock); return use;
}

void markerUsed(const Marker& m, float road) {
    AcquireSRWLockExclusive(&g_markLock); bool have = false;
    for (auto& u : g_used) if (u.first == m) { u.second = road; have = true; }
    if (!have) g_used.push_back({m, road});
    ReleaseSRWLockExclusive(&g_markLock);
}

// The route is being drawn again anyway: the markers there are now need no redraw of their own.
void markersSeen() { std::vector<Marker> all = places().all; AcquireSRWLockExclusive(&g_markLock); g_routed = all; ReleaseSRWLockExclusive(&g_markLock); }

// A new stop on an icon of the game's own can be one the player has passed before: it counts again.
void markersNew(const Marker& m) {
    AcquireSRWLockExclusive(&g_markLock);
    for (auto* v : {&g_passed, &g_left}) for (size_t i = 0; i < v->size();) if ((*v)[i] == m) v->erase(v->begin() + i); else i++;
    for (auto* v : {&g_closest, &g_used}) for (size_t i = 0; i < v->size();) if ((*v)[i].first == m) v->erase(v->begin() + i); else i++;
    ReleaseSRWLockExclusive(&g_markLock);
}

// The markers no longer belong to a route of the player's: they stay on the map.
void markersForget() { AcquireSRWLockExclusive(&g_markLock); g_used.clear(); g_haveRouted = false; ReleaseSRWLockExclusive(&g_markLock); }

// The player deletes the waypoint on the map: with stops, the last of those is the end from then on. Else all markers go with it, also those the route skipped. Runs in the
// game's own map code, where the map removes markers too, so they disappear while the map is still open.
constexpr uint32_t kMapClear = 0x232547F;         // the map's call for a press on the waypoint itself; a press elsewhere moves the waypoint and does not get here
constexpr uint32_t kClearWaypoint = 0x22ADAA0;    // void(waypoint, 0)
bool g_endDeleted;                                // by the click that is being handled
void clearHook(void* waypoint, uint32_t how) {
    reinterpret_cast<void (*)(void*, uint32_t)>(g_base + kClearWaypoint)(waypoint, how);
    const Config c = currentConfig(); g_endDeleted = c.enabled && g_stopsWork && !missionOff() && !stopsNow().empty(); if (g_endDeleted) return;      // endDeleted in maplist.h
    if (int n = clearStops()) say("GpsTools: route deleted on the map, with %d stop%s", n, n == 1 ? "" : "s");
    markersForget(); int gone = 0, stuck = 0;
    if (!c.enabled || !c.markers || !c.tidy || missionOff()) return;
    for (const Marker& m : readMarkers()) (removeMarker(m) ? gone : stuck)++;
    if (gone || stuck) say("GpsTools: route deleted on the map, %d marker%s removed%s", gone, gone == 1 ? "" : "s", stuck ? ", but the game did not let all of them be removed" : "");
}

// While the map is open the plugin tick stands still. The map's own update, once per frame, then watches the markers and
// has the game set the waypoint again in the same place, as the map does when the player moves it: that searches anew.
constexpr uint32_t kMapUpdate = 0x2325160;        // void(map cursor): handles what the player pressed
const uint8_t kMapUpdateCode[8] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x68, 0x80, 0xB9}, kSetWaypointCode[8] = {0x48, 0x83, 0xEC, 0x38, 0xC5, 0xFB, 0x10, 0x02};
void (*g_mapUpdate)(void*);
void mapTick() {
    static uint64_t next, since; const uint64_t now = GetTickCount64(); if (now < next) return;
    next = now + 100; writeLines(); AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock);
    const uint64_t asked = g_mapRedraw; const bool forced = asked && now - asked >= 400;      // a setting was changed; not at every click of an arrow
    uint8_t* waypoint = at<uint8_t*>(g_base, kMarkerLists); const uint8_t* icon = waypoint ? at<const uint8_t*>(waypoint, 8) : nullptr;
    if ((!forced && (!on || !g_haveRouted)) || missionOff() || !icon || icon[kIconGoing] || at<uint32_t>(waypoint, 0x10) != kPlace) { since = 0; return; }
    float to[3]; if (!waypointAt(to) || std::hypot(at<float>(icon, kIconPos) - to[0], at<float>(icon, kIconPos + 4) - to[1]) > 1) return;      // its icon has no place yet
    const std::vector<Marker> all = places().all; bool differs = g_drawAgain;
    AcquireSRWLockExclusive(&g_markLock);
    for (const Marker& m : all) differs |= !has(g_routed, m) && !has(g_passed, m);
    for (const Marker& m : g_routed) differs |= !has(all, m) && !has(g_passed, m);
    if (std::hypot(to[0] - g_markGoal[0], to[1] - g_markGoal[1]) > 1000) differs = false;         // a new waypoint, its own search is still to come
    if (!differs) since = 0; else if (!since) since = now;
    const bool go = (differs && now - since >= 300) || forced; if (go) { g_routed = all; since = 0; g_drawAgain = false; }
    ReleaseSRWLockExclusive(&g_markLock);
    if (!go) return;
    if (forced) { g_mapRedraw = g_restyled = 0; g_mapDrawn = on; }
    g_markChanges++; say("GpsTools: %s changed, redrawing the route on the open map", forced ? "a setting" : "your stops or markers");
    if (const uint32_t poi = waypointPoi()) {                                       // on the same icon the game would not search again: take it off first
        reinterpret_cast<void (*)(void*, uint32_t)>(g_base + kClearWaypoint)(waypoint, 0); g_endIcon = poi;
        if (putOnIcon(poi, to)) return;
    }
    g_endIcon = 0; reinterpret_cast<void (*)(void*, const float*, float, void*)>(g_base + kSetWaypoint)(waypoint, to, to[2], nullptr);
}
bool stopsShown() { AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock); return on && !missionOff(); }       // else the route does not go past them
std::atomic<uint64_t> g_mapSeen{0};               // when the map was last open, 0 once that has been dealt with
std::atomic<uint64_t> g_openSeen{0}; std::atomic<bool> g_openDown{false};      // the window of the map without the map, when a script last asked for it; the left button there: openlist.h
bool openList() { const uint64_t now = GetTickCount64(), seen = g_openSeen, map = g_mapSeen; return seen && now - seen < 400 && (!map || now - map >= 250); }
#include "avoid.h"
#include "maplist.h"
#include "mapview.h"
#include "pad.h"
#include "inview.h"
bool holdCounts(const uint8_t* c) {               // can a long press add a stop here: there is a route, and it is not on one of its own places
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock); float at_[3];
    if (!on || !g_stopsWork || !g_press.works || missionOff() || !waypointAt(at_)) return false;
    const uint32_t hover = at<uint32_t>(c, 0x7C); if (!hover) return true;
    const uint8_t* own = at<const uint8_t*>(at<const uint8_t*>(g_base, kMarkerLists), 8); if (own && at<uint32_t>(own, kIconHandle) == hover) return false;
    for (const Marker& m : stopsNow()) if (m.handle == hover) return false;
    return true;
}
#include "hold.h"
void mapHook(void* cursor) {
    g_mapSeen = GetTickCount64();
    static float deep[2]; static bool deepIs; static size_t had; static SavedRoute was;      // was: the route when the button had been held
    static bool waiting, key, fit; static uint64_t down, mouse; uint8_t* c = static_cast<uint8_t*>(cursor); int pad = kPressPlain;
    AcquireSRWLockShared(&g_cfgLock); const int k = g_cfg.stopKey; ReleaseSRWLockShared(&g_cfgLock);
    DWORD front = 0; GetWindowThreadProcessId(GetForegroundWindow(), &front); const uint64_t now = GetTickCount64(); const bool ours = front == GetCurrentProcessId();
    if (k && ours && (GetAsyncKeyState(k) & 0x8000)) down = now;
    if (ours && (GetAsyncKeyState(VK_LBUTTON) & 0x8000)) mouse = now;
    padFrame(cursor, ours); fitFrame();
    const bool list = listFrame(), keyNow = down && now - down <= 300, byMouse = mouse && now - mouse <= 300;
    const bool held = holdFrame(c, ours, list, byMouse && c[0xB0] == 1 && c[0xB1] == 1, !waiting && !keyNow && !g_press.waits), press = c[0xB0] == 1 && c[0xB1] == 1;
    if (list || press || c[0xB0] == 1) { if (g_press.waits && !list && press) c[0xB0] = c[0xB1] = 0; else g_press.waits = false; }      // something else was pressed meanwhile; the same press again changes nothing
    if (press && byMouse) g_press.looked = true;
    if (g_press.waits) {                          // a press on the controller that was kept back: the game gets it once it is clear what it means
        if ((pad = padWaiting()) != kPressWait) { if (viewOf(cursor)) c[0xB1] = reinterpret_cast<bool (*)(void*)>(g_base + kMapPress)(cursor); else pad = kPressPlain; }
    } else if (press && !list && !waiting && !keyNow && !byMouse && g_stopsWork) {
        pad = padPress(holdCounts(c)); if (pad == kPressWait || pad == kPressDrop) c[0xB0] = c[0xB1] = 0;
    } else if (!press && !list && !waiting && !keyNow && !byMouse && padHeld() && holdCounts(c) && viewOf(cursor)) {      // the game has said nothing yet: it reports the press when the button comes up
        c[0xB1] = reinterpret_cast<bool (*)(void*)>(g_base + kMapPress)(cursor); if (c[0xB1]) { pad = kPressLong; g_press.used = true; }
    }
    if (list) { waiting = false; c[0xB1] = c[0xB2] = 0; g_mapUpdate(cursor); }      // a press on the list, not on the map below it
    else if (g_stopsWork && c[0xB0] == 1 && c[0xB1] == 1) {                              // a press for the waypoint
        if (!waiting) {                                                                   // the game may tell us when the button goes up
            key = keyNow || pad == kPressLong || held; fit = held || pad == kPressLong;
            if (held) { was = {}; for (const Marker& m : rowsNow()) was.places.push_back({m.x, m.y, m.z, m.poi}); }
            else if (pad != kPressPlain) say("GpsTools: %s press on the map with controller button %d", key ? "long" : "short", g_press.button);
            else say("GpsTools: %s on the map, %s %s", byMouse ? "click" : "press of an unknown button", keyName(k).c_str(), key ? "held" : "not held");
        }
        const size_t before = stopsNow().size();
        waiting = !stopClick(c, key, currentConfig(), [&] { g_mapUpdate(cursor); });
        if (stopsNow().size() > before) { markersNew(stopsNow().back()); markersSeen(); if (fit) { float e[3]; deepIs = pad == kPressPlain && g_hold.fired && waypointAt(e); if (deepIs) { memcpy(deep, e, 8); had = stopsNow().size(); } fitEnd(); } }                                  // the search for the new waypoint takes it along
    } else { waiting = false; g_mapUpdate(cursor); }
    // the same press goes on: no stop after all, but a place to stay away from
    if (deepIs && (!g_hold.down || g_hold.moved || !g_hold.fired)) deepIs = false;
    if (deepIs && now - g_hold.since >= kAvoidTime && !g_undo.since) { deepIs = false; if (stopsNow().size() == had && undoTo(was)) { avoidAdd(deep[0], deep[1]); AcquireSRWLockExclusive(&g_listLock); g_list.view = kViewSaved; ReleaseSRWLockExclusive(&g_listLock); } }
    endDeleted(); lookFrame(cursor); mapTick(); if (g_styles) showNextStop(stopsShown());
}

void pinChanged(uint32_t old, uint32_t pin) {
    auto swap = [&](Marker& o) { if (o.handle == old) { o.handle = pin; o.poi = false; } };
    AcquireSRWLockExclusive(&g_stopLock); for (Marker& o : g_stops) swap(o); ReleaseSRWLockExclusive(&g_stopLock);
    AcquireSRWLockExclusive(&g_markLock); for (auto* v : {&g_routed, &g_passed, &g_left}) for (Marker& o : *v) swap(o);
    for (auto* v : {&g_closest, &g_used}) for (auto& o : *v) swap(o.first);
    ReleaseSRWLockExclusive(&g_markLock);
}

// Our pins must never end up in a savegame. The saves cannot be read, but a pin that is there after loading and that nobody placed since would give it away: say so.
void pinsFromSave() {
    static uint64_t next; static size_t was; static bool told; const uint64_t now = GetTickCount64(); if (now < next) return;
    next = now + 3000; AcquireSRWLockShared(&g_playerLock); const bool playing = g_player.n != 0; ReleaseSRWLockShared(&g_playerLock); if (!playing) return;
    const uint8_t *pool = at<const uint8_t*>(g_base, kIconPool), *w = at<const uint8_t*>(g_base, kMarkerLists); if (!pool || !w || at<uint32_t>(pool, 8) != kIconSize) return;
    const uint8_t *icons = at<const uint8_t*>(pool, 0), *taken = at<const uint8_t*>(pool, 0x28), *own = at<const uint8_t*>(w, 8); const uint32_t n = at<uint32_t>(pool, 0xC); if (!icons || !taken || n > 20000) return;
    const std::vector<Marker> stops = stopsNow(); size_t count = 0; float x = 0, y = 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t use = at<uint32_t>(taken, i * 4); const uint8_t* p = icons + size_t(i) * kIconSize; if ((use & 0xFFFFFF) != 0xFFFFFF || p == own || p[kIconGoing] || at<uint32_t>(p, kIconSprite) != kWaypointSprite || at<uint32_t>(p, kIconHandle) != (i << 8 | use >> 24)) continue;
        bool ours = false; for (const Marker& m : stops) ours |= m.handle == at<uint32_t>(p, kIconHandle); if (ours) continue;
        count++; x = at<float>(p, kIconPos); y = at<float>(p, kIconPos + 4);
    }
    static size_t before = ~size_t(0); const bool sure = count == before; before = count; if (!sure || (told && count == was)) return;      // twice the same: a pin may be on its way in or out
    if (count) say("GpsTools: %zu route pin%s on the map that belong to no route, one at %.0f, %.0f", count, count == 1 ? "" : "s", x, y); else say("GpsTools: no route pins left over on the map");
    told = true; was = count;
}

// Stops that were passed go, and all of them when their waypoint is gone or somewhere else. When the player reached the end
// before some of the stops, the last of those becomes the end: true, with its place, and the waypoint has to be set there.
bool stopsTick(bool redrawing, float end[3]) {
    static uint64_t next, lost; static bool arrived; const uint64_t now = GetTickCount64(); if (redrawing) { lost = 0; if (g_endClose) g_endGone = now; }      // still only away because we pass it
    if (redrawing || now < next) return false;
    next = now + 250; if (g_styles) showNextStop(stopsShown());
    if (stopsNow().empty()) { lost = 0; return false; }
    for (const Marker& m : stopsNow()) if (m.poi && !iconOf(m.handle) && waypointActive()) {      // the game took its own icon off the map: a pin instead
        const float at3[3] = {m.x, m.y, m.z}; const uint32_t pin = makeStopIcon(at3); if (!pin) continue;
        pinChanged(m.handle, pin); say("GpsTools: the icon of the stop at %.0f, %.0f is gone, it has a pin now", m.x, m.y);
    }
    dropStops([](const Marker& m) { return !iconOf(m.handle); });                   // the game took the icon away, for example with another savegame
    AcquireSRWLockShared(&g_markLock); const std::vector<Marker> passed = g_passed; ReleaseSRWLockShared(&g_markLock);
    for (const Marker& m : stopsNow()) if (has(passed, m)) visited(m);
    if (int n = dropStops([&](const Marker& m) { return has(passed, m); })) g_stopsPassed += n, say("GpsTools: %d stop%s passed, %zu to go", n, n == 1 ? "" : "s", stopsNow().size());
    float is[3]; const bool there = waypointAt(is) && waypointActive(); const bool moved = there && std::hypot(is[0] - g_stopsGoal[0], is[1] - g_stopsGoal[1]) > 50;
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    static float endOf[2]; static bool left; static unsigned made;                                        // the end counts as reached once the player has been away from it, as with stops
    if (made != g_stopsMade || memcmp(endOf, g_stopsGoal, 8)) { made = g_stopsMade; memcpy(endOf, g_stopsGoal, 8); left = false; }
    bool atEnd = false;
    if (there && !moved && me.n) {
        AcquireSRWLockShared(&g_compareLock); const Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock);
        const float d = std::hypot(me.pos[0] - is[0], me.pos[1] - is[1]), road = c.any && std::hypot(c.to[0] - is[0], c.to[1] - is[1]) < 1000 ? std::hypot(me.pos[0] - c.to[0], me.pos[1] - c.to[1]) : d;
        if (d > 100 && road > 100) left = true; else if (g_passesEnd) left = false; else atEnd = left && (d < 40 || road < 25);
    }
    static float endZ; static uint32_t endPoi; static bool passing; static uint64_t passedAt; if (g_passesEnd) passedAt = now; if (there && !moved) { endZ = is[2]; endPoi = waypointPoi(); }
    // Driving past the end is not always enough for the game to take the waypoint away. With stops to go we do that.
    if (atEnd && stopsShown() && !stopsNow().empty()) { float at3[3]; if (!takeWaypoint(at3)) { lost = now - 500; arrived = true; } else return false; }
    else if (there && !moved) { lost = 0; g_endGone = 0; return false; }
    if (!lost) {                                                                   // the game takes the waypoint away on arrival; deleting it on the map takes the stops along at once
        lost = now; passing = passedAt && now - passedAt < 5000; arrived = !there && me.n && std::hypot(me.pos[0] - g_stopsGoal[0], me.pos[1] - g_stopsGoal[1]) < 100;
    }
    g_endGone = passing && arrived && !there && now - lost < 120000 ? now : 0;
    if (g_endGone) {                       // taken away while we only pass: back it goes, once we are far enough for the game to leave it
        // Auto drive that stands still close by, behind somebody say, would never get far enough: without the waypoint it has no line. So then it is put back there too.
        const bool close = std::hypot(me.pos[0] - g_stopsGoal[0], me.pos[1] - g_stopsGoal[1]) < 60; if ((close && !(g_drive && now - lost >= 2500)) || !stopsShown() || !g_setWaypoint || scripted()) return false;
        if (close) passedAt = now; g_endClose = close;
        lost = 0; end[0] = g_stopsGoal[0]; end[1] = g_stopsGoal[1]; end[2] = endZ; g_endIcon = endPoi && iconOf(endPoi) ? endPoi : 0; markersSeen();
        say("GpsTools: passed the end on the way to a stop, it stays the end"); return true;
    }
    if (arrived && (atEnd || !there) && now - lost >= 500 && stopsShown() && g_setWaypoint && !scripted()) {
        const std::vector<Marker> left = stopsNow(); const uint8_t* icon = left.empty() ? nullptr : iconOf(left.back().handle);
        if (icon) {
            const Marker m = left.back(); visited({0, g_stopsGoal[0], g_stopsGoal[1], endPoi != 0, endZ}); memcpy(end, icon + kIconPos, 12); lost = 0; g_endIcon = m.poi ? m.handle : 0;
            AcquireSRWLockExclusive(&g_stopLock); memcpy(g_stopsGoal, end, 8); ReleaseSRWLockExclusive(&g_stopLock);
            dropStops([&](const Marker& o) { return o == m; }); markersSeen();
            say("GpsTools: at the end with %zu stop%s to go, the route now ends at the last of them, %.0f, %.0f", left.size(), left.size() == 1 ? "" : "s", end[0], end[1]);
            return true;
        }
    }
    if (now - lost >= 1500) { lost = 0; if (int n = clearStops()) say("GpsTools: the route is gone, with %d stop%s", n, n == 1 ? "" : "s"); }
    return false;
}

// Tells scripts/gps_tools_ui.luau which stops to list: "x,y,number;x,y,number;...;x,y" in driving order, the end last, only that without stops, empty without a route. The number is negative for a stop on an icon of the map.
// names: "name|name|...", for each of them, empty when it has none (yet). colours: "RRGGBB|...", empty for an end with the usual colour. since: seconds since the map was closed, -1 when it was not. Sent when something changes, and now and then for a script that was reloaded.
std::string driveWords() {                        // for the last line of the list: what starts and stops auto drive, "B|LS|A": the key and the two buttons, empty for what is not used. Always there, also when it cannot begin now (the user, 2026-12-29)
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; const int key = driveKeyOf(g_cfg), pad = g_cfg.padDrive; ReleaseSRWLockShared(&g_cfgLock); if (!on || (!key && pad < 1)) return "";
    std::string k = key ? keyName(key) : ""; if (k.find_first_of("\"\\|") != k.npos) k = "key"; const bool ps = g_padPs;
    return ",\"auto\":\"" + k + "|" + (pad > 0 ? std::string(padFirstName((pad - 1) / 4, ps)) + "|" + padWithName((pad - 1) % 4, ps) : std::string("|")) + "\",\"driving\":" + (g_drive ? "1" : "0");
}
void stopListTick() {
    static std::string last; static uint64_t next, closed; const uint64_t now = GetTickCount64(), seen = g_mapSeen; bool send = false;
    if (seen && now - seen >= 250) { g_mapSeen = 0; closed = now; send = true; }
    if (g_host->size < sizeof(Host) || !g_host->emit) return;
    AcquireSRWLockShared(&g_cfgLock); const int mode = g_cfg.stopList; const bool inView = g_cfg.inView; const int pins = g_cfg.pins; ReleaseSRWLockShared(&g_cfgLock);
    std::string s, names, tints, looks; const std::vector<Marker> stops = stopsNow();
    static uint64_t gone; float is[3];                                              // the waypoint is away for a moment when the route is redrawn
    if (!stops.empty()) { g_stopsRoute = true; gone = 0; }
    else if (g_stopsWork && waypointAt(is) && waypointActive()) {                  // a route with only an end, also one that was there before us
        g_stopsRoute = true; gone = 0; AcquireSRWLockExclusive(&g_stopLock); memcpy(g_stopsGoal, is, 8); ReleaseSRWLockExclusive(&g_stopLock);
    } else if (g_stopsRoute) { if (!gone) gone = now; else if (now - gone > 1500) { g_stopsRoute = false; gone = 0; } }
    auto tint = [&](uint32_t h, int n) { const uint32_t c = tintOf(h, n); char x[8] = ""; if (c) snprintf(x, sizeof x, "%02X%02X%02X", c & 0xFF, c >> 8 & 0xFF, c >> 16 & 0xFF); tints += x; const IconLook k = lookOf(h); char y[24] = ""; auto turn = [](uint32_t v) { return (v & 0xFF) << 16 | (v & 0xFF00) | (v >> 16 & 0xFF); }; if (k.sprite) snprintf(y, sizeof y, "%08X%06X%06X", k.sprite, turn(k.paint), turn(k.back)); looks += y; };      // red, green, blue; empty: the usual one
    static std::string heights; static std::string heightsFor; static uint64_t nextHeights;
    if ((mode || inView) && g_stopsRoute && stopsShown()) {
        std::vector<std::array<float, 3>> places; for (const Marker& m : stops) places.push_back({m.x, m.y, m.z});
        char p[64]; for (const Marker& m : stops) { snprintf(p, sizeof p, "%.0f,%.0f,%d;", m.x, m.y, m.poi ? -m.n : m.n); s += p; names += findName(m.x, m.y, m.poi ? m.handle : 0) + "|"; tint(m.handle, m.n); tints += "|"; looks += "|"; }
        AcquireSRWLockShared(&g_stopLock); snprintf(p, sizeof p, "%.0f,%.0f", g_stopsGoal[0], g_stopsGoal[1]); const float ex = g_stopsGoal[0], ey = g_stopsGoal[1]; ReleaseSRWLockShared(&g_stopLock); s += p; const uint32_t poi = ::endPoi();
        names += findName(ex, ey, poi); tint(0, 0);
        if (inView && (s != heightsFor || now >= nextHeights)) { static float endZ; if (waypointAt(is)) endZ = is[2]; places.push_back({ex, ey, endZ}); heights = heightsOf(places); heightsFor = s; nextHeights = now + 1000; }
    }
    std::string t = "{\"mode\":" + std::to_string(s.empty() ? 0 : mode) + ",\"s\":\"" + s + "\",\"names\":\"" + names + "\",\"colours\":\"" + tints + "\",\"icons\":\"" + looks + "\"" + (g_dev ? ",\"dev\":1" : "") + (s.empty() ? "" : driveWords());
    const std::string view = inView && !s.empty() ? ",\"size\":" + std::to_string(pins) + ",\"heights\":\"" + heights + "\",\"held\":" + (gameMarkersHeld() ? "1" : "0") + "}" : "}"; static std::string lastView; if (view != lastView) { lastView = view; send = true; last.clear(); }
    if (t == last && (s.empty() || (!send && now < next))) return;
    last = t; next = now + 2000; char since[40]; snprintf(since, sizeof since, ",\"since\":%.2f", closed ? double(now - closed) / 1000 : -1.); t += since + view;
    Str name{"gps_tools:stops", 15}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0);
}

// Follows the player past the markers, and clears up when the player took the route away. True when a marker was placed, moved or removed, so the route has to be drawn again.
bool markersTick(bool on, bool remove, bool redrawing) {
    static uint64_t next, since, lost; static unsigned looked; static float last[2]; uint64_t now = GetTickCount64();
    if (redrawing) { since = lost = 0; return false; }                              // the waypoint is briefly gone then
    if (now < next) return false;
    next = now + 250; const bool active = waypointActive();
    if (!on || !g_haveRouted) { since = lost = 0; if (!active) markersForget(); return false; }      // not the player who removed it, or not our route
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    const Places p = places(); const std::vector<Marker>& all = p.all; bool differs = false;
    AcquireSRWLockExclusive(&g_markLock);
    if (me.n != looked) { if (std::hypot(me.pos[0] - last[0], me.pos[1] - last[1]) > 150) { g_used.clear(); g_jumped = true; }       // another savegame, or moved by a script
        looked = me.n; memcpy(last, me.pos, 8); bool first = true;
        auto here = [&](const Marker& m) { g_passed.push_back(m); for (size_t i = 0; i < g_left.size();) if (std::hypot(g_left[i].x - m.x, g_left[i].y - m.y) < 60) g_left.erase(g_left.begin() + i); else i++; };      // another stop in the same place needs another visit
        for (const Marker& m : all) {
        if (has(g_passed, m)) continue;
        float d = std::hypot(m.x - me.pos[0], m.y - me.pos[1]), *best = nullptr;
        if (p.ordered) {
            float road = 0; for (auto& u : g_used) if (u.first == m) road = u.second;
            const float near_ = std::fmax(40, road + 30);
            if (d > std::fmax(100, near_ + 60)) { if (!has(g_left, m)) g_left.push_back(m); }
            else if (!first && d < near_ && has(g_left, m)) {                       // a later stop, reached before its turn: done, and the route goes on past the others
                here(m); g_routed.clear(); say("GpsTools: stop at %.0f, %.0f reached before its turn", m.x, m.y);
            }
            if (!first) continue;
            first = false;
        }
        for (auto& c : g_closest) if (c.first == m) best = &c.second;
        if (!best) { g_closest.push_back({m, d}); best = &g_closest.back().second; }
        *best = std::fmin(*best, d);
        float road = 0; for (auto& u : g_used) if (u.first == m) road = u.second;   // it may lie well beside the road
        if (d < std::fmax(40, road + 30) || (*best < road + 70 && d > *best + 50)) here(m);      // there, or it is behind us
        if (p.ordered && has(g_passed, m) && g_partial.exchange(false)) g_routed.clear();      // now there may be room for the others: draw again
    } }
    for (const Marker& m : all) differs |= !has(g_routed, m) && !has(g_passed, m);
    for (const Marker& m : g_routed) if (!has(all, m) && !has(g_passed, m)) {       // the game may take one away on arrival
        bool reached = false; for (auto& c : g_closest) reached |= c.first == m && c.second < 120;
        if (reached) g_passed.push_back(m); else differs = true;
    }
    std::vector<Marker> gone;                                                       // only those the route went past, never others
    for (size_t i = 0; remove && i < g_used.size();) if (has(g_passed, g_used[i].first)) { if (!p.ordered && has(all, g_used[i].first)) gone.push_back(g_used[i].first); g_used.erase(g_used.begin() + i); } else i++;
    const size_t passed = gone.size();
    if (active) lost = 0; else if (!lost) lost = now;
    else if (now - lost >= 1500) {                                               // the route is gone: arrived, then only its own markers go, or taken away, then all
        const bool arrived = g_jumped || std::hypot(me.pos[0] - g_markGoal[0], me.pos[1] - g_markGoal[1]) < 150;
        for (const Marker& m : all) { bool used = !arrived; for (auto& u : g_used) used |= u.first == m; if (remove && used && !p.ordered && !has(gone, m)) gone.push_back(m); }
        g_used.clear(); g_haveRouted = false;
    }
    ReleaseSRWLockExclusive(&g_markLock);
    for (size_t i = 0; i < gone.size(); i++) { const Marker& m = gone[i]; say("GpsTools: marker at %.0f, %.0f %s, %s", m.x, m.y, i < passed ? "passed" : "has no route any more", removeMarker(m) ? "removed from the map" : "but the game did not let it be removed"); }
    if (!active || !differs) { since = 0; return false; }
    if (!since) since = now;
    if (now - since < 1200) return false;                                           // the player may be placing more
    since = 0; AcquireSRWLockExclusive(&g_markLock); g_routed = all; ReleaseSRWLockExclusive(&g_markLock);
    return true;
}
