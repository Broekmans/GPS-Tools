// A click on a row of the list moves the open map to that place, by the game's own way of moving it: the one the mouse uses, with its limits.
// Nothing is kept: the map opens where it always does. Included by markers.h only, everything runs in the map's own update.
#pragma once

constexpr uint32_t kViewOf = 0x530DC70, kViewClass = 0x619E740, kViewCentre = 0x300, kViewLoaded = 0x1C0, kViewBusy = 0x450;      // the first returns the view the cursor's owner has: its field at 0x10, which we read ourselves
const uint8_t kViewOfCode[5] = {0x48, 0x8B, 0x41, 0x10, 0xC3}, kPanCentreCode[8] = {0xC5, 0x78, 0x28, 0x81, 0, 3, 0, 0};
struct { bool works = false, on = false; float x = 0, y = 0; uint64_t since = 0, last = 0; } g_look;

void lookInit() {
    g_look.works = g_mapPan && !memcmp(g_base + kViewOf, kViewOfCode, sizeof kViewOfCode) && !memcmp(g_base + kMapPan + 0x17, kPanCentreCode, sizeof kPanCentreCode);
    if (g_mapPan && !g_look.works) hostLog(3, "GpsTools: the game keeps its map view differently, a click in the list cannot move the map");
}
void lookAt(float x, float y) { if (!g_look.works) return; g_look.on = true; g_look.x = x; g_look.y = y; g_look.since = g_look.last = GetTickCount64(); say("GpsTools: the map moves to %.0f, %.0f", x, y); }

uint8_t* viewOf(void* cursor) {                   // null when the game itself would not touch its map now
    uint8_t* owner = at<uint8_t*>(cursor, 0x30); uint8_t* view = owner ? at<uint8_t*>(owner, 0x10) : nullptr;
    return !view || at<const uint8_t*>(view, 0) != g_base + kViewClass || !at<uint64_t>(view, kViewLoaded) || at<uint32_t>(view, kViewBusy) ? nullptr : view;
}

void lookEnd() { g_look.on = false; }

// Once per frame of the open map: a third of a second to glide there, slower towards the end.
void lookFrame(void* cursor) {
    if (!g_look.on) return;
    const uint64_t now = GetTickCount64(); const float dt = float(now - g_look.last) / 1000; g_look.last = now;
    uint8_t* view = dt < 1 && now - g_look.since < 2000 ? viewOf(cursor) : nullptr; if (!view) { g_look.on = false; return; }
    const float dx = g_look.x - at<float>(view, kViewCentre), dy = g_look.y - at<float>(view, kViewCentre + 4), far_ = std::hypot(dx, dy); if (!(far_ < 60000)) { g_look.on = false; return; }
    const bool last = far_ < 3; const float part = last ? 1 : 1 - std::exp(-dt / 0.08f); alignas(16) const float by[4] = {dx * part, dy * part, 0, 0};
    if (part <= 0) return;                        // two frames in one tick of the clock
    if (!g_mapPan(view, by) || last) g_look.on = false;      // there, or at the edge of the map
}
