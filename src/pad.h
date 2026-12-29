// Presses of the controller on the map itself; it is read in padread.h.
// On the open map a long press of the button that sets the waypoint adds a stop where it fits best, as with the mouse, so no button of the game gets another meaning. Included by markers.h only.
#pragma once

constexpr uint64_t kLongPress = 400;              // ms

constexpr uint32_t kMapPress = 0x2324150;         // bool(map cursor): asks what lies under the cursor, for a press; what it returns goes to +0xB1
const uint8_t kMapPressCode[16] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x40, 0xC5, 0xFB, 0x10};
struct { bool works = false, waits = false, used = false, looked = false; uint64_t dropped = 0; int button = -1; uint64_t since[kPadFaces] = {}, up[kPadFaces] = {}, held[kPadFaces] = {}, frame = 0; void* cursor = nullptr; } g_press;
enum { kPressPlain, kPressWait, kPressShort, kPressLong, kPressDrop };

void padInit() { g_press.works = !memcmp(g_base + kMapPress, kMapPressCode, sizeof kMapPressCode); if (!g_press.works) hostLog(3, "GpsTools: the game handles a press on the map differently, no stops with a long press on a controller"); }

// Once per frame of the open map, before anything else: since when each button is down.
void padFrame(void* cursor, bool front) {
    auto& p = g_press; const uint64_t now = GetTickCount64(); const uint32_t b = p.works && front ? padNow() : 0;
    const bool fresh = now - p.frame > 500;      // not when the map goes on with another cursor, as it may between the mouse and the controller
    if (fresh) { p.waits = p.used = false; p.dropped = 0; for (int i = 0; i < kPadFaces; i++) p.since[i] = p.up[i] = 0; }      // the map was closed in between
    if (!fresh && cursor != p.cursor) { p.waits = false; say("GpsTools: the map goes on with another cursor"); }
    p.frame = now; p.cursor = cursor;
    for (int i = 0; i < kPadFaces; i++) {
        if (b >> i & 1) { if (!p.since[i]) { p.since[i] = now; if (i == p.button) { p.looked = fresh; p.dropped = 0; } } }
        else if (p.since[i]) { p.held[i] = now - p.since[i]; p.up[i] = now; p.since[i] = 0; if (i == p.button) { if (p.used) p.dropped = now; p.used = false; } }
    }
}

// A press for the waypoint, which the game may report when the button goes down or when it comes up. Which button that is, is seen from the controller: it can be changed in the settings.
// used: this press has been dealt with, dropped: and then the button came up. choice: a long press means something else than a short one.
int padPress(bool choice) {
    auto& p = g_press; const uint64_t now = GetTickCount64(); int down = -1, up = -1;
    for (int i = 0; i < kPadFaces; i++) { if (p.since[i] && (down < 0 || p.since[i] > p.since[down])) down = i; if (p.up[i] && now - p.up[i] <= 400 && (up < 0 || p.up[i] > p.up[up])) up = i; }
    if (down >= 0) { if (p.used && down == p.button) return kPressDrop; p.button = down; if (!choice) { p.used = true; return kPressShort; } if (now - p.since[down] >= kLongPress) { p.used = true; return kPressLong; } p.waits = p.looked = true; return kPressWait; }
    if (up >= 0) { if (up == p.button && p.dropped) return kPressDrop; p.button = up; return choice && p.held[up] >= kLongPress ? kPressLong : kPressShort; }
    return kPressPlain;
}
bool padHeld() {                                  // the button of an earlier press is down long enough now: true once
    auto& p = g_press; if (p.button < 0 || p.used || p.looked || !p.since[p.button] || GetTickCount64() - p.since[p.button] < kLongPress) return false;
    p.looked = true; return true;
}
int padWaiting() {                                // while a press is kept back
    auto& p = g_press; const bool down = p.since[p.button] != 0; if (down && GetTickCount64() - p.since[p.button] < kLongPress) return kPressWait;
    p.waits = false; if (down) p.used = true; return down || p.held[p.button] >= kLongPress ? kPressLong : kPressShort;
}
