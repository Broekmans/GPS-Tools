// The Undo button in the window on the map: puts the route back as it was before the last change, whatever that was. Kept in memory only, never on disk.
// And a name of your own for a saved route: typed on the map, in typing.h, or once that is closed.
// Included by maplist.h only. The first part runs in the map's own update, nameTick and onNamed in the tick.
#pragma once

constexpr size_t kMostUndo = 20;
struct { std::vector<SavedRoute> past; SavedRoute now, fresh; bool known = false; uint64_t since = 0, joins = 0; } g_undo;      // fresh: a change that is not settled yet
// A suggested route is put in the shortest order right after it was loaded. The player clicked once, so that is one change: the same places in another order.
void undoJoin() { g_undo.joins = GetTickCount64() + 6000; }
bool onlyOrder(const SavedRoute& a, const SavedRoute& b) {
    if (a.places.size() != b.places.size()) return false;
    for (const SavedPlace& p : a.places) { bool in = false; for (const SavedPlace& q : b.places) in |= std::hypot(p.x - q.x, p.y - q.y) < 15; if (!in) return false; } return true;
}
bool nudged(const SavedRoute& a, const SavedRoute& b) {      // the same places, but the game moved the end a little by itself
    if (a.places.empty() || a.places.size() != b.places.size()) return false; const size_t n = a.places.size() - 1;
    for (size_t i = 0; i < n; i++) if (std::hypot(a.places[i].x - b.places[i].x, a.places[i].y - b.places[i].y) > 2) return false;
    return a.places[n].icon && b.places[n].icon && std::hypot(a.places[n].x - b.places[n].x, a.places[n].y - b.places[n].y) < 15;
}
void undoFrame(const std::vector<Marker>& here, bool opened) {
    SavedRoute is; for (const Marker& m : here) is.places.push_back({m.x, m.y, m.z, m.poi}); auto& u = g_undo; const uint64_t now = GetTickCount64();
    if (!u.known || (opened && !sameRoute(is, u.now))) { u.past.clear(); u.now = is; u.known = true; u.since = 0; return; }      // stops passed since the map was closed do not come back
    if (sameRoute(is, u.now)) { u.since = 0; return; } if (nudged(is, u.now)) { u.now = is; u.since = 0; return; }
    if (!u.since || !sameRoute(is, u.fresh)) { u.fresh = is; u.since = now; return; }
    if (now - u.since < 120) return;              // one change may take the game a few frames
    if (now < u.joins && onlyOrder(is, u.now)) { u.joins = 0; u.now = is; u.since = 0; return; }
    u.past.push_back(u.now); if (u.past.size() > kMostUndo) u.past.erase(u.past.begin()); u.now = is; u.since = 0;
}
void undoLast(size_t places) {
    auto& u = g_undo; if (u.past.empty() || u.since) return;
    const SavedRoute to = u.past.back(); if (to.places.empty()) clearRoute(places); else if (!loadRoute(to, "last change undone")) return;
    u.past.pop_back(); u.now = to;
}
#include "typing.h"
bool nameWaits(const SavedRoute& r) { AcquireSRWLockShared(&g_renameLock); const bool is = g_nameWaits && g_naming.name == r.name && sameRoute(g_naming, r); ReleaseSRWLockShared(&g_renameLock); return is; }
void nameRoute(const SavedRoute& r) {             // on the map; or else later, and then a second click takes it back
    if (!nameWaits(r) && typeStart(r)) return;
    const bool again = nameWaits(r); AcquireSRWLockExclusive(&g_renameLock); g_nameWaits = !again; g_nameAsked = false; g_naming = r; ReleaseSRWLockExclusive(&g_renameLock);
}
void nameTick() {                                 // the tick stands still while the map or the pause menu is open
    static uint64_t since; static unsigned seen; const uint64_t now = GetTickCount64(), map = g_mapSeen;
    AcquireSRWLockShared(&g_renameLock); const bool waits = g_nameWaits; const std::string old = g_naming.name; ReleaseSRWLockShared(&g_renameLock);
    if (!waits || (map && now - map < 250) || scripted() || g_host->size < sizeof(Host) || !g_host->emit) { since = 0; return; }
    if (!since) { since = now; seen = 0; } seen++; if (now - since < 700 || seen < 10) return;
    since = 0; AcquireSRWLockExclusive(&g_renameLock); g_nameWaits = false; g_nameAsked = true; ReleaseSRWLockExclusive(&g_renameLock);
    const std::string t = "\"" + cleanName(old, 40) + "\""; Str name{"gps_tools:name", 14}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0);
}
bool renameRoute(const SavedRoute& r, const std::string& name) {
    readRoutes(true); std::vector<SavedRoute> all = g_routes; bool found = false; for (SavedRoute& o : all) if (!found && o.name == r.name && sameRoute(o, r)) { o.name = name; found = true; }
    const bool ok = found && !g_routesBad && writeRoutes(all); say("GpsTools: saved route \"%s\" %s \"%s\"", r.name.c_str(), ok ? "is now called" : "could not be renamed to", name.c_str()); return ok;
}
bool typedFrame() {                               // the map's part: false when a new name could not be kept
    AcquireSRWLockExclusive(&g_renameLock); const bool done = g_type.state == kTypeDone; const std::string name = done ? cleanName(utf8(g_type.text), 4 * kMostTyped) : ""; const SavedRoute r = g_type.route; if (g_type.state != kTypeOn) g_type.state = kTypeOff; ReleaseSRWLockExclusive(&g_renameLock);
    return name.empty() || name == r.name || renameRoute(r, name);
}
void popup(bool on, const Comparison* c, const char* note);
void onNamed(void*, const Str*, const Str* json) {      // from the script: what was typed
    if (!json || !json->p || json->n > 200) return;
    const std::string name = cleanName(std::string(json->p, json->n), 40);
    AcquireSRWLockExclusive(&g_renameLock); const bool ours = g_nameAsked; const SavedRoute r = g_naming; g_nameAsked = false; ReleaseSRWLockExclusive(&g_renameLock);
    if (!ours || name.empty() || name == r.name) return;
    const bool ok = renameRoute(r, name);
    const std::string note = ok ? "Route saved as " + name : "The route could not be renamed"; AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock); popup(on, nullptr, note.c_str());
}
