// Stops: the player draws a route by clicking on the map. Each click with the stop key held (or every click, a setting) makes
// a new end of the route, and the place where the waypoint was stays as a stop on the way there.
// Included by markers.h only. The map's own update adds and removes stops, the tick clears up those that were passed.
#pragma once

constexpr size_t kMaxStops = 8;                   // one bit each in the search
constexpr uint32_t kWaypointSprite = 0xE2C1401B, kPlace = 0x1FFFF;
constexpr uint32_t kIconMaker = 0x999ABD0;        // the game's icon manager
constexpr uint32_t kIconKinds = 0x74FC260;        // object with at +0x118 the kind of icon a waypoint has
constexpr uint32_t kMakeIcon = 0xC1C150;          // icon*(manager, kind, place**): takes the place over and sets the pointer to null
constexpr uint32_t kDropIcon = 0x1F13D0;          // void(manager, icon handle)
constexpr uint32_t kAlloc = 0x4F97130;            // void*(size): the game's own memory, it frees the place with the icon
constexpr uint32_t kPlaceClass = 0x66E0090;       // place: this table, +8 0x168, +0x10 x, y, z
const uint8_t kMakeIconCode[8] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC}, kDropIconCode[8] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x85, 0xD2, 0x74}, kAllocCode[6] = {0xBA, 0x10, 0, 0, 0, 0xE9};
bool g_stopsWork;                                 // the map can be followed and the functions above are what they should be

SRWLOCK g_stopLock = SRWLOCK_INIT;                // guards the next two; never held while calling the game
std::vector<Marker> g_stops;                      // in the order they are driven
float g_stopsGoal[2];                             // the waypoint they belong to
std::atomic<unsigned> g_stopsMade{0};              // counts the ends the player chose
std::atomic<bool> g_stopsRoute{false};            // there is a route of the player's: the list shows it, also when the end is all there is
std::vector<Marker> stopsNow() { AcquireSRWLockShared(&g_stopLock); std::vector<Marker> s = g_stops; ReleaseSRWLockShared(&g_stopLock); return s; }

const uint8_t* iconOf(uint32_t handle) {          // null when the game has removed it
    const uint8_t* pool = at<const uint8_t*>(g_base, kIconPool); if (!pool || at<uint32_t>(pool, 8) != kIconSize) return nullptr;
    const uint8_t *icons = at<const uint8_t*>(pool, 0), *taken = at<const uint8_t*>(pool, 0x28); const uint32_t i = handle >> 8;
    if (!icons || !taken || i >= at<uint32_t>(pool, 0xC) || at<uint32_t>(taken, i * 4) != ((handle & 0xFF) << 24 | 0xFFFFFF)) return nullptr;
    const uint8_t* p = icons + size_t(i) * kIconSize; return at<uint32_t>(p, kIconHandle) == handle && !p[kIconGoing] ? p : nullptr;
}
uint32_t makeStopIcon(const float at3[3]) {       // 0 when it did not work
    void* manager = at<void*>(g_base, kIconMaker); const uint8_t* kinds = at<const uint8_t*>(g_base, kIconKinds); if (!manager || !kinds) return 0;
    uint8_t* place = reinterpret_cast<uint8_t* (*)(size_t)>(g_base + kAlloc)(0x20); if (!place) return 0;
    memset(place, 0, 0x20); const void* table = g_base + kPlaceClass; const uint16_t what = 0x168; memcpy(place, &table, 8); memcpy(place + 8, &what, 2); memcpy(place + 0x10, at3, 12);
    const uint8_t* icon = reinterpret_cast<const uint8_t* (*)(void*, uint32_t, uint8_t**)>(g_base + kMakeIcon)(manager, at<uint32_t>(kinds, 0x118), &place);
    if (place) reinterpret_cast<void (*)(void*, int)>(at<void*>(table, 32))(place, 1);
    return icon ? at<uint32_t>(icon, kIconHandle) : 0;
}
void dropStopIcon(uint32_t handle) { if (iconOf(handle)) reinterpret_cast<void (*)(void*, uint32_t)>(g_base + kDropIcon)(at<void*>(g_base, kIconMaker), handle); }

