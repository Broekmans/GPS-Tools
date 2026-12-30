// The finder in the window on the open map: the nearest gun store, gas station and so on. It only knows the icons that are on the player's own map:
// the game makes the icon of a shop when the player discovers it. Those icons are read, never changed.
// Included by maplist.h only. All of it runs in the map's own update, but for nearestByRoad: that needs the roads, so the route search does it.
#pragma once
#include "findlist.h"
#include "along.h"

constexpr uint32_t kHidden = 0xB946AEF0;          // joaat("BLIP_MODIFIER_HIDDEN"): the game has the icon but does not show it
constexpr float kAlongFar = 750;                  // so many metres beside the route is still along it
constexpr size_t kFindBest = 5;                   // so many of the nearest as the crow flies are measured by road
struct FoundPlace { int kind; Marker at; IconLook look; Beside by = {1e9f, 0}; };
struct FindRow { int kind; std::string place; float x, y, far_; IconLook look; bool none; bool away = false; float extra = -1; };      // extra: seconds of driving more to go past it, -1: not known (yet).      // none: the route goes there already, there is nothing to add; away: along the route there is none, this is the one that comes closest
struct { std::vector<FoundPlace> all; std::vector<uint32_t> tried, chosen; std::vector<Marker> asked; SavedRoute route; int last = -1; uint64_t next = 0, since = 0, line = 0; bool along = false, drawn = false; size_t before = 0; SavedRoute lineOf; } g_find;      // tried: chosen before, a click goes on to the next one; chosen: by the finder, of any kind, since the map was opened
SRWLOCK g_findLock = SRWLOCK_INIT; std::vector<Marker> g_findAsked; std::vector<Marker> g_findRoute; size_t g_findBefore; int g_findAnswer = -1;      // guarded by the lock: for the search, and its answer

