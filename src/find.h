// The finder in the window on the open map: the nearest gun store, gas station and so on. It only knows the icons that are on the player's own map:
// the game makes the icon of a shop when the player discovers it. Those icons are read, never changed.
// Included by maplist.h only. All of it runs in the map's own update, but for nearestByRoad: that needs the roads, so the route search does it.
#pragma once
#include "findlist.h"

constexpr uint32_t kHidden = 0xB946AEF0;          // joaat("BLIP_MODIFIER_HIDDEN"): the game has the icon but does not show it
constexpr size_t kFindBest = 5;                   // so many of the nearest as the crow flies are measured by road
struct FoundPlace { int kind; Marker at; IconLook look; };
struct FindRow { int kind; std::string place; float x, y, far_; IconLook look; bool none; };      // none: the route goes there already, there is nothing to add
struct { std::vector<FoundPlace> all; std::vector<uint32_t> tried, chosen; std::vector<Marker> asked; SavedRoute route; int last = -1; uint64_t next = 0, since = 0; } g_find;      // tried: chosen before, a click goes on to the next one; chosen: by the finder, of any kind, since the map was opened
SRWLOCK g_findLock = SRWLOCK_INIT; std::vector<Marker> g_findAsked; int g_findAnswer = -1;      // guarded by the lock: for the search, and its answer