// A click on an icon that is there already (a shop, ...) makes no pin: the game uses that icon as the waypoint and gives it a ring.
// A stop there keeps the icon too, and we give it the same ring. Such an icon is the game's: it is never removed.
constexpr uint32_t kRing = 0x3900F5CF;            // the style of a chosen icon
bool g_styles;                                    // the functions for icon styles are what they should be
bool hasStyle(const uint8_t* icon, uint32_t style) {
    const uint32_t n = at<uint32_t>(icon, 0x44), *list = at<const uint32_t*>(icon, 0x48); if (!list || n > 64) return false;
    for (uint32_t i = 0; i < n; i++) if (list[i] == style) return true;
    return false;
}
uint32_t waypointPoi() {                          // the icon the waypoint is on, 0 when it has a pin of its own
    const uint8_t *w = at<const uint8_t*>(g_base, kMarkerLists), *kinds = at<const uint8_t*>(g_base, kIconKinds); const uint8_t* icon = w ? at<const uint8_t*>(w, 8) : nullptr;
    if (!g_styles || !g_stopsWork || !kinds || !icon || icon[kIconGoing]) return 0;
    const uint32_t n = at<uint32_t>(icon, 0x44), *list = at<const uint32_t*>(icon, 0x48), h = at<uint32_t>(icon, kIconHandle);
    return n && n <= 64 && list && list[0] != at<uint32_t>(kinds, 0x118) && iconOf(h) == icon ? h : 0;
}
bool putOnIcon(uint32_t handle, const float at3[3]) {      // sets the waypoint on an icon, as a click on it does; there must be none now
    uint8_t* w = at<uint8_t*>(g_base, kMarkerLists); const uint8_t* icon = iconOf(handle);
    if (!g_styles || !g_stopsWork || !w || !icon || !(std::hypot(at<float>(icon, kIconPos) - at3[0], at<float>(icon, kIconPos + 4) - at3[1]) < 5)) return false;
    alignas(16) uint32_t target[16] = {handle, 0x1FFFF};     // an icon and no thing in the world; the rest 0: the game then leaves the icon alone when the waypoint goes
    reinterpret_cast<void (*)(void*, const float*, float, void*)>(g_base + kSetWaypoint)(w, at3, at3[2], target); return true;
}

// Takes away the stops for which `which` is true, and says how many.
template <class F> int dropStops(F which) {
    std::vector<Marker> gone; AcquireSRWLockExclusive(&g_stopLock);
    for (size_t i = 0; i < g_stops.size();) if (which(g_stops[i])) { gone.push_back(g_stops[i]); g_stops.erase(g_stops.begin() + i); } else i++;
    ReleaseSRWLockExclusive(&g_stopLock);
    for (const Marker& m : gone) if (!m.poi) dropStopIcon(m.handle);          // the ring goes in showNextStop
    return int(gone.size());
}
int clearStops() { return dropStops([](const Marker&) { return true; }); }

bool waypointAt(float at3[3]) {                   // the player's waypoint, from the game's own memory: also with the map open
    const uint8_t* w = at<const uint8_t*>(g_base, kMarkerLists); const uint8_t* icon = w ? at<const uint8_t*>(w, 8) : nullptr;
    if (!icon || icon[kIconGoing]) return false;
    memcpy(at3, icon + kIconPos, 12);                                             // a new icon gets its place a frame later, the waypoint itself has it at once
    if (at<uint32_t>(w, 0x10) == kPlace) memcpy(at3, w + 0x14, 8);
    return std::isfinite(at3[0]) && std::isfinite(at3[1]) && std::isfinite(at3[2]);
}

