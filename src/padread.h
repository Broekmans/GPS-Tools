// Reading the controller, and keeping it from the game while the window on the map is in use. The game reads it through SDL and through XInput. Only in memory, and put back at
// the end; it hides nothing unless the map's update said so less than half a second ago. Included by maplist.h only.
#pragma once
enum { kPadFaces = 4, kPadLeft = 9, kPadRight = 10, kPadUp = 11, kPadDown = 12, kPadButtons = 15 };      // SDL's numbers: 0 to 3 are A, B, X, Y (cross, circle, square, triangle), 4 is View (create), 7 and 8 are the sticks pressed in, 9 and 10 the shoulders, 11 to 14 the d-pad: up, down, left, right
constexpr int kPadStart = 6;                      // the game holds it down for as long as the pause menu is open (seen 2026-12-29). Hidden and shown again it looks like a new press, and that closes the map: so it is never hidden, and never looked at
constexpr WORD kXButton[kPadButtons] = {0x1000, 0x2000, 0x4000, 0x8000, 0x20, 0, 0x10, 0x40, 0x80, 0x100, 0x200, 1, 2, 4, 8}, kXAll = 0xF3FF;      // the same buttons in XInput
struct PadState { uint32_t buttons = 0; float x = 0, y = 0; bool there = false, ps = false; };      // the left stick from -1 to 1, down and right are positive; ps: a PlayStation controller
struct XPad { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
using XGet = DWORD (WINAPI*)(DWORD, XPad*);
std::atomic<uint64_t> g_padHide{0}, g_padStickHide{0}, g_padPulse{0}, g_padArm{0}, g_padPulseA{0}, g_padSteps{0};      // until when: everything is hidden, the button for the window on the map is, it is pressed after all; the second one for auto drive is (padcombo.h), it is pressed after all
std::atomic<bool (*)(void*, int)> g_sdlButton{nullptr}; std::atomic<int16_t (*)(void*, int)> g_sdlAxis{nullptr}; std::atomic<XGet> g_gameX{nullptr};      // what the game would have asked

// All controllers together, now. An Xbox one straight from Windows, others from SDL: one way only. Not the ones a program makes up from the keyboard and the mouse.
PadState padState() {
    static uint32_t* (*list)(int*); static void* (*open)(uint32_t); static bool (*button)(void*, int); static int16_t (*axis)(void*, int); static bool (*made)(uint32_t); static void (*release)(void*); static int (*type)(void*); static XGet sys, any;
    static SRWLOCK lock = SRWLOCK_INIT; static uint32_t ids[4]; static PadState is; static int count; static DWORD who; static bool known; static uint64_t nextLook, nextPads, nextX, last; const uint64_t now = GetTickCount64();
    AcquireSRWLockExclusive(&lock);               // the tick and the map's update both ask
    if (now == last) { const PadState b = is; ReleaseSRWLockExclusive(&lock); return b; }
    last = now; is = {};
    if ((!button || !sys) && now >= nextLook) {
        nextLook = now + 5000; auto get = [](HMODULE h, const char* n) { return reinterpret_cast<void*>(GetProcAddress(h, n)); };
        if (HMODULE h = button ? nullptr : GetModuleHandleW(L"SDL3.dll")) {
            list = reinterpret_cast<uint32_t* (*)(int*)>(get(h, "SDL_GetGamepads")); open = reinterpret_cast<void* (*)(uint32_t)>(get(h, "SDL_GetGamepadFromID")); made = reinterpret_cast<bool (*)(uint32_t)>(get(h, "SDL_IsJoystickVirtual")); axis = reinterpret_cast<int16_t (*)(void*, int)>(get(h, "SDL_GetGamepadAxis"));
            type = reinterpret_cast<int (*)(void*)>(get(h, "SDL_GetGamepadType")); release = reinterpret_cast<void (*)(void*)>(get(h, "SDL_free")); if (list && open && made && release) button = reinterpret_cast<bool (*)(void*, int)>(get(h, "SDL_GetGamepadButton"));
        }
        wchar_t path[MAX_PATH]; const UINT n = GetSystemDirectoryW(path, MAX_PATH - 20); if (!sys && n && n < MAX_PATH - 20) { wcscat(path, L"\\xinput1_4.dll"); if (HMODULE h = GetModuleHandleW(path)) sys = reinterpret_cast<XGet>(get(h, "XInputGetState")); }
        for (const wchar_t* d : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) if (HMODULE h = any ? nullptr : GetModuleHandleW(d)) any = reinterpret_cast<XGet>(get(h, "XInputGetState"));
    }
    auto windows = [&](XGet get, DWORD most) {
        if (!get || (!known && now < nextX)) return;
        XPad s{}; if (!known) { for (who = 0; who < most && get(who, &s); who++) {} known = who < most; } else known = !get(who, &s);
        if (!known) { nextX = now + 3000; return; }      // asking for a controller that is not there is slow
        for (int b = 0; b < kPadButtons; b++) if (s.buttons & kXButton[b]) is.buttons |= 1u << b;
        is.x = s.lx / 32767.f; is.y = -s.ly / 32767.f; is.there = true;
    };
    windows(sys, 4);
    if (!is.there && button) {
        if (now >= nextPads) { nextPads = now + 2000; count = 0; int n = 0; if (uint32_t* p = list(&n)) { for (int i = 0; i < n && count < 4; i++) if (!made(p[i])) ids[count++] = p[i]; release(p); } }
        auto* ask = g_sdlButton.load(); auto* stick = g_sdlAxis.load(); if (!ask) ask = button; if (!stick) stick = axis;      // past our own answers
        for (int i = 0; i < count; i++) if (void* pad = open(ids[i])) {      // only the ones the game has open
            is.there = true; for (int b = 0; b < kPadButtons; b++) if (ask(pad, b)) is.buttons |= 1u << b;
            if (stick) { const float x = stick(pad, 0) / 32767.f, y = stick(pad, 1) / 32767.f; if (std::hypot(x, y) > std::hypot(is.x, is.y)) { is.x = x; is.y = y; } }
            const int t = type ? type(pad) : 0; is.ps = t >= 4 && t <= 6;
        }
    }
    else if (!is.there && !sys) windows(any, 1);
    is.buttons &= ~(1u << kPadStart); if (is.there) g_padPs = is.ps;
    const PadState b = is; ReleaseSRWLockExclusive(&lock); return b;
}
std::atomic<bool> g_padLast{false};               // the controller was used last, not the keyboard
std::atomic<int> g_padWindow{7}, g_padSecond{0};      // which button is meant by the first two and the last two of those above; -1: none
bool padHidden() { return GetTickCount64() < g_padHide; }
bool padSteps() { return GetTickCount64() < g_padSteps; }      // the tutorial has A and B, the rest stays with the game: the stick moves the map
uint32_t padNow() { return padHidden() ? 0 : padState().buttons & ~(padSteps() ? 3u : 0u); }      // for everything but the window: what the game sees

bool padSays(int b, bool down) {                  // what the game hears of a button
    if (b < 2 && padSteps()) return false;
    const uint64_t now = GetTickCount64(); if (b == g_padWindow && now < g_padStickHide) return now < g_padPulse;
    return b == g_padSecond ? now < g_padPulseA || (down && now >= g_padArm) : down;
}
bool sdlButtonOurs(void* p, int b) { const bool down = g_sdlButton.load()(p, b); return b == kPadStart ? down : !padHidden() && padSays(b, down); }
int16_t sdlAxisOurs(void* p, int a) { return padHidden() ? 0 : g_sdlAxis.load()(p, a); }
DWORD WINAPI gameXOurs(DWORD i, XPad* s) {
    const DWORD r = g_gameX.load()(i, s); if (r || !s) return r;
    static std::atomic<int> was{0}; static std::atomic<DWORD> changed{0}; const bool all = padHidden(); WORD b = s->buttons & kXButton[kPadStart]; if (!all) { b = s->buttons & ~kXAll; for (int i = 0; i < kPadButtons; i++) if (i == kPadStart ? (s->buttons & kXButton[i]) != 0 : padSays(i, (s->buttons & kXButton[i]) != 0)) b |= kXButton[i]; }
    const int now = all ? 1 : (b ^ s->buttons) << 1; if (was.exchange(now) != now) changed++;
    s->packet += changed;                         // a state with the same number may be skipped
    s->buttons = b; if (all) { s->lt = s->rt = 0; s->lx = s->ly = s->rx = s->ry = 0; }
    return r;
}
// SDL's functions all go through a table of its own; XInput is in the game's list of imports.
struct PadSlot { std::atomic<uintptr_t>* at = nullptr; uintptr_t was = 0, ours = 0; } g_padSlots[3];
bool padSwap(PadSlot& s, void* at_, uintptr_t ours, uintptr_t& was) { DWORD old; if (!VirtualProtect(at_, 8, PAGE_READWRITE, &old)) return false; s.at = static_cast<std::atomic<uintptr_t>*>(at_); s.ours = ours; was = s.was = s.at->load(); return true; }
void* sdlSlot(const char* fn) {
    HMODULE h = GetModuleHandleW(L"SDL3.dll"); auto* c = h ? reinterpret_cast<uint8_t*>(GetProcAddress(h, fn)) : nullptr; if (!c) return nullptr;
    if (c[0] == 0x48) c++;
    if (c[0] != 0xFF || c[1] != 0x25) return nullptr;
    int32_t far_; memcpy(&far_, c + 2, 4); void* slot = c + 6 + far_; MEMORY_BASIC_INFORMATION m; return VirtualQuery(slot, &m, sizeof m) && m.AllocationBase == h && (m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) ? slot : nullptr;
}
void* importSlot(const char* fn) {
    auto* b = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)); auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew); const auto dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (!dir.VirtualAddress) return nullptr;
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(b + dir.VirtualAddress); d->Name; ++d) if (d->OriginalFirstThunk) {
        auto* n = reinterpret_cast<IMAGE_THUNK_DATA64*>(b + d->OriginalFirstThunk); auto* f = reinterpret_cast<IMAGE_THUNK_DATA64*>(b + d->FirstThunk);
        for (; n->u1.AddressOfData; ++n, ++f) if (!(n->u1.Ordinal & IMAGE_ORDINAL_FLAG64) && !strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(b + n->u1.AddressOfData)->Name, fn)) return &f->u1.Function;
    }
    return nullptr;
}
int padTaken() {                                  // how many ways to the controller go through us: done once, when one is used on the map or for auto drive
    static int done = -1; if (done >= 0) return done;
    done = 0; uintptr_t was; const char* sdl[2] = {"SDL_GetGamepadButton", "SDL_GetGamepadAxis"}; void* slots[3] = {sdlSlot(sdl[0]), sdlSlot(sdl[1]), importSlot("XInputGetState")};
    if (slots[0] && slots[1]) {
        if (padSwap(g_padSlots[0], slots[0], reinterpret_cast<uintptr_t>(&sdlButtonOurs), was)) { g_sdlButton = reinterpret_cast<bool (*)(void*, int)>(was); g_padSlots[0].at->store(g_padSlots[0].ours); done++; }
        if (padSwap(g_padSlots[1], slots[1], reinterpret_cast<uintptr_t>(&sdlAxisOurs), was)) { g_sdlAxis = reinterpret_cast<int16_t (*)(void*, int)>(was); g_padSlots[1].at->store(g_padSlots[1].ours); done++; }
    }
    if (slots[2] && padSwap(g_padSlots[2], slots[2], reinterpret_cast<uintptr_t>(&gameXOurs), was)) { g_gameX = reinterpret_cast<XGet>(was); g_padSlots[2].at->store(g_padSlots[2].ours); done++; }
    say("GpsTools: a controller, %d of 3 ways to it can be kept from the game", done); return done;
}
void padGiveBack() { g_padHide = g_padStickHide = g_padArm = g_padSteps = 0; for (PadSlot& s : g_padSlots) if (s.at) { uintptr_t ours = s.ours; s.at->compare_exchange_strong(ours, s.was); } }      // not when someone else came after us
struct PadUi { bool focus = false, down = false, seen = false, ps = false; POINT mouse{}; } g_padUi;      // written by the map's update; focus: the controller is for the window; seen: the last thing used was the controller
