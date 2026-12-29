// Suggested routes in the tab Saved: made of the places the player discovered, new every time and never kept. They only show the way, what happens there is up to the player.
// Whether a shop is closed after a robbery, or what the character needs, the game does not tell in a way that can be trusted, so nothing is said about that.
// Included by maplist.h only, runs in the map's own update.
#pragma once

constexpr size_t kRunMost = 5; constexpr float kRunFirst = 4000, kRunLeg = 1500;      // places in a run; metres to the first; from one to the next
// The last routes the player drove to the end, with all their stops, the newest first. Kept in memory only, gone when the game closes.
SRWLOCK g_recentLock = SRWLOCK_INIT; std::vector<SavedRoute> g_recent;
bool samePlaces(const SavedRoute& a, const SavedRoute& b) {
    if (a.places.size() != b.places.size()) return false;
    for (size_t i = 0; i < a.places.size(); i++) if (std::hypot(a.places[i].x - b.places[i].x, a.places[i].y - b.places[i].y) >= 30) return false;
    return true;
}
void arrivedAt(const std::vector<Marker>& past, const float end[3], bool icon) {
    SavedRoute r; for (size_t i = past.size() > kMaxStops ? past.size() - kMaxStops : 0; i < past.size(); i++) r.places.push_back({past[i].x, past[i].y, past[i].z, past[i].poi});
    r.places.push_back({end[0], end[1], end[2], icon});
    AcquireSRWLockExclusive(&g_recentLock); for (size_t i = 0; i < g_recent.size();) if (samePlaces(g_recent[i], r)) g_recent.erase(g_recent.begin() + i); else i++;
    g_recent.insert(g_recent.begin(), r); if (g_recent.size() > 5) g_recent.pop_back(); ReleaseSRWLockExclusive(&g_recentLock);
}
// A shop where the police came after the player just now was probably robbed, and those are closed for a while. Remembered for as long as the game runs, not on disk.
struct Robbed { float x, y; uint64_t at; }; std::vector<Robbed> g_robbed; constexpr uint64_t kRobbedFor = 48 * 60000;      // a day in the game
struct Suggested { SavedRoute route; bool sort; };      // sort: any order will do, the shortest is asked for once it is there
const std::initializer_list<const char*> kToRob = {"Liquor store", "Convenience store", "Gas station", "Pawn shop", "Jewelry store"};
bool kindIsShop(int kind) { for (const char* n : kToRob) if (!strcmp(kPlaceKinds[kind].name, n)) return true; return false; }
void robbedTick() {                               // runs in the tick
    static int before; static unsigned looked; static uint64_t pending; static float where[2]; const uint64_t now = GetTickCount64();
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); if (me.n == looked) return; looked = me.n;
    if (me.wanted > 0 && !before && !me.vehicle) { pending = now; memcpy(where, me.pos, 8); } before = me.wanted; if (!pending || g_step) return; pending = 0;      // on foot: a chase that begins in the street says nothing
    while (!g_robbed.empty() && now - g_robbed[0].at > kRobbedFor) g_robbed.erase(g_robbed.begin());
    readPlaces(); const FoundPlace* best = nullptr; float least = 40; for (const FoundPlace& f : g_find.all) if (kindIsShop(f.kind)) { const float d = std::hypot(f.at.x - where[0], f.at.y - where[1]); if (d < least) { least = d; best = &f; } }
    if (!best) return; say("GpsTools: wanted at the %s at %.0f, %.0f: not in the Robbery run for a while", kPlaceKinds[best->kind].name, best->at.x, best->at.y); if (g_robbed.size() < 40) g_robbed.push_back({best->at.x, best->at.y, now});
}
// Where the player got out, for as long as they are on foot. The car itself is not followed: when someone takes it, this is still where it was.
SRWLOCK g_parkedLock = SRWLOCK_INIT; struct { float at[3]; bool is; } g_parked;
constexpr float kParkedFar = 60;                  // nearer than that it is in sight
void parkedTick() {
    static bool in; static unsigned looked; static float last[3]; AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); if (!me.n || me.n == looked) return; looked = me.n;
    const bool jumped = std::hypot(me.pos[0] - last[0], me.pos[1] - last[1]) > 150;      // put somewhere else, or another character
    AcquireSRWLockExclusive(&g_parkedLock); if (me.vehicle || jumped) g_parked.is = false; else if (in) { memcpy(g_parked.at, last, 12); g_parked.is = true; } ReleaseSRWLockExclusive(&g_parkedLock);
    in = me.vehicle; memcpy(last, me.pos, 12);
}
std::vector<Suggested> suggestedRoutes(const std::vector<FoundPlace>& all, const float me[2]) {
    auto isKind = [&](const FoundPlace& f, std::initializer_list<const char*> names) { for (const char* n : names) if (!strcmp(kPlaceKinds[f.kind].name, n)) return true; return false; };
    auto nearest = [&](float x, float y, float most, std::initializer_list<const char*> names, const std::vector<const FoundPlace*>& not_) {
        const FoundPlace* best = nullptr; float least = most;
        for (const FoundPlace& f : all) { if (!isKind(f, names)) continue; bool in = false; for (const Robbed& r : g_robbed) in |= std::hypot(r.x - f.at.x, r.y - f.at.y) < 5 && kindIsShop(f.kind); for (const FoundPlace* o : not_) in |= std::hypot(o->at.x - f.at.x, o->at.y - f.at.y) < 25; const float d = std::hypot(f.at.x - x, f.at.y - y); if (!in && d < least) { least = d; best = &f; } }
        return best;
    };
    auto made = [](const char* name, const std::vector<const FoundPlace*>& v, bool sort) { Suggested s{{name, {}}, sort}; for (const FoundPlace* f : v) s.route.places.push_back({f->at.x, f->at.y, f->at.z, true}); return s; };
    std::vector<Suggested> out; std::vector<const FoundPlace*> v;
    AcquireSRWLockShared(&g_parkedLock); const auto car = g_parked; ReleaseSRWLockShared(&g_parkedLock); if (car.is && std::hypot(car.at[0] - me[0], car.at[1] - me[1]) > kParkedFar) out.push_back({{"Back to your car", {{car.at[0], car.at[1], car.at[2], false}}}, false});
    float x = me[0], y = me[1], reach = kRunFirst; while (v.size() < kRunMost) { const FoundPlace* f = nearest(x, y, reach, kToRob, v); if (!f) break; v.push_back(f); x = f->at.x; y = f->at.y; reach = kRunLeg; }
    if (v.size() > 1) out.push_back(made("Robbery run", v, true));
    v.clear(); if (const FoundPlace* gym = nearest(me[0], me[1], 1e9f, {"Gym"}, v)) { v.push_back(gym); if (const FoundPlace* food = nearest(gym->at.x, gym->at.y, 1e9f, {"Food"}, v)) v.push_back(food); out.push_back(made("Fitness run", v, false)); }
    v.clear(); if (const FoundPlace* food = nearest(me[0], me[1], 1e9f, {"Food"}, v)) { v.push_back(food); if (const FoundPlace* home = nearest(food->at.x, food->at.y, 1e9f, {"Home"}, v)) { v.push_back(home); out.push_back(made("Eat and sleep", v, false)); } }
    static SavedPlace lucky; static uint64_t asked; const uint64_t now = GetTickCount64(); bool still = false; if (now - asked < 5000) for (const FoundPlace& f : all) still |= std::hypot(f.at.x - lucky.x, f.at.y - lucky.y) < 1; asked = now;
    if (!still) {                                 // another one every time the list is opened
        std::vector<const FoundPlace*> far_; for (const FoundPlace& f : all) if (f.kind + 1 < int(kPlaceKinds.size()) && std::hypot(f.at.x - me[0], f.at.y - me[1]) > 800) far_.push_back(&f);
        LARGE_INTEGER t; QueryPerformanceCounter(&t); if (far_.size() > 2) { const Marker& m = far_[(uint64_t(t.QuadPart) * 0x9E3779B97F4A7C15ull >> 33) % far_.size()]->at; lucky = {m.x, m.y, m.z, true}; still = true; }
    }
    if (still) out.push_back({{"Surprise me", {lucky}}, false});
    AcquireSRWLockShared(&g_recentLock); const std::vector<SavedRoute> last = g_recent; ReleaseSRWLockShared(&g_recentLock); int n = 0;
    for (const SavedRoute& r : last) { bool away = false; for (const SavedPlace& q : r.places) away |= std::hypot(q.x - me[0], q.y - me[1]) > 200; if (n > 1 || !away) continue; const SavedPlace& p = r.places.back(); const std::string name = findName(p.x, p.y, p.icon ? iconAt(p) : 0); out.push_back({{"Again: " + (name.empty() ? "last destination" : name), r.places}, false}); n++; }
    return out;
}
