// The window on the open map when another program has the focus: it stays right above the game, so that anything lying over the game lies over it too.
// Windows only, no game in here: test/above.cpp uses it with windows of its own.
#pragma once
#include <windows.h>

inline bool gameWindowSeen(HWND game) { return game && IsWindow(game) && IsWindowVisible(game) && !IsIconic(game); }
// The visible window right above the game, other than ours; `next`: whether ours is right above the game already.
inline HWND aboveGame(HWND ours, HWND game, bool& next) {
    next = false; HWND a = GetWindow(game, GW_HWNDPREV);
    for (int i = 0; a && i < 500; i++, a = GetWindow(a, GW_HWNDPREV)) { if (a == ours) next = true; else if (IsWindowVisible(a)) return a; }
    return nullptr;
}
inline bool onTop(HWND w) { return (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; }
// front: the game has the focus, ours is above everything as before.
inline void placeOverGame(HWND ours, HWND game, bool front) {
    const UINT how = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW;
    if (front || onTop(game)) { if (!onTop(ours) || !IsWindowVisible(ours)) SetWindowPos(ours, HWND_TOPMOST, 0, 0, 0, 0, how); return; }
    bool next; const HWND a = aboveGame(ours, game, next); if (next && !onTop(ours) && IsWindowVisible(ours)) return;
    if (a && !onTop(a)) SetWindowPos(ours, a, 0, 0, 0, 0, how);
    else { if (onTop(ours)) SetWindowPos(ours, HWND_NOTOPMOST, 0, 0, 0, 0, how); else SetWindowPos(ours, HWND_TOP, 0, 0, 0, 0, how); }      // nothing ordinary lies above the game
}
