// Auto drive: the game's own, which it only offers with the cinematic camera. The button in the window on the map asks for it (g_drive), and once the map is closed
// scripts/gps_tools_ui.luau switches it on: "gps_tools:drive", "1" twice a second while it is wanted, "0" when it is not any more. When it ends there, or cannot
// begin, the script says so with "gps_tools:driven". Without word from here the script stops by itself. Nothing of the route is changed for it.
// Included by plugin.cpp only, runs in the tick.
#pragma once

void onDriven(void*, const Str*, const Str*) { if (g_drive) { g_drive = false; say("GpsTools: auto drive ended"); } }
void driveSay(const char* word) { Str name{"gps_tools:drive", 15}, text{word, strlen(word)}; g_host->emit(g_host->ctx, &name, &text, 0); }
void driveTick() {
    static bool told; static uint64_t next, gone; const uint64_t now = GetTickCount64(), map = g_mapSeen;
    if (g_host->size < sizeof(Host) || !g_host->emit) { g_drive = false; return; }
    if (g_drive) {
        AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock); float end[3];
        if (waypointAt(end)) gone = 0; else if (!gone) gone = now;      // it is away for a moment when the route changes
        const char* why = !on ? "GPS Tools is switched off" : scripted(); if (!why && gone && now - gone > 1500) why = "there is no route any more";
        if (why) { g_drive = false; gone = 0; say("GpsTools: auto drive off, %s", why); }
    } else gone = 0;
    if (!g_drive) { if (told) driveSay("\"0\""); told = false; next = 0; return; }
    if ((map && now - map < 250) || now < next) return;
    if (!told) say("GpsTools: auto drive asked for"); told = true; next = now + 500; driveSay("\"1\"");
}
