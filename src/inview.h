// What scripts/gps_tools_ui.luau needs to show the stops in the world while you play: their height, and whether the game shows its own markers just now.
// The script asks the game where a place is on the screen and draws the pins itself, so nothing of the game changes. Included by markers.h only, for the tick.
#pragma once

// The height of the road at each place: that of the nearest point of the route in the GPS slot; the map gives a clicked place no good height.
std::string heightsOf(const std::vector<std::array<float, 3>>& places) {
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr;
    const uint32_t n = slot && slot[0x2F990] == 4 ? at<uint32_t>(slot, 0x10) : 0; std::string s; char t[24];
    for (const auto& p : places) {
        float best = 80, z = p[2]; if (n <= 2560) for (uint32_t i = 0; i < n; i++) { const float* q = reinterpret_cast<const float*>(slot + 0xA0 + size_t(i) * 16); const float d = std::hypot(q[0] - p[0], q[1] - p[1]); if (d < best) { best = d; z = q[2]; } }
        if (!(std::fabs(z) < 5000)) z = 0;
        snprintf(t, sizeof t, "%s%.0f", s.empty() ? "" : "|", z); s += t;
    }
    return s;
}

// The game shows its markers while d-pad down is held, on the keyboard the arrow down. Only looked at, never changed.
bool gameMarkersHeld() { HWND w; return gameInFront(w) && ((GetAsyncKeyState(VK_DOWN) & 0x8000) || (padNow() >> kPadDown & 1)); }