// Every pin we make has the colour of its number, the script uses the same ones in its list. The end keeps the game's turquoise.
// The game has no way to take a colour away again, so its own icons are left as they are.
constexpr uint32_t kColour = 0x2A577E0;           // void(icon, 0xAABBGGRR); begins like the styles below
const uint32_t kColours[8] = {0xFF2ED2FF, 0xFF1A82FF, 0xFF3C3CF0, 0xFFC864FF, 0xFFFF5AA0, 0xFFFF7D41, 0xFF5AC85A, 0xFFF5F5F5};      // yellow, orange, red, pink, purple, blue, green, white
bool g_colours;
void pinChanged(uint32_t old, uint32_t pin);      // the stop has another icon now, in markers.h
void colourStops(const std::vector<Marker>& stops) {
    static std::vector<std::pair<uint32_t, uint64_t>> asked; const uint64_t now = GetTickCount64(); if (!g_colours) return;      // the game may do it a frame later
    for (size_t i = 0; i < asked.size();) if (now - asked[i].second >= 300) asked.erase(asked.begin() + i); else i++;
    for (Marker m : stops) {
        const uint8_t* icon = m.poi || m.n < 1 ? nullptr : iconOf(m.handle); if (!icon) continue;
        const uint32_t colour = kColours[(m.n - 1) % 8]; const uint8_t* own = at<const uint8_t*>(icon, 0x120);      // +0x10 the colour, +0x14 1: not one of the game's palette
        if (own && own[0x14] == 1 && at<uint32_t>(own, 0x10) != colour) {          // another number now: the game would store the colour but not draw the pin again, so it gets a new pin
            const float at3[3] = {m.x, m.y, m.z}; const uint32_t pin = makeStopIcon(at3); if (!pin) continue;
            pinChanged(m.handle, pin); dropStopIcon(m.handle); m.handle = pin; icon = iconOf(pin); if (!icon) continue;
            own = at<const uint8_t*>(icon, 0x120);
        }
        bool wait = own && own[0x14] == 1 && at<uint32_t>(own, 0x10) == colour; for (auto& a : asked) wait |= a.first == m.handle; if (wait) continue;
        asked.push_back({m.handle, now}); reinterpret_cast<void (*)(const void*, uint32_t)>(g_base + kColour)(icon, colour);
    }
}

