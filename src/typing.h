// Typing a name in the window on the open map. The game listens to the letters meanwhile (R closes the map), so for as long as the typing lasts Windows
// hands the keys to us first and we keep them: with a keyboard hook, which goes again after Enter, Esc, a click or the map closing. Keys pressed while
// another program is in front are passed on unseen, and so are Alt, the Windows key and the function keys. Nothing is stored but the name.
// Included by undo.h only.
#pragma once

constexpr size_t kMostTyped = 32;
enum { kTypeOff, kTypeOn, kTypeDone, kTypeCancel };
struct Typing { int state = kTypeOff; std::wstring text; bool fresh = false; SavedRoute route; } g_type;      // guarded by g_renameLock. fresh: the old name is still there, the first letter replaces it
SRWLOCK g_renameLock = SRWLOCK_INIT; SavedRoute g_naming; bool g_nameWaits, g_nameAsked;      // the other way: once the map is closed. waits: until then; asked: the script has it
bool g_kept[256], g_ctrl, g_shift, g_altGr, g_caps; wchar_t g_dead; std::atomic<bool> g_typeThread{false}, g_typeStop{false};      // kept: its press was ours, so its release is too

std::string utf8(const std::wstring& w) { char t[160]; const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), t, sizeof t, nullptr, nullptr); return std::string(t, n > 0 ? n : 0); }
std::wstring wide(const std::string& s) { wchar_t t[160]; const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), t, 160); return std::wstring(t, n > 0 ? n : 0); }
bool nameLetter(wchar_t c) { return c >= 32 && c != 127 && c != L'"' && c != L'\\' && c != L'|' && !(c >= 0xD800 && c < 0xE000); }
void typeLetter(wchar_t c) { if (!nameLetter(c)) return; if (g_type.fresh) { g_type.text.clear(); g_type.fresh = false; } if (g_type.text.size() < kMostTyped) g_type.text += c; }
void typeText(const KBDLLHOOKSTRUCT& k) {         // what the key gives in the player's own keyboard layout, accents included
    BYTE state[256] = {}; if (g_shift) state[VK_SHIFT] = 0x80; if (g_caps) state[VK_CAPITAL] = 1; if (g_altGr) state[VK_CONTROL] = state[VK_MENU] = 0x80;
    wchar_t t[8]; HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr)); if (!layout) layout = GetKeyboardLayout(0);
    { const BYTE none[256] = {}; wchar_t old[8]; for (int i = 0; i < 3 && ToUnicodeEx(VK_SPACE, MapVirtualKeyW(VK_SPACE, 0), none, old, 8, 0, layout) >= 1 && old[0] != L' '; i++) {} }      // an accent that waits in Windows, another program asked for it: it came before every letter. Our own is in g_dead
    const int n = ToUnicodeEx(k.vkCode, k.scanCode, state, t, 8, 4, layout);      // 4: leave the keyboard's own state alone
    if (n < 0) { if (g_dead) typeLetter(g_dead); g_dead = t[0]; return; }
    if (n < 1) return;
    if (const wchar_t d = g_dead) {               // an accent before a letter
        g_dead = 0; const wchar_t mark = d == L'\'' || d == 0xB4 ? 0x301 : d == L'`' ? 0x300 : d == L'^' ? 0x302 : d == L'~' ? 0x303 : d == L'"' || d == 0xA8 ? 0x308 : 0;
        const wchar_t two[2] = {t[0], mark}; wchar_t one[4]; if (mark && t[0] != L' ' && FoldStringW(MAP_PRECOMPOSED, two, 2, one, 4) == 1) { typeLetter(one[0]); return; }
        typeLetter(d); if (t[0] == L' ') return;
    }
    for (int i = 0; i < n; i++) typeLetter(t[i]);
}
bool typeKey(const KBDLLHOOKSTRUCT& k, bool down) {      // true: the game does not get it
    const DWORD v = k.vkCode; if (v > 255) return false;
    const bool on = g_type.state == kTypeOn; HWND w;
    if (v == VK_LMENU || v == VK_RMENU || v == VK_MENU) { g_altGr = v == VK_RMENU && down; return false; }
    if (v == VK_LWIN || v == VK_RWIN || v == VK_CAPITAL || (v >= VK_F1 && v <= VK_F24) || v == VK_SNAPSHOT || (v >= VK_BROWSER_BACK && v <= VK_LAUNCH_APP2)) { if (v == VK_CAPITAL && down) g_caps = !g_caps; return false; }
    if (v == VK_LSHIFT || v == VK_RSHIFT || v == VK_SHIFT) g_shift = down;
    if (v == VK_LCONTROL || v == VK_RCONTROL || v == VK_CONTROL) g_ctrl = down;
    if (!down) { const bool ours = g_kept[v]; g_kept[v] = false; return ours; }
    if (!on || !gameInFront(w) || (k.flags & LLKHF_ALTDOWN && !g_altGr)) return g_kept[v];      // a key that repeats after Enter is still ours
    g_kept[v] = true;
    if (v == VK_RETURN) { if (g_dead) typeLetter(g_dead); g_type.state = kTypeDone; }
    else if (v == VK_ESCAPE) g_type.state = kTypeCancel;
    else if (v == VK_BACK) { if (g_dead) g_dead = 0; else if (g_type.fresh) g_type.text.clear(); else if (!g_type.text.empty()) g_type.text.pop_back(); g_type.fresh = false; }
    else if (!g_ctrl || g_altGr) typeText(k);
    return true;
}
LRESULT CALLBACK typeHook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) { AcquireSRWLockExclusive(&g_renameLock); const bool ours = typeKey(*reinterpret_cast<const KBDLLHOOKSTRUCT*>(l), w == WM_KEYDOWN || w == WM_SYSKEYDOWN); ReleaseSRWLockExclusive(&g_renameLock); if (ours) return 1; }
    return CallNextHookEx(nullptr, code, w, l);
}
DWORD WINAPI typeThread(void*) {
    HINSTANCE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&typeThread), &self);
    const HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, typeHook, self, 0); uint64_t end = 0;
    if (!hook) { AcquireSRWLockExclusive(&g_renameLock); if (g_type.state == kTypeOn) { g_type.state = kTypeOff; g_naming = g_type.route; g_nameWaits = true; } ReleaseSRWLockExclusive(&g_renameLock); hostLog(3, "GpsTools: Windows does not hand over the keys, names are typed after closing the map"); }
    while (hook && !g_typeStop) {
        MSG m; MsgWaitForMultipleObjects(0, nullptr, FALSE, 30, QS_ALLINPUT); while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        const uint64_t now = GetTickCount64(), map = std::max<uint64_t>(g_mapSeen, g_openSeen); AcquireSRWLockExclusive(&g_renameLock);
        if (g_type.state == kTypeOn && (now > map + 700)) { g_type.state = kTypeOff; g_naming = g_type.route; g_nameWaits = true; }      // the map was closed all the same: then the other way
        bool held = false; for (bool k : g_kept) held |= k; const bool on = g_type.state == kTypeOn; if (on) end = 0; else if (!end) end = now;
        const bool stop = !on && (!held || now - end > 1500); if (stop) g_typeThread = false; ReleaseSRWLockExclusive(&g_renameLock); if (stop) break;      // the releases of our keys are ours too
    }
    if (hook) UnhookWindowsHookEx(hook);
    g_typeThread = false; return 0;
}
void typeEnd() { g_typeStop = true; for (int i = 0; i < 50 && g_typeThread; i++) Sleep(20); }      // the plugin goes
bool typeStart(const SavedRoute& r) {
    AcquireSRWLockExclusive(&g_renameLock); g_type = {kTypeOn, wide(r.name).substr(0, kMostTyped), true, r}; g_dead = 0; g_ctrl = g_shift = g_altGr = false; g_caps = GetKeyState(VK_CAPITAL) & 1;
    bool run = g_typeThread; if (!run) { memset(g_kept, 0, sizeof g_kept); g_typeThread = true; } ReleaseSRWLockExclusive(&g_renameLock); if (run) return true;
    if (HANDLE t = CreateThread(nullptr, 0, typeThread, nullptr, 0, nullptr)) { CloseHandle(t); return true; }
    AcquireSRWLockExclusive(&g_renameLock); g_type.state = kTypeOff; g_typeThread = false; ReleaseSRWLockExclusive(&g_renameLock); return false;
}
void typeCommit() { AcquireSRWLockExclusive(&g_renameLock); if (g_type.state == kTypeOn) g_type.state = kTypeDone; ReleaseSRWLockExclusive(&g_renameLock); }      // a click
bool typingNow(const SavedRoute* r, std::string* text = nullptr, bool* fresh = nullptr) {
    AcquireSRWLockShared(&g_renameLock); const bool is = g_type.state == kTypeOn && (!r || (g_type.route.name == r->name && sameRoute(g_type.route, *r))); if (is && text) { *text = utf8(g_type.text); *fresh = g_type.fresh; } ReleaseSRWLockShared(&g_renameLock); return is;
}
