// The demo run, for testing the mod and for recording it: Dev mode only, with a switch of its own (DemoRun): 1, a quick test, the car skips what holds it up; 2, a real drive, for times and video; 3, the same at speed on roads without traffic. Once per game start, and again when it is switched off and on.
// It waits until the player is in the world, asks scripts/gps_tools_ui.luau for a car on the nearest road ("gps_tools:demo", "car"; answered with "gps_tools:demoed",
// "ok" or what went wrong), and then does what a player does on the map, with the same functions: a route past places that were discovered, the shortest order, a place along
// the route, a held place, undo, auto drive. After each step it looks whether that did what it should, and writes it to the log. Opening the map ends it, and so do a mission or a cutscene.
// Included by plugin.cpp only, runs in the tick: that stands still while the map is open, so it never works at the same time as the map's own part.
#pragma once

enum { kDemoWait, kDemoSoon, kDemoCar, kDemoRoute, kDemoSort, kDemoExtra, kDemoAlong, kDemoHold, kDemoUndo, kDemoBack, kDemoRun, kDemoDrive, kDemoAgain, kDemoDone };
struct { int step = kDemoWait, mode = 0, rolls = 0; float was[2] = {}; uint64_t looked = 0, waited = 0, near_ = 0, closer = 0; float least = 0, toNext = 0; size_t to = 0; bool stuck = false, road = false; double guess = 0; bool did = false, ran = false; uint64_t since = 0, last = 0, calm = 0; int good = 0, bad = 0; size_t had = 0, most = 0; float stood[2] = {}, reach = 0; uint64_t stoodAt = 0, jumped = 0; int jumps = 0; float metres = 0, end[2] = {}; } g_demo;
std::atomic<int> g_demoCar{0}; char g_demoWhy[80];                  // 0: no answer yet, 1: there is a car, 2: not

void demoSay(const char* note) {
    char t[300]; snprintf(t, sizeof t, "{\"title\":\"GPS Tools demo\",\"note\":\"%s\"}", note); Str name{"gps_tools:popup", 15}, text{t, strlen(t)}; g_host->emit(g_host->ctx, &name, &text, 0);
}
void onDemoed(void*, const Str*, const Str* json) {
    if (!json || !json->p || json->n > 200 || g_demoCar || g_demo.step != kDemoCar) return;
    const std::string t = cleanName(std::string(json->p, json->n), 70); snprintf(g_demoWhy, sizeof g_demoWhy, "%s", t.c_str()); g_demoCar = t == "ok" ? 1 : 2;
}
constexpr uint64_t kDemoStuck = 180000;            // ms
void sayIdeas(const std::vector<Suggested>& v) { std::string s; for (const Suggested& i : v) { s += (s.empty() ? "" : ", ") + i.route.name + " "; s += std::to_string(i.route.places.size()); } say("GpsTools: demo, suggested routes: %s", s.empty() ? "none" : s.c_str()); }
void demoNext(int step) { g_demo.step = step; g_demo.did = false; g_demo.since = GetTickCount64(); }
void demoResult(bool ok, const char* what, const char* detail) { (ok ? g_demo.good : g_demo.bad)++; say("GpsTools: demo, %s: %s%s%s", what, ok ? "ok" : "FAILED", *detail ? ", " : "", detail); }
void demoEnd(const char* why) {
    char t[160]; if (why) snprintf(t, sizeof t, "Stopped: %s", why); else snprintf(t, sizeof t, "Done, %d of %d steps worked", g_demo.good, g_demo.good + g_demo.bad);
    say("GpsTools: demo, %s (%d ok, %d failed)", t, g_demo.good, g_demo.bad); demoSay(t); if (g_drive && why) g_drive = false; if (g_demo.step == kDemoDrive || g_demo.step == kDemoAgain) { Str name{"gps_tools:demo", 14}, text{"\"slow\"", 6}; g_host->emit(g_host->ctx, &name, &text, 0); } g_demoSkips = false; g_demo.step = kDemoDone; g_demo.ran = true;
}
float demoMetres(const float me[2]) { float end[3], metres, seconds; bool more; return waypointAt(end) && tripLeft(end, stopsNow().size(), me, metres, seconds, more) ? metres : 0; }