// An icon that is there because of another mod: it has a name, but not one of the game's. Missions, strangers and activities whose texts are not loaded now have a title elsewhere, or a picture that says so.
bool addedByMod(const uint8_t* icon, uint32_t handle) {
    static std::vector<std::pair<uint64_t, bool>> known; static uint64_t since; const uint64_t now = GetTickCount64(); if (now - since > 60000) { known.clear(); since = now; }      // the game loads and unloads texts
    const uint32_t name = at<uint32_t>(icon, kIconName), picture = at<uint32_t>(icon, kIconPicture), sprite = at<uint32_t>(icon, kIconSprite); const uint8_t* kinds = at<const uint8_t*>(g_base, kIconKinds);
    if (!name || !picture || sprite == kWaypointSprite || sprite == kMarkerSprite || picture == 0x682549AA || !kinds || !at<const uint32_t*>(icon, 0x48) || at<const uint32_t*>(icon, 0x48)[0] == at<uint32_t>(kinds, 0x118)) return false;      // a pin; the player's vehicle
    for (const Marker& m : stopsNow()) if (m.handle == handle && !m.poi) return false;
    const uint64_t key = uint64_t(picture) << 32 | name; for (auto& k : known) if (k.first == key) return k.second;      // both: a mission can have the name of a shop
    const int own = inGameTexts(name); if (own < 0) return false;      // not known now, asked again next time
    const bool is = !own && !titleOf(name) && !progressTitle(name) && gameText(picture).compare(0, 12, "Mission Blip"); known.push_back({key, is});
    if (is) say("GpsTools: the place at %.0f, %.0f was added by a mod, picture %08X", at<float>(icon, kIconPos), at<float>(icon, kIconPos + 4), picture);
    return is;
}
void readPlaces() {                               // twice a second, while the finder is open
    const uint64_t now = GetTickCount64(); if (now < g_find.next) return;
    g_find.next = now + 500; g_find.all.clear();
    const uint8_t* pool = at<const uint8_t*>(g_base, kIconPool); if (!g_styles || !pool || at<uint32_t>(pool, 8) != kIconSize) return;
    const uint8_t* icons = at<const uint8_t*>(pool, 0); const uint32_t n = at<uint32_t>(pool, 0xC); if (!icons || n > 20000) return;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t* p = icons + size_t(i) * kIconSize; int kind = kindOf(at<uint32_t>(p, kIconPicture));
        const uint32_t h = at<uint32_t>(p, kIconHandle), styles = at<uint32_t>(p, 0x44); const float x = at<float>(p, kIconPos), y = at<float>(p, kIconPos + 4);
        if (h >> 8 != i || iconOf(h) != p || !at<uint32_t>(p, kIconSprite) || !styles || styles > 64 || hasStyle(p, kHidden) || !std::isfinite(x) || !std::isfinite(y) || std::hypot(x, y) < 1) continue;      // without a sprite, at 0, 0: the game's example of that kind
        if (kind < 0) { if (!addedByMod(p, h)) continue; kind = int(kPlaceKinds.size()) - 1; }
        g_find.all.push_back({kind, {h, x, y, true, at<float>(p, kIconPos + 8), 0}, {at<uint32_t>(p, kIconPicture), at<uint32_t>(p, kIconPaint) & 0xFFFFFF, at<uint32_t>(p, kIconPaint + 4) & 0xFFFFFF}});
    }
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
    return rows;
}
bool findBusy() { return g_find.since != 0; }     // the route is there, but may still change to one that is nearer by road
// A click: the route goes to the nearest one, or past it first and then on as it was. Then the search says which one is nearest by road.
void findPlace(int kind, bool add, const std::vector<Marker>& here, const float me[2]) {
    if (kind != g_find.last) { g_find.tried.clear(); g_find.last = kind; }
    std::vector<FoundPlace> v = nearestOf(kind, here, me); if (v.empty() || (add && here.size() > kMaxStops)) return;
    if (v.size() > kFindBest) v.resize(kFindBest);
    g_find.asked.clear(); for (const FoundPlace& f : v) g_find.asked.push_back(f.at);
    const Marker& m = v[0].at; g_find.route = {kPlaceKinds[kind].name, {{m.x, m.y, m.z, true}}}; if (add) for (const Marker& o : here) g_find.route.places.push_back({o.x, o.y, o.z, o.poi});
    AcquireSRWLockExclusive(&g_findLock); g_findAsked = g_find.asked; g_findAnswer = -1; ReleaseSRWLockExclusive(&g_findLock);
    if (loadRoute(g_find.route, add ? "nearest place added as the first stop" : "nearest place found")) g_find.since = GetTickCount64();
}
// The search's part. `from`: where the player is.
void nearestByRoad(World& w, const float from[2]) {
    AcquireSRWLockExclusive(&g_findLock); std::vector<Marker> v; if (g_findAnswer < 0) v = g_findAsked; ReleaseSRWLockExclusive(&g_findLock); if (v.empty()) return;
    int best = 0; std::vector<Dir> places{{from[0], from[1]}}; for (const Marker& m : v) places.push_back({m.x, m.y});
    if (v.size() > 1) { const auto d = Router::roadLengths(w, places, 1); for (int i = 1; i < int(v.size()); i++) if (d[0][i + 1] < d[0][best + 1] - 50) best = i; say("GpsTools: number %d of the %zu nearest places is the nearest by road, %.0f m; the first is %.0f m", best + 1, v.size(), d[0][best + 1], d[0][1]); }
    AcquireSRWLockExclusive(&g_findLock); if (g_findAsked.size() == v.size() && g_findAsked[0] == v[0]) g_findAnswer = best; ReleaseSRWLockExclusive(&g_findLock);
}
void lookAt(float x, float y);
void findFrame(const std::vector<Marker>& here, bool opened) {      // takes the answer
    if (opened) { g_find.tried.clear(); g_find.chosen.clear(); g_find.last = -1; g_find.next = 0; g_find.since = 0; }
    if (!g_find.since) return;
    AcquireSRWLockShared(&g_findLock); const int answer = g_findAnswer; ReleaseSRWLockShared(&g_findLock); if (answer < 0 && GetTickCount64() - g_find.since < 1500) return;
    AcquireSRWLockExclusive(&g_findLock); g_findAsked.clear(); ReleaseSRWLockExclusive(&g_findLock); g_find.since = 0;
    SavedRoute is; for (const Marker& m : here) is.places.push_back({m.x, m.y, m.z, m.poi}); if (!sameRoute(is, g_find.route)) return;      // changed by the player in the meantime
    const Marker m = g_find.asked[answer > 0 ? answer : 0]; if (answer > 0) { g_find.route.places[0] = {m.x, m.y, m.z, true}; loadRoute(g_find.route, "another one is nearer by road"); }
    g_find.tried.push_back(m.handle); g_find.chosen.push_back(m.handle); lookAt(m.x, m.y);
}