// An icon that is there because of another mod: it has a name, but not one of the game's. Missions, strangers and activities whose texts are not loaded now have a title elsewhere, or a picture that says so.
bool addedByMod(const uint8_t* icon, uint32_t handle) {
    static std::vector<std::pair<uint64_t, bool>> known; static uint64_t since; const uint64_t now = GetTickCount64(); if (now - since > 60000) { known.clear(); since = now; }      // the game loads and unloads texts
    const uint32_t name = at<uint32_t>(icon, kIconName), picture = at<uint32_t>(icon, kIconPicture), sprite = at<uint32_t>(icon, kIconSprite); const uint8_t* kinds = at<const uint8_t*>(g_base, kIconKinds);
    if (!name || !picture || sprite == kWaypointSprite || sprite == kMarkerSprite || picture == 0x682549AA || !kinds || !at<const uint32_t*>(icon, 0x48) || at<const uint32_t*>(icon, 0x48)[0] == at<uint32_t>(kinds, 0x118)) return false;      // a pin; the player's vehicle
    for (const Marker& m : stopsNow()) if (m.handle == handle && !m.poi) return false;
    const uint64_t key = uint64_t(picture) << 32 | name; for (auto& k : known) if (k.first == key) return k.second;      // both: a mission can have the name of a shop
    const int own = inGameTexts(name); if (own < 0) return false;      // not known now, asked again next time
    const bool is = !own && !titleOf(name) && !progressTitle(name) && gameText(picture).compare(0, 12, "Mission Blip"); known.push_back({key, is});
    return is;
}
void readPlaces() {                               // twice a second, while the finder is open
    const uint64_t now = GetTickCount64(); if (now < g_find.next) return;
    g_find.next = now + 500; g_find.all.clear();
    const uint8_t* pool = at<const uint8_t*>(g_base, kIconPool); if (!g_styles || !pool || at<uint32_t>(pool, 8) != kIconSize) return;
    const uint8_t *icons = at<const uint8_t*>(pool, 0), *taken = at<const uint8_t*>(pool, 0x28); const uint32_t n = at<uint32_t>(pool, 0xC); if (!icons || !taken || n > 20000) return; int added = 0; static bool told;
    for (uint32_t i = 0; i < n; i++) {
        if ((at<uint32_t>(taken, i * 4) & 0xFFFFFF) != 0xFFFFFF) continue;      // a free place: its memory may not be there at all
        const uint8_t* p = icons + size_t(i) * kIconSize; int kind = kindOf(at<uint32_t>(p, kIconPicture));
        const uint32_t h = at<uint32_t>(p, kIconHandle), styles = at<uint32_t>(p, 0x44); const float x = at<float>(p, kIconPos), y = at<float>(p, kIconPos + 4);
        if (h >> 8 != i || iconOf(h) != p || !at<uint32_t>(p, kIconSprite) || !styles || styles > 64 || hasStyle(p, kHidden) || !std::isfinite(x) || !std::isfinite(y) || std::hypot(x, y) < 1) continue;      // without a sprite, at 0, 0: the game's example of that kind
        if (kind < 0) { if (!addedByMod(p, h)) continue; added++; kind = int(kPlaceKinds.size()) - 1; }
        g_find.all.push_back({kind, {h, x, y, true, at<float>(p, kIconPos + 8), 0}, {at<uint32_t>(p, kIconPicture), at<uint32_t>(p, kIconPaint) & 0xFFFFFF, at<uint32_t>(p, kIconPaint + 4) & 0xFFFFFF}});
    }
    if (added && !told) { told = true; say("GpsTools: %d icons on the map were added by other mods", added); }      // once: there can be thousands
}
// Along the route: how far every place is beside the line. That is the game's own route line; when there is none, on foot or while it is made, straight from stop to stop.
void placesBeside(const std::vector<Marker>& here, const float me[2]) {
    SavedRoute is; for (const Marker& m : here) is.places.push_back({m.x, m.y, m.z, m.poi}); if (g_find.line == g_find.next && sameRoute(is, g_find.lineOf)) return;      // once for every time the places are read
    g_find.line = g_find.next; g_find.lineOf = is; std::vector<Dir> p;
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr;
    if (slot && slot[kSlotType] == 4) {
        const uint32_t n = at<uint32_t>(slot, 0x10); std::vector<float> q; if (n >= 2 && n <= 2560) { q.resize(size_t(n) * 4); memcpy(q.data(), slot + 0xA0, q.size() * 4); }
        const bool whole = q.size() && at<uint32_t>(slot, 0x10) == n && !memcmp(q.data(), slot + 0xA0, 16) && (n == 2560 || std::hypot(q[n * 4 - 4] - here.back().x, q[n * 4 - 3] - here.back().y) < 300);
        if (whole) for (uint32_t i = 0; i < n; i++) { if (!std::isfinite(q[i * 4]) || !std::isfinite(q[i * 4 + 1])) { p.clear(); break; } p.push_back({q[i * 4], q[i * 4 + 1]}); }
    }
    g_find.drawn = !p.empty(); if (p.empty()) { p.push_back({me[0], me[1]}); for (const Marker& o : here) p.push_back({o.x, o.y}); }
    const RouteLine line(p); for (FoundPlace& f : g_find.all) f.by = line.beside(f.at.x, f.at.y);
}
bool alongFits(const FoundPlace& f) { return f.by.off < (g_find.drawn ? kAlongFar : 2 * kAlongFar); }
bool inRoute(const FoundPlace& f, const std::vector<Marker>& here) { for (const Marker& m : here) if (std::hypot(m.x - f.at.x, m.y - f.at.y) < 3) return true; return false; }
// What a place along the route costs. That needs the roads, so the search measures it, once for every route and every set of places.
bool tripLeft(const float end[2], size_t stops, const float* me, float& metres, float& seconds, bool& more);      // in triptotal.h
struct Extra { float x, y, metres; bool known; };
struct { std::vector<Dir> route; std::vector<Extra> places; bool wanted = false; int asked = 0; uint64_t since = 0; } g_extra;      // guarded by g_findLock. route: the player first; wanted: for the search
constexpr float kExtraFar = 150;                  // the player may move so far before the answers are too old
bool sameTrip(const std::vector<Dir>& a, const std::vector<Dir>& b) { if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); i++) if (std::hypot(a[i].x - b[i].x, a[i].y - b[i].y) > (i ? 1 : kExtraFar)) return false; return true; }
void extraFor(std::vector<FindRow>& rows, const std::vector<Marker>& here, const float me[2]) {
    std::vector<Dir> route{{me[0], me[1]}}; for (const Marker& m : here) route.push_back({m.x, m.y}); const uint64_t now = GetTickCount64(); bool ask = false;
    float all = 0, seconds = 0; bool more = false; const float end[2] = {here.back().x, here.back().y}; const float pace = tripLeft(end, here.size() - 1, nullptr, all, seconds, more) && seconds > 0 ? all / seconds : 14;
    AcquireSRWLockExclusive(&g_findLock);
    if (!sameTrip(route, g_extra.route)) { g_extra.route = route; g_extra.places.clear(); g_extra.wanted = false; g_extra.asked = 0; g_extra.since = now; }
    bool missing = false; for (FindRow& r : rows) if (!r.none) {
        const Extra* is = nullptr; for (const Extra& e : g_extra.places) if (std::hypot(e.x - r.x, e.y - r.y) < 1) is = &e;
        if (is && is->known) { if (is->metres >= 0) r.extra = is->metres / pace; } else missing = true;
    }
    // Asking has the route drawn again, and while its line is gone other places seem close: only with the line there, not at once after a change, and not for ever.
    if (missing && g_find.drawn && !g_step && now - g_extra.since > (g_extra.asked ? 2500 : 300) && g_extra.asked < 4) {
        for (const FindRow& r : rows) if (!r.none) { bool in = false; for (const Extra& e : g_extra.places) in |= std::hypot(e.x - r.x, e.y - r.y) < 1; if (!in) g_extra.places.push_back({r.x, r.y, -1, false}); }
        g_extra.wanted = ask = true; g_extra.asked++; g_extra.since = now;
    }
    ReleaseSRWLockExclusive(&g_findLock);
    if (ask) g_drawAgain = true;      // has the route searched again, the same one; the answer comes with it
}
// The search's part.
void extraByRoad(World& w) {
    AcquireSRWLockExclusive(&g_findLock); std::vector<Dir> all, places; if (g_extra.wanted) { all = g_extra.route; for (const Extra& e : g_extra.places) if (!e.known) places.push_back({e.x, e.y}); g_extra.wanted = false; } const std::vector<Dir> route = all; ReleaseSRWLockExclusive(&g_findLock); if (places.empty()) return;
    const uint64_t t0 = GetTickCount64(); all.insert(all.end(), places.begin(), places.end()); const std::vector<float> metres = extraOf(Router::roadLengths(w, all), route.size() - 1);
    std::string t; for (float m : metres) t += (t.empty() ? "" : ", ") + std::to_string(int(m)); say("GpsTools: extra metres past %zu places along the route: %s (%llu ms)", places.size(), t.c_str(), (unsigned long long)(GetTickCount64() - t0));
    AcquireSRWLockExclusive(&g_findLock); if (sameTrip(route, g_extra.route)) for (size_t i = 0; i < places.size(); i++) for (Extra& e : g_extra.places) if (e.x == places[i].x && e.y == places[i].y) { e.metres = metres[i]; e.known = true; } ReleaseSRWLockExclusive(&g_findLock);
}
std::string extraText(float seconds) { return seconds < 45 ? "+<1 min" : "+" + std::to_string(int(seconds / 60 + 0.5f)) + " min"; }
std::vector<FindRow> alongRows(const std::vector<Marker>& here, const float me[2]) {
    readPlaces(); placesBeside(here, me); std::vector<FindRow> rows;
    for (int k = 0; k < int(kPlaceKinds.size()); k++) {
        const FoundPlace *best = nullptr, *is = nullptr; for (const FoundPlace& f : g_find.all) if (f.kind == k) { if (inRoute(f, here)) { is = &f; continue; } if (!best || f.by.off < best->by.off) best = &f; }
        if (const FoundPlace* f = is ? is : best) rows.push_back({k, findName(f->at.x, f->at.y, f->at.handle), f->at.x, f->at.y, is ? 0 : f->by.off, f->look, is || !alongFits(*f), !is && !alongFits(*f)});
    }
    extraFor(rows, here, me); return rows;
}
// Of one kind, the nearest first; without the places of the route, and without the ones that were tried while there are others.
std::vector<FoundPlace> nearestOf(int kind, const std::vector<Marker>& here, const float me[2]) {
    std::vector<FoundPlace> fresh, again;
    for (const FoundPlace& f : g_find.all) {
        if (f.kind != kind) continue;
        bool in = false; for (const Marker& m : here) in |= std::hypot(m.x - f.at.x, m.y - f.at.y) < 3; if (in) continue;
        bool tried = false; for (uint32_t h : g_find.tried) tried |= h == f.at.handle; (tried ? again : fresh).push_back(f);
    }
    std::vector<FoundPlace>& v = fresh.empty() ? again : fresh; auto far_ = [&](const FoundPlace& f) { return std::hypot(f.at.x - me[0], f.at.y - me[1]); };
    std::sort(v.begin(), v.end(), [&](const FoundPlace& a, const FoundPlace& b) { return far_(a) < far_(b); }); return v;
}
// The kinds that were chosen twice or more come first, the most chosen one at the top. Counted in memory only; the order changes when the map is opened again, never under the mouse.
int g_chosen[64], g_chosenOrder[64];
void favouritesFirst(std::vector<FindRow>& rows) {
    auto times = [](const FindRow& r) { const int n = r.kind < 64 ? g_chosenOrder[r.kind] : 0; return n > 1 ? n : 0; };
    std::stable_sort(rows.begin(), rows.end(), [&](const FindRow& a, const FindRow& b) { return times(a) > times(b); });
}
std::vector<FindRow> findRows(const std::vector<Marker>& here, const float me[2]) {
    readPlaces(); std::vector<FindRow> rows; auto inRoute = [&](const FoundPlace& f) { for (const Marker& m : here) if (std::hypot(m.x - f.at.x, m.y - f.at.y) < 3) return true; return false; };
    for (int k = 0; k < int(kPlaceKinds.size()); k++) {
        // A route with stops that has the nearest one, or the one the finder took: that is it. Without this a second click on the plus would put one that is far away before it.
        if (here.size() > 1) {
            const FoundPlace *near_ = nullptr, *is = nullptr; float least = 1e9f; for (const FoundPlace& f : g_find.all) if (f.kind == k) { const float d = std::hypot(f.at.x - me[0], f.at.y - me[1]); if (d < least) { least = d; near_ = &f; } if (!is && inRoute(f) && std::find(g_find.chosen.begin(), g_find.chosen.end(), f.at.handle) != g_find.chosen.end()) is = &f; }
            if (!is && near_ && inRoute(*near_)) is = near_;
            if (is) { rows.push_back({k, findName(is->at.x, is->at.y, is->at.handle), is->at.x, is->at.y, 0, is->look, true}); continue; }
        }
        const std::vector<FoundPlace> v = nearestOf(k, here, me);
        if (!v.empty()) { const Marker& m = v[0].at; rows.push_back({k, findName(m.x, m.y, m.handle), m.x, m.y, std::hypot(m.x - me[0], m.y - me[1]), v[0].look, false}); continue; }
        for (const FoundPlace& f : g_find.all) if (f.kind == k) { rows.push_back({k, findName(f.at.x, f.at.y, f.at.handle), f.at.x, f.at.y, 0, f.look, true}); break; }
    }
    favouritesFirst(rows); return rows;
}
bool findBusy() { return g_find.since != 0; }     // the route is there, but may still change to one that is nearer by road
// A click: the route goes to the nearest one, or past it first and then on as it was. Then the search says which one is nearest by road.
void findPlace(int kind, bool add, const std::vector<Marker>& here, const float me[2]) {
    if (kind < 64 && kind != g_find.last) g_chosen[kind]++;
    if (kind != g_find.last) { g_find.tried.clear(); g_find.last = kind; }
    std::vector<FoundPlace> v = nearestOf(kind, here, me); if (v.empty() || (add && here.size() > kMaxStops)) return;
    if (v.size() > kFindBest) v.resize(kFindBest);
    g_find.asked.clear(); for (const FoundPlace& f : v) g_find.asked.push_back(f.at);
    const Marker& m = v[0].at; g_find.route = {kPlaceKinds[kind].name, {{m.x, m.y, m.z, true}}}; if (add) for (const Marker& o : here) g_find.route.places.push_back({o.x, o.y, o.z, o.poi});
    AcquireSRWLockExclusive(&g_findLock); g_findAsked = g_find.asked; g_findRoute.clear(); g_findAnswer = -1; ReleaseSRWLockExclusive(&g_findLock); g_find.along = false;
    if (loadRoute(g_find.route, add ? "nearest place added as the first stop" : "nearest place found")) g_find.since = GetTickCount64();
}
// The same along the route: in between the stops, where it lies on the way.
void findAlong(int kind, const std::vector<Marker>& here, const float me[2]) {
    readPlaces(); placesBeside(here, me); if (here.empty() || here.size() > kMaxStops) return;
    std::vector<FoundPlace> v; for (const FoundPlace& f : g_find.all) if (f.kind == kind && alongFits(f) && !inRoute(f, here)) v.push_back(f);
    if (v.empty()) return;
    std::sort(v.begin(), v.end(), [](const FoundPlace& a, const FoundPlace& b) { return a.by.off < b.by.off; }); if (v.size() > kFindBest) v.resize(kFindBest);
    std::vector<Dir> p{{me[0], me[1]}}, route; for (const Marker& o : here) { p.push_back({o.x, o.y}); route.push_back({o.x, o.y}); }
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr; if (g_find.drawn && slot) { const uint32_t n = std::min<uint32_t>(2560, at<uint32_t>(slot, 0x10)); if (n >= 2) { p.clear(); for (uint32_t i = 0; i < n; i++) p.push_back({at<float>(slot, 0xA0 + i * 16), at<float>(slot, 0xA4 + i * 16)}); } }
    g_find.last = -1; g_find.tried.clear(); g_find.asked.clear(); for (const FoundPlace& f : v) g_find.asked.push_back(f.at);
    g_find.before = RouteLine(p).turnOf(v[0].by.along, route); g_find.route = {kPlaceKinds[kind].name, {}}; for (const Marker& o : here) g_find.route.places.push_back({o.x, o.y, o.z, o.poi});
    const Marker& a = v[0].at; g_find.route.places.insert(g_find.route.places.begin() + g_find.before, {a.x, a.y, a.z, true}); g_find.along = true;
    AcquireSRWLockExclusive(&g_findLock); g_findAsked = g_find.asked; g_findRoute = here; g_findBefore = g_find.before; g_findAnswer = -1; ReleaseSRWLockExclusive(&g_findLock);
    if (loadRoute(g_find.route, "place along the route added")) g_find.since = GetTickCount64();
}
// The search's part. `from`: where the player is.
void nearestByRoad(World& w, const float from[2]) {
    AcquireSRWLockExclusive(&g_findLock); std::vector<Marker> v; if (g_findAnswer < 0) v = g_findAsked; const std::vector<Marker> route = g_findRoute; ReleaseSRWLockExclusive(&g_findLock); if (v.empty()) return;
    if (!route.empty()) {
        std::vector<Dir> all{{from[0], from[1]}}; for (const Marker& m : route) all.push_back({m.x, m.y}); for (const Marker& m : v) all.push_back({m.x, m.y});
        const Detour o = leastDetour(Router::roadLengths(w, all), route.size()); if (o.which >= 0) say("GpsTools: number %d of the %zu places along the route is the least detour, %.0f m, before place %zu of %zu", o.which + 1, v.size(), o.extra, o.before + 1, route.size());
        AcquireSRWLockExclusive(&g_findLock); if (g_findAsked.size() == v.size() && g_findAsked[0] == v[0] && g_findRoute.size() == route.size()) { g_findAnswer = std::max(0, o.which); if (o.which >= 0) g_findBefore = o.before; } ReleaseSRWLockExclusive(&g_findLock); return;
    }
    int best = 0; std::vector<Dir> places{{from[0], from[1]}}; for (const Marker& m : v) places.push_back({m.x, m.y});
    if (v.size() > 1) { const auto d = Router::roadLengths(w, places, 1); for (int i = 1; i < int(v.size()); i++) if (d[0][i + 1] < d[0][best + 1] - 50) best = i; say("GpsTools: number %d of the %zu nearest places is the nearest by road, %.0f m; the first is %.0f m", best + 1, v.size(), d[0][best + 1], d[0][1]); }
    AcquireSRWLockExclusive(&g_findLock); if (g_findAsked.size() == v.size() && g_findAsked[0] == v[0]) g_findAnswer = best; ReleaseSRWLockExclusive(&g_findLock);
}
void lookAt(float x, float y);
void findFrame(const std::vector<Marker>& here, bool opened) { if (opened) memcpy(g_chosenOrder, g_chosen, sizeof g_chosen);      // takes the answer
    if (opened) { g_find.tried.clear(); g_find.chosen.clear(); g_find.last = -1; g_find.next = 0; g_find.since = 0; }
    if (!g_find.since) return;
    AcquireSRWLockShared(&g_findLock); const int answer = g_findAnswer; const size_t before = g_findBefore; ReleaseSRWLockShared(&g_findLock); if (answer < 0 && GetTickCount64() - g_find.since < 1500) return;
    AcquireSRWLockExclusive(&g_findLock); g_findAsked.clear(); ReleaseSRWLockExclusive(&g_findLock); g_find.since = 0;
    SavedRoute is; for (const Marker& m : here) is.places.push_back({m.x, m.y, m.z, m.poi}); if (!sameRoute(is, g_find.route)) return;      // changed by the player in the meantime
    const Marker m = g_find.asked[answer > 0 ? answer : 0]; if (g_find.along) { if (answer > 0 || (answer == 0 && before != g_find.before)) { auto& v = g_find.route.places; v.erase(v.begin() + g_find.before); v.insert(v.begin() + std::min(before, v.size() - 1), {m.x, m.y, m.z, true}); loadRoute(g_find.route, "this one is less of a detour"); } }
    else if (answer > 0) { g_find.route.places[0] = {m.x, m.y, m.z, true}; loadRoute(g_find.route, "another one is nearer by road"); }
    g_find.tried.push_back(m.handle); g_find.chosen.push_back(m.handle); lookAt(m.x, m.y);
}
