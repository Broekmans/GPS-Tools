// The window over the game, with small real windows for a second: above.exe
#include "../src/above.h"
#include <cstdio>
static int fails; 
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static HWND make(DWORD ex, int x) { return CreateWindowExW(ex | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, x, 0, 40, 40, nullptr, nullptr, nullptr, nullptr); }
static bool higher(HWND a, HWND b) { for (HWND w = GetWindow(b, GW_HWNDPREV); w; w = GetWindow(w, GW_HWNDPREV)) if (w == a) return true; return false; }
int main() {
    HWND game = make(0, 0), other = make(0, 10), ours = make(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT, 5); const UINT f = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW; const HWND before = GetForegroundWindow();
    SetWindowPos(game, HWND_TOP, 0, 0, 0, 0, f); placeOverGame(ours, game, true); CHECK(onTop(ours) && IsWindowVisible(ours) && higher(ours, game));
    SetWindowPos(other, HWND_TOP, 0, 0, 0, 0, f); placeOverGame(ours, game, false); CHECK(!onTop(ours) && higher(ours, game) && higher(other, ours) && IsWindowVisible(ours));      // another program over the game
    bool next; aboveGame(ours, game, next); CHECK(next); placeOverGame(ours, game, false); CHECK(higher(ours, game) && higher(other, ours));
    SetWindowPos(game, HWND_TOP, 0, 0, 0, 0, f); placeOverGame(ours, game, false); CHECK(higher(ours, game) && !onTop(ours));      // the game came up again, without the focus
    ShowWindow(ours, SW_HIDE); placeOverGame(ours, game, false); CHECK(IsWindowVisible(ours) && higher(ours, game));
    placeOverGame(ours, game, true); CHECK(onTop(ours)); CHECK(gameWindowSeen(game)); ShowWindow(game, SW_HIDE); CHECK(!gameWindowSeen(game)); DestroyWindow(game); CHECK(!gameWindowSeen(game) && !gameWindowSeen(nullptr));
    CHECK(GetForegroundWindow() == before);      // never takes the focus
    puts(fails ? "FAILED" : "all checks passed"); return fails != 0;
}