// For one drive after another: three to five shops and the like that were discovered, each at a distance of the one before that goes with the length asked for. Never the same twice in a row.
SavedRoute randomRoute(const float me[2], int length) {      // length: 0 short, 1 normal, 2 long
    static uint64_t seed; if (!seed) seed = GetTickCount64() | 1; auto roll = [&](size_t n) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return size_t(seed % n); };
    g_find.next = 0; readPlaces(); SavedRoute r{"Random drive", {}}; float at_[2] = {me[0], me[1]}; const size_t many = length == 0 ? 2 : length == 1 ? 3 + roll(3) : 5 + roll(2); const float least = length == 0 ? 300.f : length == 1 ? 400.f : 1500.f, far_ = length == 0 ? 1500.f : length == 1 ? 4000.f : 9000.f;
    while (r.places.size() < many) {
        std::vector<const FoundPlace*> can;
        for (const float most : {far_, 15000.f}) if (can.empty()) for (const FoundPlace& f : g_find.all) {
            const float d = std::hypot(f.at.x - at_[0], f.at.y - at_[1]); bool fits = f.kind + 1 < int(kPlaceKinds.size()) && d > least && d < most;
            for (const auto& m : r.places) fits &= std::hypot(m.x - f.at.x, m.y - f.at.y) > 250; if (fits) can.push_back(&f); }
        if (can.empty()) break;
        const FoundPlace& f = *can[roll(can.size())]; r.places.push_back({f.at.x, f.at.y, f.at.z, true}); at_[0] = f.at.x; at_[1] = f.at.y;
    }
    return r;
}
// Up to four discovered places around the player, no two of a kind or close together, in the order with the longest way round: so the shortest order has something to do.
SavedRoute demoRoute(const float me[2]) {
    { AcquireSRWLockShared(&g_cfgLock); const Config c = g_cfg; ReleaseSRWLockShared(&g_cfgLock); if (c.dev && c.tryStops) { SavedRoute r{"Demo", {}}; for (int i = 0; i < c.tryStops; i++) r.places.push_back({c.tryRoute[i][0], c.tryRoute[i][1], c.tryRoute[i][2], false}); return r; } }
    g_find.next = 0; readPlaces(); std::vector<FoundPlace> all, v; auto far_ = [&](const FoundPlace& f) { return std::hypot(f.at.x - me[0], f.at.y - me[1]); };
    for (const FoundPlace& f : g_find.all) if (f.kind + 1 < int(kPlaceKinds.size()) && far_(f) > 250 && far_(f) < 5000) all.push_back(f);
    std::sort(all.begin(), all.end(), [&](const FoundPlace& a, const FoundPlace& b) { return far_(a) < far_(b); });
    for (const FoundPlace& f : all) { bool fits = v.size() < 4; for (const FoundPlace& o : v) fits &= o.kind != f.kind && std::hypot(o.at.x - f.at.x, o.at.y - f.at.y) > 250; if (fits) v.push_back(f); }
    std::vector<int> order(v.size()), best; for (size_t i = 0; i < v.size(); i++) order[i] = int(i); float most = -1; best = order;
    if (v.size()) do { float d = far_(v[order[0]]); for (size_t i = 1; i < order.size(); i++) d += std::hypot(v[order[i]].at.x - v[order[i - 1]].at.x, v[order[i]].at.y - v[order[i - 1]].at.y); if (d > most) { most = d; best = order; } } while (std::next_permutation(order.begin(), order.end()));
    SavedRoute r{"Demo", {}}; for (int i : best) r.places.push_back({v[i].at.x, v[i].at.y, v[i].at.z, true}); return r;
}


// Nobody wants to test traffic lights: a car that stands still is put further along its route. Never past a place it still has to visit. The points come from the line of the route,
// with their height; a few in a row, so the script can take one without another car on it. Again right after a jump: twice as far.
void demoJump(const Player& me, const std::vector<Marker>& rows) {
    auto& d = g_demo; const uint64_t now = GetTickCount64();
    if (!d.stoodAt || std::hypot(me.pos[0] - d.stood[0], me.pos[1] - d.stood[1]) > 6) { d.stood[0] = me.pos[0]; d.stood[1] = me.pos[1]; d.stoodAt = now; return; }
    if (now - d.stoodAt < 2500 || (d.jumped && now - d.jumped < 2500)) return;
    d.reach = d.jumped && now - d.jumped < 9000 ? std::fmin(d.reach * 2, 200.f) : 50;
    const float far_ = jumpAhead(me, rows, d.reach); if (!far_) return;
    d.jumped = now; d.stoodAt = 0; d.jumps++; say("GpsTools: demo, the car stood still at %.0f, %.0f: %.0f m further along the route", me.pos[0], me.pos[1], far_);
}