// The line to a stop on an icon of the game's own, and its dot in the lists, have the colour of that icon (a setting), else of the stop's number.
constexpr uint32_t kIconPaint = 0xF0;             // 0xAABBGGRR: the drawing in the icon, then its background
constexpr uint32_t kIconPicture = 0x100;          // joaat of the name of its picture
struct Tint { uint32_t key, colour; IconLook look; };      // icon handle, 0 for the end; colour 0: the usual one
SRWLOCK g_tintLock = SRWLOCK_INIT; std::vector<Tint> g_tints;
uint32_t iconTint(const uint8_t* icon) {          // 0: grey or black, nothing to see on the map
    for (int k : {1, 0}) {                        // the background, or the drawing when that is black
        const uint32_t c = at<uint32_t>(icon, kIconPaint + k * 4); const int r = c & 0xFF, g = c >> 8 & 0xFF, b = c >> 16 & 0xFF, top = std::max(r, std::max(g, b)), low = std::min(r, std::min(g, b));
        if (top >= 0xC0 || (top >= 0x60 && top - low >= 0x30)) return c | 0xFF000000;
    }
    return 0;
}
// The icon the end is on. On arrival the game takes the waypoint away, and the lists show the route a moment longer: the end keeps its icon and name then.
uint32_t endPoi() {
    static std::atomic<uint32_t> last{0}; const uint32_t now = waypointPoi(); if (now) { last = now; return now; }
    float is[3]; const uint32_t h = g_step && g_endIcon ? g_endIcon : waypointAt(is) ? 0 : last.load(); const uint8_t* i = h ? iconOf(h) : nullptr;      // a waypoint without an icon has none
    return i && std::hypot(at<float>(i, kIconPos) - g_stopsGoal[0], at<float>(i, kIconPos + 4) - g_stopsGoal[1]) < 5 ? h : 0;
}
void readTints(const std::vector<Marker>& stops) {      // in the tick and the map's update; the drawing threads only take what is here
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.iconColours; ReleaseSRWLockShared(&g_cfgLock);
    std::vector<Tint> v; auto add = [&](uint32_t key, const uint8_t* icon) { if (icon) v.push_back({key, on ? iconTint(icon) : 0, {at<uint32_t>(icon, kIconPicture), at<uint32_t>(icon, kIconPaint) & 0xFFFFFF, at<uint32_t>(icon, kIconPaint + 4) & 0xFFFFFF}}); };
    for (const Marker& m : stops) if (m.poi) add(m.handle, iconOf(m.handle));
    const uint32_t end = endPoi();
    if (end) add(0, iconOf(end));
    AcquireSRWLockExclusive(&g_tintLock); g_tints = v; ReleaseSRWLockExclusive(&g_tintLock);
}
uint32_t tintOf(uint32_t handle, int n) {         // 0xAABBGGRR; 0 for an end with the game's own turquoise
    uint32_t c = handle ? kColours[(n > 0 ? n - 1 : 0) % 8] : 0;
    AcquireSRWLockShared(&g_tintLock); for (const Tint& t : g_tints) if (t.key == handle && t.colour) c = t.colour; ReleaseSRWLockShared(&g_tintLock); return c;
}
IconLook lookOf(uint32_t handle) {                // of the map icon a stop is on; sprite 0: on none
    IconLook k; AcquireSRWLockShared(&g_tintLock); for (const Tint& t : g_tints) if (t.key == handle) k = t.look; ReleaseSRWLockShared(&g_tintLock); return k;
}

// On the minimap all stops are shown or only the next one, a setting; on the map always all of them and the waypoint: the others get the game's own style for that.
constexpr uint32_t kMapOnly = 0xB170E8AF;         // joaat("BLIP_MODIFIER_PAUSE_MAP_ONLY")
constexpr uint32_t kAddStyle = 0xC1BB10, kTakeStyle = 0x17F70E0;      // void(icon, style)
const uint8_t kStyleCode[8] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8A, 0x81};        // both begin like this
void showNextStop(bool on) {
    static std::atomic_flag busy = ATOMIC_FLAG_INIT; static std::vector<uint32_t> hidden; if (busy.test_and_set()) return;      // the tick and the map both come here
    const uint8_t* w = at<const uint8_t*>(g_base, kMarkerLists); const uint8_t* waypoint = w ? at<const uint8_t*>(w, 8) : nullptr; if (waypoint && waypoint[kIconGoing]) waypoint = nullptr;
    const uint32_t own = waypoint ? at<uint32_t>(waypoint, kIconHandle) : 0; auto find = [&](uint32_t h) { return h == own ? waypoint : iconOf(h); };
    std::vector<uint32_t> want; colourStops(stopsNow()); const std::vector<Marker> stops = stopsNow(); readTints(stops);
    AcquireSRWLockShared(&g_cfgLock); const bool all = g_cfg.minimapStops; ReleaseSRWLockShared(&g_cfgLock);
    if (on && !all && own && !stops.empty()) { want.push_back(own); for (size_t i = 1; i < stops.size(); i++) want.push_back(stops[i].handle); }
    auto in = [](const std::vector<uint32_t>& v, uint32_t h) { for (uint32_t x : v) if (x == h) return true; return false; };
    auto style = [&](uint32_t h, uint32_t function, uint32_t what = kMapOnly) { if (const uint8_t* icon = find(h)) reinterpret_cast<void (*)(const void*, uint32_t)>(g_base + function)(icon, what); };
    for (uint32_t h : hidden) if (!in(want, h)) style(h, kTakeStyle);
    for (uint32_t h : want) if (!in(hidden, h)) style(h, kAddStyle);
    hidden = want;
    static std::vector<std::pair<uint32_t, uint64_t>> ringed; std::vector<uint32_t> rings; const uint64_t now = GetTickCount64();      // the icons we gave a ring, and when
    for (const Marker& m : stops) if (m.poi) rings.push_back(m.handle);
    if (own && own == g_endIcon) rings.push_back(own);
    for (size_t i = 0; i < ringed.size();) if (!in(rings, ringed[i].first)) { if (ringed[i].first != own) style(ringed[i].first, kTakeStyle, kRing); ringed.erase(ringed.begin() + i); } else i++;      // on the waypoint it is the game's own
    for (uint32_t h : rings) {                                                    // the game takes its ring off when the waypoint leaves, maybe a frame later
        const uint8_t* icon = find(h); if (!icon) continue;
        std::pair<uint32_t, uint64_t>* r = nullptr; for (auto& x : ringed) if (x.first == h) r = &x;
        if (hasStyle(icon, kRing)) { if (r) r->second = 0; else ringed.push_back({h, 0}); continue; }
        if (r && now - r->second < 300) continue;                                  // asked for just now
        if (r) r->second = now; else ringed.push_back({h, now});
        style(h, kAddStyle, kRing);
    }
    busy.clear();
}

