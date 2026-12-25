// The mouse button held down on a place of the open map. It counts while the button is still down, as on a phone. The game may report its own
// press when the button goes down or when it comes up: the first is kept back until it is clear what it means, the second is dropped after a hold.
// Included by markers.h only, everything runs in the map's own update.
#pragma once

constexpr uint64_t kHoldTime = 500;               // ms
constexpr int kHoldStill = 8;                     // pixels the mouse may move; more than that moves the map
struct { bool down = false, moved = false, fired = false, waits = false; uint64_t since = 0, frame = 0; POINT at{}; } g_hold;

// `press`: the game reports a press; `free_`: nothing else is going on. True when this frame begins a long press. c[0xB0] and c[0xB1] are what the game is to do.
bool holdFrame(uint8_t* c, bool front, bool list, bool press, bool free_) {
    auto& h = g_hold; const uint64_t now = GetTickCount64(); const bool down = front && (GetAsyncKeyState(VK_LBUTTON) & 0x8000); POINT p{}; GetCursorPos(&p);
    if (now - h.frame > 500) { h.waits = h.fired = false; h.moved = true; h.down = down; }      // the map was closed: a button that is down since then does not count
    h.frame = now;
    if (down && !h.down) { h.since = now; h.at = p; h.moved = h.fired = h.waits = false; }
    h.down = down; if (list || !front || std::abs(p.x - h.at.x) > kHoldStill || std::abs(p.y - h.at.y) > kHoldStill) h.moved = h.moved || down || !front || list;
    if (list) { h.waits = false; return false; }
    auto ask = [&] { if (!viewOf(c)) return false; c[0xB1] = reinterpret_cast<bool (*)(void*)>(g_base + kMapPress)(c); return c[0xB1] != 0; };      // sets +0xB0 itself
    if (press && free_) {
        if (h.fired) { c[0xB0] = c[0xB1] = 0; return false; }                        // the button coming up after a hold
        if (down && !h.moved && holdCounts(c)) { h.waits = true; c[0xB0] = c[0xB1] = 0; }
        else h.moved = true;                                                       // the game has this press: holding on does nothing more
    }
    if (down && !h.moved && !h.fired && free_ && now - h.since >= kHoldTime && holdCounts(c)) {
        const bool early = h.waits; h.waits = false; h.fired = true; if (!ask()) return false;
        say("GpsTools: the mouse button held on the map%s", early ? ", the game reports a press at once" : ""); return true;
    }
    if (h.waits && (!down || h.moved)) { h.waits = false; if (front) ask(); }          // an ordinary click after all
    return false;
}
