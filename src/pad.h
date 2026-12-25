// The controller, only looked at: the game reads it through SDL (Xbox and PlayStation alike), XInput is only asked when SDL is not there.
// On the open map a long press of the button that sets the waypoint adds a stop, so no button of the game gets another meaning. Included by markers.h only.
#pragma once

constexpr uint64_t kLongPress = 400;              // ms
enum { kPadFaces = 4, kPadDown = 12, kPadButtons = 15 };      // SDL's numbers: 0 to 3 are A, B, X, Y (cross, circle, square, triangle), 12 is d-pad down

// The buttons that are down now, one bit each, of all controllers together. Not of the ones a program makes up from the keyboard and the mouse.
uint32_t padNow() {
    static uint32_t* (*list)(int*); static void* (*open)(uint32_t); static bool (*button)(void*, int); static bool (*made)(uint32_t); static void (*release)(void*); static DWORD (WINAPI* state)(DWORD, void*);
    static SRWLOCK lock = SRWLOCK_INIT; static uint32_t ids[4], bits; static int count; static uint64_t nextLook, nextPads, nextX, last; const uint64_t now = GetTickCount64();
    AcquireSRWLockExclusive(&lock);               // the tick and the map's update both ask
    if (now == last) { const uint32_t b = bits; ReleaseSRWLockExclusive(&lock); return b; }
    last = now; bits = 0;
    if ((!button || !state) && now >= nextLook) {
        nextLook = now + 5000; auto get = [](HMODULE h, const char* n) { return reinterpret_cast<void*>(GetProcAddress(h, n)); };
        if (HMODULE h = button ? nullptr : GetModuleHandleW(L"SDL3.dll")) {
            list = reinterpret_cast<uint32_t* (*)(int*)>(get(h, "SDL_GetGamepads")); open = reinterpret_cast<void* (*)(uint32_t)>(get(h, "SDL_GetGamepadFromID")); made = reinterpret_cast<bool (*)(uint32_t)>(get(h, "SDL_IsJoystickVirtual"));
            release = reinterpret_cast<void (*)(void*)>(get(h, "SDL_free")); if (list && open && made && release) button = reinterpret_cast<bool (*)(void*, int)>(get(h, "SDL_GetGamepadButton"));
        }
        for (const wchar_t* d : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) if (HMODULE h = state ? nullptr : GetModuleHandleW(d)) state = reinterpret_cast<DWORD (WINAPI*)(DWORD, void*)>(get(h, "XInputGetState"));
    }
    if (button) {
        if (now >= nextPads) { nextPads = now + 2000; count = 0; int n = 0; if (uint32_t* p = list(&n)) { for (int i = 0; i < n && count < 4; i++) if (!made(p[i])) ids[count++] = p[i]; release(p); } }
        for (int i = 0; i < count; i++) if (void* pad = open(ids[i])) for (int b = 0; b < kPadButtons; b++) if (button(pad, b)) bits |= 1u << b;      // only the ones the game has open
    }
    else if (state && now >= nextX) {
        struct { DWORD packet; WORD buttons; BYTE rest[10]; } s{};
        if (state(0, &s)) nextX = now + 3000;     // asking for a controller that is not there is slow
        else { static const WORD of[kPadButtons] = {0x1000, 0x2000, 0x4000, 0x8000, 0x20, 0, 0x10, 0x40, 0x80, 0x100, 0x200, 1, 2, 4, 8}; for (int b = 0; b < kPadButtons; b++) if (s.buttons & of[b]) bits |= 1u << b; }
    }
    const uint32_t b = bits; ReleaseSRWLockExclusive(&lock); return b;
}

constexpr uint32_t kMapPress = 0x2324150;         // bool(map cursor): asks what lies under the cursor, for a press; what it returns goes to +0xB1
const uint8_t kMapPressCode[16] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x40, 0xC5, 0xFB, 0x10};
struct { bool works = false, waits = false, used = false; int button = -1; uint64_t since[kPadFaces] = {}, up[kPadFaces] = {}, held[kPadFaces] = {}, frame = 0; void* cursor = nullptr; } g_press;
enum { kPressPlain, kPressWait, kPressShort, kPressLong, kPressDrop };

void padInit() { g_press.works = !memcmp(g_base + kMapPress, kMapPressCode, sizeof kMapPressCode); if (!g_press.works) hostLog(3, "GpsTools: the game handles a press on the map differently, no stops with a long press on a controller"); }

// Once per frame of the open map, before anything else: since when each button is down.
void padFrame(void* cursor, bool front) {
    auto& p = g_press; const uint64_t now = GetTickCount64(); const uint32_t b = p.works && front ? padNow() : 0;
    if (now - p.frame > 500 || cursor != p.cursor) { p.waits = p.used = false; for (int i = 0; i < kPadFaces; i++) p.since[i] = p.up[i] = 0; }      // the map was closed in between
    p.frame = now; p.cursor = cursor;
    for (int i = 0; i < kPadFaces; i++) {
        if (b >> i & 1) { if (!p.since[i]) p.since[i] = now; }
        else if (p.since[i]) { p.held[i] = now - p.since[i]; p.up[i] = now; p.since[i] = 0; if (i == p.button) p.used = false; }
    }
}

// A press for the waypoint, which the game may report when the button goes down or when it comes up. Which button that is, is seen from the controller: it can be changed in the settings.
int padPress() {
    auto& p = g_press; const uint64_t now = GetTickCount64(); int down = -1, up = -1;
    for (int i = 0; i < kPadFaces; i++) { if (p.since[i] && (down < 0 || p.since[i] > p.since[down])) down = i; if (p.up[i] && now - p.up[i] <= 150 && (up < 0 || p.up[i] > p.up[up])) up = i; }
    if (down >= 0) { if (p.used && down == p.button) return kPressDrop; p.button = down; if (now - p.since[down] >= kLongPress) { p.used = true; return kPressLong; } p.waits = true; return kPressWait; }
    if (up >= 0) { p.button = up; return p.held[up] >= kLongPress ? kPressLong : kPressShort; }
    return kPressPlain;
}
int padWaiting() {                                // while a press is kept back
    auto& p = g_press; const bool down = p.since[p.button] != 0; if (down && GetTickCount64() - p.since[p.button] < kLongPress) return kPressWait;
    p.waits = false; if (down) p.used = true; return down || p.held[p.button] >= kLongPress ? kPressLong : kPressShort;
}
