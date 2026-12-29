// The window of the map without the map: for Mission Control, the window of the test runs. Only for as long as a script asks for it: with the event
// gps_tools:window, "1 0" ten times a second or more, "1 1" while the left button is down there. With a controller it goes from button to button: on gps_tools:spots
// the answer is gps_tools:at, "x,y,w,h;..." in 1/10000 of the game's window. Included by plugin.cpp only.
#pragma once
std::atomic<bool> g_spotsAsked{false};
void onWindow(void*, const Str*, const Str* text) {
    char s[16] = {}; if (!text || !text->p || text->n < 3 || text->n >= sizeof s) return;
    memcpy(s, text->p, text->n); int on = 0, down = 0; if (sscanf(s, "\"%d %d", &on, &down) < 1) return;
    g_openDown = on && down; g_openSeen = on ? GetTickCount64() : 0;
}
void onSpots(void*, const Str*, const Str*) { g_spotsAsked = true; }
std::string listSpots() {                         // everything there that can be clicked
    AcquireSRWLockShared(&g_listLock); const MapList l = g_list; ReleaseSRWLockShared(&g_listLock);
    const RECT r = listRect(l); const float s = listScale(l), w = float(l.game.right - l.game.left), h = float(l.game.bottom - l.game.top); if (w < 1 || h < 1 || s <= 0) return ""; const std::vector<Place> all = listPlaces(l, false);
    std::string t; char one[64];
    for (const Place& p : all) { snprintf(one, sizeof one, "%s%.0f,%.0f,%.0f,%.0f", t.empty() ? "" : ";", (r.left - l.game.left + p.x0 * s) / w * 10000, (r.top - l.game.top + p.y0 * s) / h * 10000, (p.x1 - p.x0) * s / w * 10000, (p.y1 - p.y0) * s / h * 10000); t += one; }
    return t;
}
void openListTick() {
    const bool open = openList(); if (open) listFrame();
    if (g_spotsAsked.exchange(false) && open) { const std::string t = "\"" + listSpots() + "\""; Str name{"gps_tools:at", 12}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0); }
    if (g_shutAsked.exchange(false)) { Str name{"gps_tools:shut", 14}, one{"\"1\"", 3}; g_host->emit(g_host->ctx, &name, &one, 0); }      // its X: who asked for the window stops asking
}      // what the map does once a frame; the ticks stand still while that is open
