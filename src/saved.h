// Saved routes: writes the route on the map to a file next to the plugin, and puts a saved one back on the map.
// Included by maplist.h only; everything here runs in the map's own update.
#pragma once
#include "routefile.h"

constexpr size_t kMostRoutes = 12;                // that the window has room for
std::vector<SavedRoute> g_routes; FILETIME g_routesTime; bool g_routesBad;      // bad: there is a file, but it cannot be read now
std::wstring routesPath(const wchar_t* extra = L"") { return std::wstring(g_dir) + L"GpsTools-routes.txt" + extra; }

void readRoutes(bool now = false) {               // again whenever somebody saved the file
    static uint64_t next; if (!now && GetTickCount64() < next) return;
    next = GetTickCount64() + 1000; WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(routesPath().c_str(), GetFileExInfoStandard, &fa)) { g_routesBad = GetLastError() != ERROR_FILE_NOT_FOUND; if (!g_routesBad) { g_routes.clear(); g_routesTime = {}; } return; }
    if (!g_routesBad && !CompareFileTime(&fa.ftLastWriteTime, &g_routesTime)) return;
    FILE* f = _wfopen(routesPath().c_str(), L"rb"); g_routesBad = !f; if (!f) return;
    std::string t; char buf[4096]; size_t n; while (t.size() < 1 << 20 && (n = fread(buf, 1, sizeof buf, f)) > 0) t.append(buf, n);
    g_routesBad = ferror(f) || !feof(f); fclose(f); if (g_routesBad) return;
    g_routes = parseRoutes(t, kMaxStops + 1); g_routesTime = fa.ftLastWriteTime; say("GpsTools: %zu saved route%s", g_routes.size(), g_routes.size() == 1 ? "" : "s");
}
bool writeRoutes(const std::vector<SavedRoute>& all) {      // the old file stays whole until the new one is complete
    const std::string t = routesText(all); FILE* f = _wfopen(routesPath(L".new").c_str(), L"wb"); if (!f) return false;
    bool ok = fwrite(t.data(), 1, t.size(), f) == t.size(); ok = fclose(f) == 0 && ok;
    if (!ok || !MoveFileExW(routesPath(L".new").c_str(), routesPath().c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(routesPath(L".new").c_str()); return false; }
    g_routes = all; WIN32_FILE_ATTRIBUTE_DATA fa; if (GetFileAttributesExW(routesPath().c_str(), GetFileExInfoStandard, &fa)) g_routesTime = fa.ftLastWriteTime;
    return true;
}
const char* saveRoute(const std::vector<Marker>& places) {      // what the button says then. The end is the last place
    if (places.empty()) return "";
    readRoutes(true); if (g_routesBad) { fault("GpsTools: the file with saved routes cannot be read now, nothing is saved"); return "Could not save"; }
    SavedRoute r; for (const Marker& m : places) r.places.push_back({m.x, m.y, m.z, m.poi});
    for (const SavedRoute& o : g_routes) if (sameRoute(o, r)) return "Already saved";
    if (g_routes.size() >= kMostRoutes) return "Full, delete one";
    const Marker &a = places.front(), &b = places.back(); r.name = routeName(places.size() > 1 ? nameOf(a.x, a.y, a.poi) : "", nameOf(b.x, b.y, b.poi), g_routes.size() + 1);
    std::vector<SavedRoute> all = g_routes; all.push_back(r); const bool ok = writeRoutes(all);
    say("GpsTools: route \"%s\" with %zu stop%s %s", r.name.c_str(), r.places.size() - 1, r.places.size() == 2 ? "" : "s", ok ? "saved" : "could not be saved"); return ok ? "Route saved" : "Could not save";
}
void deleteRoute(int i) {
    if (i < 0 || i >= int(g_routes.size()) || g_routesBad) return;
    std::vector<SavedRoute> all = g_routes; const std::string name = all[i].name; all.erase(all.begin() + i); say("GpsTools: saved route \"%s\" %s", name.c_str(), writeRoutes(all) ? "deleted" : "could not be deleted");
}

uint32_t iconAt(const SavedPlace& at3) {          // the game's own icon at a place, 0 when it is not there (any more). Never a pin
    const uint8_t *pool = at<const uint8_t*>(g_base, kIconPool), *kinds = at<const uint8_t*>(g_base, kIconKinds); if (!g_styles || !pool || !kinds || at<uint32_t>(pool, 8) != kIconSize) return 0;
    const uint8_t *icons = at<const uint8_t*>(pool, 0), *taken = at<const uint8_t*>(pool, 0x28); const uint32_t n = at<uint32_t>(pool, 0xC); if (!icons || !taken || n > 20000) return 0;
    uint32_t best = 0; float near_ = 3;
    for (uint32_t i = 0; i < n; i++) {
        if ((at<uint32_t>(taken, i * 4) & 0xFFFFFF) != 0xFFFFFF) continue;      // a free place: its memory may not be there at all
        const uint8_t* p = icons + size_t(i) * kIconSize; const float d = std::hypot(at<float>(p, kIconPos) - at3.x, at<float>(p, kIconPos + 4) - at3.y); if (!(d < near_)) continue;
        const uint32_t h = at<uint32_t>(p, kIconHandle), styles = at<uint32_t>(p, 0x44), *list = at<const uint32_t*>(p, 0x48); if (h >> 8 != i || iconOf(h) != p || at<uint32_t>(p, kIconSprite) == kMarkerSprite) continue;
        if (!styles || styles > 64 || !list || list[0] == at<uint32_t>(kinds, 0x118)) continue;
        best = h; near_ = d;
    }
    return best;
}
// Puts a saved route on the map in place of the one that is there, as if the player had clicked it.
bool loadRoute(const SavedRoute& r, const char* what = nullptr) {
    uint8_t* waypoint = at<uint8_t*>(g_base, kMarkerLists); if (r.places.empty() || !g_stopsWork || !waypoint || !stopsShown()) return false;
    clearStops(); AcquireSRWLockExclusive(&g_markLock); g_passed.clear(); g_left.clear(); g_closest.clear(); g_used.clear(); ReleaseSRWLockExclusive(&g_markLock);
    const SavedPlace end = r.places.back(); const uint32_t last = end.icon ? iconAt(end) : 0; std::vector<Marker> v; int pins = 0;
    for (size_t i = 0; i + 1 < r.places.size() && v.size() < kMaxStops; i++) {
        const SavedPlace& p = r.places[i]; const float at3[3] = {p.x, p.y, p.z}; uint32_t icon = p.icon ? iconAt(p) : 0; if (icon == last) icon = 0;
        for (const Marker& m : v) if (m.handle == icon) icon = 0;
        const bool poi = icon != 0; if (!poi) icon = makeStopIcon(at3);
        if (!icon) { say("GpsTools: the game made no icon for the stop at %.0f, %.0f, left out", p.x, p.y); continue; }
        pins += p.icon && !poi; v.push_back({icon, p.x, p.y, poi, p.z, int(v.size()) + 1});
    }
    AcquireSRWLockExclusive(&g_stopLock); g_stops = v; g_stopsGoal[0] = end.x; g_stopsGoal[1] = end.y; ReleaseSRWLockExclusive(&g_stopLock);
    g_stopsMade++; g_stopsRoute = !v.empty(); g_endIcon = 0; const float to[3] = {end.x, end.y, end.z};
    if (last) { if (at<void*>(waypoint, 8)) reinterpret_cast<void (*)(void*, uint32_t)>(g_base + kClearWaypoint)(waypoint, 0); if (putOnIcon(last, to)) g_endIcon = last; }
    if (!g_endIcon) reinterpret_cast<void (*)(void*, const float*, float, void*)>(g_base + kSetWaypoint)(waypoint, to, to[2], nullptr);
    markersSeen(); say("GpsTools: %s, %zu stop%s, the route ends at %.0f, %.0f%s", what ? what : ("saved route \"" + r.name + "\" loaded").c_str(), v.size(), v.size() == 1 ? "" : "s", end.x, end.y, pins || (end.icon && !last) ? "; an icon is gone from the map, a pin instead" : "");
    return true;
}