bool demoRoadEnds(const Player& me, const std::vector<Marker>& rows) {      // the last place has no road to it, and this is where the road ends
    if (rows.size() != 1) return false; const float last[2] = {rows[0].x, rows[0].y}; if (!roadEndsHere(me.pos, last)) return false;
    say("GpsTools: demo, the road ends here, %.0f m from the place itself", std::hypot(last[0] - me.pos[0], last[1] - me.pos[1])); return true;
}
bool demoBusy() { return !g_demo.ran && g_demo.step != kDemoWait && g_demo.mode != 2; }      // the real drive drives the way the player chose
void demoTick() {
    if (!kTestBuild) return;
    auto& d = g_demo; const uint64_t now = GetTickCount64(), before = d.last; d.last = now;
    // Asked for with a button on the settings page: at once, and only this time; nothing of it goes into the settings
    static unsigned asked; static int byHand; if (const unsigned a = g_demoAsked; a != asked) { asked = a; byHand = g_demoKind; if (!d.ran && d.step != kDemoWait) demoEnd(byHand > 0 ? "another run was started" : "you ended it"); d = {}; d.last = now; d.mode = byHand; }
    static int inFile; AcquireSRWLockShared(&g_cfgLock); const bool random = g_cfg.randomDrives; const int is = g_cfg.demo + 10 * random; if (!g_cfg.dev || is != inFile) byHand = 0; inFile = is; const int mode = g_cfg.dev && g_cfg.enabled && byHand >= 0 ? byHand ? byHand : random ? g_cfg.randomTraffic ? 2 : 3 : g_cfg.demo : 0; const int car = g_cfg.randomCar, length = g_cfg.randomLength; const bool again = random && !byHand, quick = g_cfg.tryStops > 0 || byHand > 0 || again;      // a route of our own to try: no waiting
    ReleaseSRWLockShared(&g_cfgLock); if (g_host->size < sizeof(Host) || !g_host->emit) return;
    if (mode != d.mode) { if (!d.ran && d.step != kDemoWait) demoEnd(mode ? "another kind of run was chosen" : "switched off"); d = {}; d.last = now; d.mode = mode; }
    if (!mode) return;
    static uint64_t ranAt; if (!d.ran) ranAt = now; else { if (!again || now - ranAt < 12000) return; d = {}; d.last = now; d.mode = mode; }      // random drives: the next one
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); const uint64_t map = g_mapSeen;
    const char* why = inMission() ? "a mission is active" : scripted(); if (!why && ((map && now - map < 1000) || (before && now - before > 3000))) why = "the map or the menu was opened"; if (!why && (!me.n || now - me.at > 3000)) why = "the player is not there";
    if (d.step == kDemoWait) {                     // ten quiet seconds in the world
        if (why) { d.calm = 0; return; } if (!d.calm) d.calm = now; if (now - d.calm < (quick ? 300 : 10000)) return;
        say("GpsTools: demo, begins at %.0f, %.0f", me.pos[0], me.pos[1]); demoSay(mode == 1 ? "Quick test: starts in a moment. Open the map to cancel" : "Real drive: starts in a moment. Open the map to cancel"); demoNext(kDemoSoon); return;
    }
    if (why) { demoEnd(why); return; }
    if (g_step) return;                            // the route is being drawn again
    std::vector<Marker> rows = rowsNow(); const uint64_t past = now - d.since; char t[160] = "";
    if (d.step > kDemoRoute || (d.step == kDemoRoute && d.did)) { findFrame(rows, false); fitFrame(); if (!findBusy() && !fitBusy()) undoFrame(rowsNow(), false); useShortest(rowsNow()); rows = rowsNow(); }      // what the open map does every frame
    const size_t n = rows.size(); auto endStays = [&] { return n && std::hypot(rows.back().x - d.end[0], rows.back().y - d.end[1]) < 3; }; auto keep = [&] { d.had = n; if (n) { d.end[0] = rows.back().x; d.end[1] = rows.back().y; } d.did = true; };
    switch (d.step) {
    case kDemoSoon: if (past > (quick ? 200 : 5000)) demoNext(me.vehicle && (!again || car == 6) ? kDemoRoute : kDemoCar); break;
    case kDemoCar:
        if (!d.did) { d.did = true; g_demoCar = 0; const std::string ask = again && car != 6 ? "\"newcar" + std::to_string(car) + "\"" : "\"car\""; Str name{"gps_tools:demo", 14}, text{ask.c_str(), ask.size()}; g_host->emit(g_host->ctx, &name, &text, 0); break; }
        if (again && me.vehicle && (g_demoCar == 2 || past > 30000)) { say("GpsTools: demo, no other car: %s; on with this one", g_demoCar ? g_demoWhy : "no answer from the script"); demoNext(kDemoRoute); break; }
        if (g_demoCar == 2 || past > 30000) { demoResult(false, "a car on the road", g_demoCar ? g_demoWhy : "no answer from the script"); demoEnd("no car, get in one and switch the demo off and on"); break; }
        if (g_demoCar == 1 && me.vehicle && past > 3000) { demoResult(true, "a car on the road", ""); demoNext(kDemoRoute); } break;
    case kDemoRoute:
        if (!d.did) { const SavedRoute r = again ? randomRoute(me.pos, length) : demoRoute(me.pos); if (r.places.size() < 2) { demoResult(false, "a route", "fewer than two discovered places within 5 km"); demoEnd("too few discovered places near you"); break; }
            g_undo.known = false; const bool made = loadRoute(r, "demo route"); rows = rowsNow(); keep(); d.had = made ? r.places.size() : 0; snprintf(t, sizeof t, "Multiple stops: one route past %zu places", r.places.size()); demoSay(t); break; }
        if (past < 8000 && !(quick && past > 700 && demoMetres(me.pos) > 0)) break;
        d.metres = demoMetres(me.pos); snprintf(t, sizeof t, "%zu places, %.0f m", n, d.metres); demoResult(d.had && n == d.had && d.metres > 0, "a route past several places", t); if (!n) { demoEnd("the route is not there"); break; } demoNext(mode == 1 ? kDemoSort : kDemoDrive); break;      // the drives leave out what the quick test does
    case kDemoSort:
        if (!d.did) { keep(); demoSay("Shortest route: the order with the least driving"); AcquireSRWLockExclusive(&g_sortLock); g_sortSaid = 0; ReleaseSRWLockExclusive(&g_sortLock); askShortest(rows); break; }
        if (past < 8000) break;
        { AcquireSRWLockShared(&g_sortLock); const bool answered = g_sortSaid != 0; ReleaseSRWLockShared(&g_sortLock); const float m = demoMetres(me.pos); snprintf(t, sizeof t, "%.0f m, was %.0f m", m, d.metres); demoResult(answered && n == d.had && m > 0 && m < d.metres + 300, "the shortest order", t); d.metres = m; } demoNext(kDemoExtra); break;
    case kDemoExtra: {                             // what the finder shows along the route: the extra driving
        if (n > kMaxStops || !n) { demoNext(kDemoAlong); break; }
        if (!d.did) { keep(); g_find.next = 0; }
        const std::vector<FindRow> found = alongRows(rows, me.pos); size_t can = 0, known = 0; const FindRow* least = nullptr; for (const FindRow& f : found) if (!f.none) { can++; if (f.extra >= 0) { known++; if (!least || f.extra < least->extra) least = &f; } }
        if (!can) { say("GpsTools: demo, the detour time: left out, nothing discovered close to the route"); demoNext(kDemoAlong); break; }
        if (known < can && past < 8000) break;
        if (least) { snprintf(t, sizeof t, "Along the route: %s, %s", kPlaceKinds[least->kind].name, extraText(least->extra).c_str()); demoSay(t); snprintf(t, sizeof t, "%zu of %zu places, the least is %s, %.0f s", known, can, kPlaceKinds[least->kind].name, least->extra); }
        demoResult(known > 0, "the detour time", t); demoNext(kDemoAlong); break; }
    case kDemoAlong:
        if (!d.did) { keep(); g_find.next = 0; readPlaces(); placesBeside(rows, me.pos); const FoundPlace* best = nullptr; for (const FoundPlace& f : g_find.all) if (f.kind + 1 < int(kPlaceKinds.size()) && alongFits(f) && !inRoute(f, rows) && (!best || f.by.off < best->by.off)) best = &f;
            if (!best || n > kMaxStops) { say("GpsTools: demo, a stop along the way: left out, nothing discovered close to the route"); demoNext(kDemoHold); break; }
            const int kind = best->kind; snprintf(t, sizeof t, "Stop along the way: %s, %.0f m from your route", kPlaceKinds[kind].name, best->by.off); demoSay(t); findAlong(kind, rows, me.pos); break; }
        if (past < 8000 || findBusy()) break;
        snprintf(t, sizeof t, "%zu places, was %zu", n, d.had); demoResult(n == d.had + 1 && endStays(), "a stop along the way", t); demoNext(kDemoHold); break;
    case kDemoHold:
        if (!d.did) { keep(); g_find.next = 0; readPlaces(); placesBeside(rows, me.pos); const FoundPlace* best = nullptr; for (float room : {250.f, 0.f}) if (!best) for (const FoundPlace& f : g_find.all) if (f.kind + 1 < int(kPlaceKinds.size()) && !inRoute(f, rows) && f.by.off < 2500 && std::hypot(f.at.x - me.pos[0], f.at.y - me.pos[1]) > 200 && (!best || f.by.off < best->by.off)) { bool apart = true; for (const Marker& m : rows) apart &= std::hypot(m.x - f.at.x, m.y - f.at.y) > room; if (apart) best = &f; }      // not beside another place, so that there is something to see
            if (!best || n > kMaxStops) { say("GpsTools: demo, a held place: left out, nothing else discovered near the route"); demoNext(kDemoBack); break; }
            SavedRoute r{"Demo", {}}; for (const Marker& m : rows) r.places.push_back({m.x, m.y, m.z, m.poi}); r.places.push_back({best->at.x, best->at.y, best->at.z, true}); demoSay("Hold to add a stop: it goes where it costs the least driving"); if (loadRoute(r, "demo, a place held")) fitEnd(); break; }      // as the game does with a press: the place is the end, then it finds its spot
        if (past < 8000 || fitBusy()) break;
        snprintf(t, sizeof t, "%zu places, was %zu", n, d.had); demoResult(n == d.had + 1 && endStays(), "a held place", t); demoNext(kDemoUndo); break;
    case kDemoUndo:
        if (!d.did) { keep(); demoSay("Undo: takes back the last change"); undoLast(n); break; }
        if (past < 6000) break;
        snprintf(t, sizeof t, "%zu places, was %zu", n, d.had); demoResult(n + 1 == d.had && endStays(), "undo", t); demoNext(kDemoBack); break;
    case kDemoBack:
        if (!d.did) { if (n > kMaxStops || !n) { demoNext(kDemoRun); break; } keep(); demoSay("Round trip: back to where you are now"); { float to[3] = {me.pos[0], me.pos[1], me.pos[2]}; roadBeside(me.pos, to); d.end[0] = to[0]; d.end[1] = to[1]; } roundTrip(rows, me.pos); break; }
        if (past < 6000) break;
        snprintf(t, sizeof t, "%zu places, was %zu, %.0f m", n, d.had, demoMetres(me.pos)); demoResult(n == d.had + 1 && endStays() && demoMetres(me.pos) > 0, "a round trip", t); undoLast(n); demoNext(kDemoRun); break;
    case kDemoRun: {                               // a suggested route, and back to the one there was
        static size_t want; static SavedRoute was; static unsigned passed;
        if (!d.did) {
            g_find.next = 0; readPlaces(); const std::vector<Suggested> v = suggestedRoutes(g_find.all, me.pos); sayIdeas(v);
            if (v.empty()) { say("GpsTools: demo, a suggested route: left out, nothing discovered for one"); demoNext(kDemoDrive); break; }
            was = {}; for (const Marker& m : rows) was.places.push_back({m.x, m.y, m.z, m.poi}); passed = g_stopsPassed; keep(); want = v[0].route.places.size(); demoSay(("Suggested route: " + v[0].route.name).c_str()); loadRoute(v[0].route, "demo, a suggested route"); if (v[0].sort) { undoJoin(); askShortest(rowsNow()); } break; }
        if (past < 8000) break;
        snprintf(t, sizeof t, "%zu places, wanted %zu, %.0f m", n, want, demoMetres(me.pos)); const size_t gone = g_stopsPassed - passed; demoResult(n + gone == want, "a suggested route", t); undoLast(n);
        { SavedRoute is; for (const Marker& m : rowsNow()) is.places.push_back({m.x, m.y, m.z, m.poi}); if (!sameRoute(is, was)) { say("GpsTools: demo, one undo did not bring the route back%s", gone ? ", a stop was passed" : ""); if (!was.places.empty()) loadRoute(was, "demo, the route before that"); } }
        demoNext(kDemoDrive); break; }
    case kDemoDrive:
        if (!d.did) { keep(); d.most = n; demoSay("Follow the line on the road"); g_drive = true; d.stoodAt = 0; d.jumped = 0; d.jumps = 0; d.rolls = 0; d.waited = d.looked = d.closer = 0; g_demoSkips = mode == 1; { float end[3], left = 0, seconds = 0; bool more; d.guess = waypointAt(end) && tripLeft(end, stopsNow().size(), me.pos, left, seconds, more) ? seconds : 0; d.metres = d.guess ? left : 0; } demoTell(mode == 1 ? "fast" : mode == 3 ? "empty" : "real"); break; }
        static uint64_t none; if (n) none = 0; else if (!none) none = now;      // the waypoint is away for a moment when we pass the end: seen here before stopsTick sees it
        if (now - d.looked >= 1000) { if (d.looked && std::hypot(me.pos[0] - d.was[0], me.pos[1] - d.was[1]) < 0.5f) d.waited += now - d.looked; d.looked = now; memcpy(d.was, me.pos, 8); }
        if (n == 1 && std::hypot(rows[0].x - me.pos[0], rows[0].y - me.pos[1]) < 45) { if (!d.near_ || std::hypot(me.pos[0] - d.was[0], me.pos[1] - d.was[1]) > 1) d.near_ = now; } else d.near_ = 0;
        d.toNext = n ? demoMetres(me.pos) : 0;      // 0: not known now. No nearer to the next place for a long time: stuck, or going round and round
        if (n != d.to || !d.closer || (d.toNext > 0 && (d.least <= 0 || d.toNext < d.least - 10))) { d.to = n; d.least = d.toNext; d.closer = now; }
        static float seen[2]; if (d.toNext <= 0 && std::hypot(me.pos[0] - seen[0], me.pos[1] - seen[1]) > 150) { memcpy(seen, me.pos, 8); d.closer = now; }      // not known how far, as on a route of many kilometres: getting on is enough
        d.stuck = mode >= 2 && now - d.closer > kDemoStuck; if (d.stuck) { say("GpsTools: demo, stuck: %.0f m of the route left, never less than %.0f m, at %.0f, %.0f", d.toNext, d.least, me.pos[0], me.pos[1]); g_drive = false; }
        d.road = past > 6000 && demoRoadEnds(me, rows);
        if (!d.stuck && !d.road && !(d.near_ && now - d.near_ > 5000) && g_drive && (n || now - none < 1500 || (g_endGone && now - g_endGone < 1500)) && past < (mode == 1 ? 600000 : 2400000)) {
            if (mode == 1) { if (past < 6000) d.stoodAt = 0; else if (me.vehicle) demoJump(me, rows); }
            else if (past < 28000 && d.waited >= 3000 && d.rolls < int(d.waited / 3000) && ++d.rolls) demoTell("roll");      // the game often only begins once the car moves; the script does nothing when it has begun
            break;
        }
        say("GpsTools: demo, auto drive takes %.1f times what the roads say", paceNow(true));
        say("GpsTools: demo, the drive ends:%s%s%s%s%s", d.stuck ? " stuck" : "", d.road ? " the road ends" : "", d.near_ && now - d.near_ > 5000 ? " there" : "", g_drive ? "" : " auto drive is off", n ? "" : " no places left");
        { const size_t left = n; if (mode == 1) snprintf(t, sizeof t, "%zu of %zu places passed in %.0f s, the route was %.0f m, %d jumps", d.most - std::min(d.most, left), d.most, past / 1000., d.metres, d.jumps); else snprintf(t, sizeof t, "%zu of %zu places in %.0f s, %.0f s of it standing still, over %.0f m; expected %.0f s", d.most - std::min(d.most, left), d.most, past / 1000., d.waited / 1000., d.metres, d.guess); demoResult(!left || d.road || (left == 1 && std::hypot(rows[0].x - me.pos[0], rows[0].y - me.pos[1]) < 60), "the drive", t); } g_drive = false; demoNext(kDemoAgain); break;
    case kDemoAgain:                               // where it just arrived is a suggestion now
        if (past < 5000) break;
        { g_find.next = 0; readPlaces(); const std::vector<Suggested> v = suggestedRoutes(g_find.all, me.pos); sayIdeas(v); AcquireSRWLockShared(&g_recentLock); const size_t been = g_recent.size(); ReleaseSRWLockShared(&g_recentLock); if (mode >= 2) { snprintf(t, sizeof t, "%zu remembered", been); demoResult(been > 0, "the last destination", t); } } demoEnd(nullptr); break;
    }
}
