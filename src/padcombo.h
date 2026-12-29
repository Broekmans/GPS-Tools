// Auto drive on and off while driving: with a key, or with two buttons of the controller, the first held and the second with it for a moment (normally the left stick pressed in,
// and A). Included by plugin.cpp only, runs in the tick. What the game sees: the first as always. The second not, from when it goes down with the first already in; when it comes
// up too soon the game gets a short press after all.
#pragma once
constexpr uint64_t kComboHold = 350;              // ms
void driveToggle(bool on, const char* how) {
    float end[3]; if (g_drive) { g_drive = false; say("GpsTools: auto drive off, with %s", how); return; }
    const char* no = !on ? "Turn GPS Tools on first" : inMission() ? "Not during a mission" : !waypointAt(end) ? "Set a route on the map first" : nullptr;
    if (!no) { g_drive = true; say("GpsTools: auto drive on, with %s", how); return; }
    say("GpsTools: auto drive not begun with %s: %s", how, no); if (g_host->size < sizeof(Host) || !g_host->emit) return;
    const std::string t = std::string("{\"title\":\"Auto drive\",\"note\":\"") + no + "\"}"; Str name{"gps_tools:popup", 15}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0);
}
void comboTick() {
    static bool armed, before; static uint64_t since; static bool fired; const uint64_t now = GetTickCount64(); HWND w;
    AcquireSRWLockShared(&g_playerLock); const bool driving = g_player.n && g_player.vehicle && now - g_player.at < 3000; ReleaseSRWLockShared(&g_playerLock);
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; const int key = driveKeyOf(g_cfg), chosen = g_cfg.padDrive; ReleaseSRWLockShared(&g_cfgLock); const bool front = gameInFront(w), map = (g_mapSeen && now - g_mapSeen < 500) || openList();
    // which of the two was used last: the keyboard or a controller
    { static bool pad; bool typed = false; for (int k : {0x57, 0x41, 0x53, 0x44, VK_SPACE}) typed |= (GetAsyncKeyState(k) & 0x8000) != 0;      // W A S D
      const PadState p = front ? padState() : PadState{}; if (p.buttons || std::hypot(p.x, p.y) > 0.4f) pad = true; else if (typed) pad = false; if (front) g_padLast = pad && p.there; }
    { static bool was = true; const bool down = key && front && (GetAsyncKeyState(key) & 0x8000); if (down && !was && !g_picking && !map && (driving || g_drive)) driveToggle(on, "a key"); was = down || g_picking; }
    static int first = 7, second = 0; if (!armed && chosen > 0) { first = kPadFirst[(chosen - 1) / 4]; second = (chosen - 1) % 4; g_padSecond = second; }
    if (!front || !driving || map || (!armed && chosen < 1)) { armed = before = false; since = 0; g_padArm = 0; return; }
    const uint32_t b = padNow(); const bool stick = b >> first & 1, a = b >> second & 1;
    if (!armed && stick && !before && !a && driving) armed = padTaken() > 0;      // the second was down first: that means something to the game
    if (armed && !stick && !a) armed = false;
    before = stick; g_padArm = armed ? now + 400 : 0;
    if (!armed || !a) { if (since && !fired) g_padPulseA = now + 100; since = 0; return; }
    if (!since) { since = now; fired = false; }
    if (fired || !stick || now - since < kComboHold) return;
    fired = true; driveToggle(on, "the controller");
}
