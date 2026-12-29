// Places the player wants to stay away from: held on the map for longer than it takes to add a stop. Routes go round them the way they go round wanted
// areas, unless there is no other road. They are rows in the tab Saved, a click there forgets one. Kept in memory only, gone when the game closes.
// Included by markers.h only. The map's own update writes them, the route search reads them.
#pragma once

constexpr float kAvoidCost = 2500;      // for a metre inside, ten times kHeatCost: the player asked for it, so a few extra corners are no reason to go through (that was 1 in 5 trips)
constexpr float kAvoidRadius = 120; constexpr size_t kMostAvoided = 8; constexpr uint64_t kAvoidTime = 1500;      // metres; places; ms the button is down
SRWLOCK g_avoidLock = SRWLOCK_INIT; std::vector<HeatArea> g_avoid;
std::vector<HeatArea> avoidNow() { AcquireSRWLockShared(&g_avoidLock); std::vector<HeatArea> v = g_avoid; ReleaseSRWLockShared(&g_avoidLock); return v; }
std::atomic<bool> g_allNew{false};      // the next search has to look at everything again
std::atomic<int> g_rounds{0};           // how often the route turns round
void avoidRedraw() { g_allNew = true; AcquireSRWLockExclusive(&g_markLock); g_routed.clear(); g_haveRouted = true; g_drawAgain = true; ReleaseSRWLockExclusive(&g_markLock); }      // mapTick draws the route again
void avoidAdd(float x, float y) {
    HeatArea a{}; a.x = x; a.y = y; a.r = kAvoidRadius; a.low[0] = x - a.r; a.low[1] = y - a.r; a.high[0] = x + a.r; a.high[1] = y + a.r;
    AcquireSRWLockExclusive(&g_avoidLock); for (size_t i = 0; i < g_avoid.size();) if (std::hypot(g_avoid[i].x - x, g_avoid[i].y - y) < a.r / 2) g_avoid.erase(g_avoid.begin() + i); else i++;
    g_avoid.push_back(a); if (g_avoid.size() > kMostAvoided) g_avoid.erase(g_avoid.begin()); ReleaseSRWLockExclusive(&g_avoidLock);
    say("GpsTools: routes stay %.0f m away from %.0f, %.0f", a.r, x, y); avoidRedraw();
}
void avoidForget(size_t i) {
    AcquireSRWLockExclusive(&g_avoidLock); const bool is = i < g_avoid.size(); if (is) { say("GpsTools: routes may pass %.0f, %.0f again", g_avoid[i].x, g_avoid[i].y); g_avoid.erase(g_avoid.begin() + i); } ReleaseSRWLockExclusive(&g_avoidLock);
    if (is) avoidRedraw();
}