// The player pressed on the map: `run` lets the game handle it. True when it is settled, false when the game is not ready for it yet.
template <class Run> bool stopClick(uint8_t* cursor, bool key, const Config& c, Run run) {
    const uint32_t hover = at<uint32_t>(cursor, 0x7C);
    for (const Marker& m : stopsNow()) if (hover && m.handle == hover) {          // on a stop: only that one goes
        cursor[0xB1] = 0; run(); dropStops([&](const Marker& o) { return o == m; });
        AcquireSRWLockExclusive(&g_stopLock); for (Marker& o : g_stops) if (o.n > m.n) o.n--; ReleaseSRWLockExclusive(&g_stopLock);      // the later ones move up
        say("GpsTools: stop at %.0f, %.0f removed on the map", m.x, m.y); return true;
    }
    float was[3], is[3]; const bool had = waypointAt(was), add = had && c.enabled && !g_base[kMissionFlag] && (key || !c.holdKey);
    const uint8_t* w = at<const uint8_t*>(g_base, kMarkerLists); const bool own = had && hover == at<uint32_t>(at<const uint8_t*>(w, 8), kIconHandle);
    if (add && !own && stopsNow().size() >= kMaxStops) { cursor[0xB1] = 0; run(); say("GpsTools: no more than %zu stops", kMaxStops); return true; }
    const uint32_t poi = add ? waypointPoi() : 0;
    run();
    if (cursor[0xB1]) return false;
    if (!waypointAt(is)) return true;                                             // deleted: clearHook has cleared up, or the tick will
    if (had && std::hypot(is[0] - was[0], is[1] - was[1]) < 1) return true;
    const bool there = poi && iconOf(poi); uint32_t icon = !add ? 0 : there ? poi : makeStopIcon(was);
    if (!add) { clearStops(); g_stopsRoute = false; }                                                       // an ordinary click starts a new route
    else if (!icon) say("GpsTools: the game made no icon for the stop at %.0f, %.0f, left out", was[0], was[1]);
    g_stopsMade++; AcquireSRWLockExclusive(&g_stopLock); memcpy(g_stopsGoal, is, 8); const int number = g_stops.empty() ? 1 : g_stops.back().n + 1; if (icon) g_stops.push_back({icon, was[0], was[1], there, was[2], number}); ReleaseSRWLockExclusive(&g_stopLock);
    if (icon) say("GpsTools: stop %d at %.0f, %.0f%s, the route now ends at %.0f, %.0f", number, was[0], was[1], there ? " on an icon of the map" : "", is[0], is[1]);
    return true;
}
