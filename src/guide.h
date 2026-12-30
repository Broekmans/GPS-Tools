// The short tutorial: five steps in a window of its own, in the middle of the open map. By itself only the first time the map opens with the mod on, and with the button in the settings.
// Only GDI and no game in here, so a test can draw it too.
#pragma once
#include "listpaint.h"
constexpr int kGuideWide = 400, kGuideHigh = 316, kGuideSteps = 5, kGuideEdge = 16, kGuideButton = 96, kGuideRow = 268;      // on a screen 1080 high
constexpr float kGuideLarge = 1.15f;
struct GuideInfo { int style = 2, step = 0; bool pad = false, ps = false, hold = false; std::string stop, drive, first, second, window; };      // pad: the controller is what is used now. hold: a stop takes the stop key; drive: the key for auto drive; first, second: its buttons on a controller; window: the button for the window on the map. Empty: none. style: how auto drive drives now, 0 Calm, 1 Fast, 2 Yeet
struct GuidePicture { GuideInfo is; int next = 0, prev = 0; float scale = 1; int px = -1, py = -1; };      // the buttons: 1 the pointer is on it, 2 held down
struct GuideText { std::string title, body; };
inline GuideText guideText(const GuideInfo& g) {      // always for the keyboard and mouse and for a controller, whatever is used now
    const std::string press = g.ps ? "Cross" : "A";
    switch (g.step) {
        case 0: return {"Click the map, or press " + press, !g.hold ? "The first time sets your route. Every next time adds a stop." : g.stop.empty() ? "The first time sets your route. Keep the button pressed to add a stop." : "The first time sets your route. To add a stop: hold " + g.stop + " and click, or keep " + press + " pressed."};
        case 1: return {"Find what you need", g.window.empty() ? "Find has shops, gas stations and more near you. Suggested has ready-made routes." : "Shops and gas stations near you, and ready-made routes. Controller: hold " + g.window + " to use or leave the map window."};
        case 2: return {"Sit back", g.drive.empty() && g.first.empty() ? "The button Auto drive, in the window on the map, lets the car drive your route." : "Start and stop auto drive at any time while you drive."};
        case 3: return {"Driving styles", "The marked style is on now. You can change it in Settings, under Auto drive."};
        default: return {"Make it yours", "Change keys, buttons, colours and the route style in Settings. You can open this tutorial there again."};
    }
}
inline int guideSpot(float x, float y) {
    if (y < kGuideRow || y >= kGuideRow + 30) return kOnNothing;
    return x >= kGuideEdge && x < kGuideEdge + kGuideButton ? kOnPrev : x >= kGuideWide - kGuideEdge - kGuideButton && x < kGuideWide - kGuideEdge ? kOnNext : kOnNothing;
}
inline void paintGuide(HDC dc, uint32_t* bits, int w, int h, const GuidePicture& p) {
    const float s = p.scale; const uint32_t back = 0x1F252E, head = 0x181D25, light = 0x3A424E, pink = 0xE299B8, line = 0x333B46, white = 0xFFFFFF, grey = 0xB9C0CA, dark = 0x10141A, yellow = 0xFFD22E, teal = 0x22E8CD;      // 0xRRGGBB
    auto rgb = [](uint32_t c) { return (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF); };
    auto px = [&](float v) { return int(std::lround(v * s)); };
    float cut[4] = {0, 0, float(kGuideWide), float(kGuideHigh)};      // nothing is drawn beside this
    auto mix = [&](int x, int y, uint32_t c, float a) {
        if (x < px(cut[0]) || y < px(cut[1]) || x >= px(cut[2]) || y >= px(cut[3]) || x < 0 || y < 0 || x >= w || y >= h || a <= 0) return;
        a = a > 1 ? 1 : a; uint32_t& q = bits[y * w + x], out = 0; for (int k = 0; k < 24; k += 8) out |= uint32_t((q >> k & 0xFF) * (1 - a) + (c >> k & 0xFF) * a + 0.5f) << k; q = out;
    };
    auto rounded = [&](float x0, float y0, float x1, float y1, float r, uint32_t c) {
        x0 *= s; y0 *= s; x1 *= s; y1 *= s; r *= s;
        for (int y = int(y0); y <= int(y1); y++) for (int x = int(x0); x <= int(x1); x++) { const float dx = std::fmax(0, std::fmax(x0 + r - x - 0.5f, x + 0.5f - x1 + r)), dy = std::fmax(0, std::fmax(y0 + r - y - 0.5f, y + 0.5f - y1 + r)); mix(x, y, c, r > 0 ? r - std::hypot(dx, dy) + 0.5f : dx + dy > 0 ? 0.f : 1.f); }
    };
    auto stroke = [&](float x0, float y0, float x1, float y1, float half, uint32_t c) {      // with round ends; a dot when both are the same
        x0 *= s; y0 *= s; x1 *= s; y1 *= s; half *= s; const float vx = x1 - x0, vy = y1 - y0, n = vx * vx + vy * vy;
        for (int y = int(std::fmin(y0, y1) - half - 1); y <= int(std::fmax(y0, y1) + half + 1); y++) for (int x = int(std::fmin(x0, x1) - half - 1); x <= int(std::fmax(x0, x1) + half + 1); x++) {
            float t = n > 0 ? ((x + 0.5f - x0) * vx + (y + 0.5f - y0) * vy) / n : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; mix(x, y, c, half - std::hypot(x + 0.5f - x0 - t * vx, y + 0.5f - y0 - t * vy) + 0.5f);
        }
    };
    auto pin = [&](float x, float y, uint32_t c) { stroke(x, y, x, y, 9, dark); stroke(x, y, x, y, 7, c); };
    SetBkMode(dc, TRANSPARENT);
    auto text = [&](const std::string& t, float x0, float y0, float x1, float y1, float size, int weight, uint32_t c, UINT where, bool draw = true) {      // how wide it is
        HFONT f = CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); HGDIOBJ old = SelectObject(dc, f);
        RECT r{px(x0), px(y0), px(x1), px(y1)}, m{0, 0, 0, 0}; SetTextColor(dc, rgb(c)); wchar_t u[240]; const int n = MultiByteToWideChar(CP_UTF8, 0, t.c_str(), int(t.size()), u, 239);
        DrawTextW(dc, u, n, &m, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT); if (draw) DrawTextW(dc, u, n, &r, DT_NOPREFIX | (where & DT_WORDBREAK ? where : where | DT_SINGLELINE | DT_VCENTER)); SelectObject(dc, old); DeleteObject(f); GdiFlush(); return float(m.right) / s;
    };
    for (int i = 0; i < w * h; i++) bits[i] = back;
    rounded(0, 0, kGuideWide, 42, 0, head);
    const float wide = text("WELCOME TO GPS TOOLS", kGuideEdge, 0, 300, 39, 15, FW_BOLD, white, DT_LEFT); rounded(kGuideEdge, 33, kGuideEdge + wide, 36, 0, pink);
    text(std::to_string(p.is.step + 1) + " of " + std::to_string(kGuideSteps), 300, 0, kGuideWide - kGuideEdge, 39, 13, FW_SEMIBOLD, grey, DT_RIGHT);
    // The picture of this step.
    const float x0 = kGuideEdge, y0 = 56, x1 = kGuideWide - kGuideEdge, y1 = 176, mid = (y0 + y1) / 2; const bool map = p.is.step == 0;
    rounded(x0, y0, x1, y1, 6, map ? 0xB4BFD2 : head); cut[0] = x0; cut[1] = y0; cut[2] = x1; cut[3] = y1;
    auto cap = [&](const std::string& t, float cx, float cy, float size, bool draw) {      // a key or a button, how wide it is
        const float in = text(t, 0, 0, 1, 1, size, FW_BOLD, dark, DT_LEFT, false), half = std::fmax(in / 2 + size * 0.55f, size * 0.9f), up = size * 0.9f;
        if (draw) { rounded(cx - half, cy - up, cx + half, cy + up, 5, 0xF2F3F5); text(t, cx - half, cy - up, cx + half, cy + up - 2, size, FW_BOLD, dark, DT_CENTER); } return half * 2;
    };
    if (map) {
        for (float y : {80.f, 116.f, 152.f}) stroke(x0, y, x1, y, 3.5f, 0xDCE2EC);
        for (float x : {70.f, 160.f, 250.f, 340.f}) stroke(x, y0, x, y1, 3.5f, 0xDCE2EC);
        stroke(x0 - 10, 170, 210, y0 - 10, 5, 0xE4DDAE);
        auto way = [&](float a, float b, float c, float d, uint32_t k) { stroke(a, b, c, d, 4, dark); stroke(a, b, c, d, 2.7f, k); };
        way(160, 80, 250, 80, teal); way(250, 80, 250, 152, teal); way(250, 152, 340, 152, teal); way(70, 152, 70, 116, yellow); way(70, 116, 160, 116, yellow); way(160, 116, 160, 80, yellow);
        pin(70, 152, white); pin(160, 80, yellow); pin(340, 152, teal);
        { const float x = 344, y = 156; stroke(x, y, x, y + 15, 2.4f, dark); stroke(x, y, x + 11, y + 10, 2.4f, dark); stroke(x, y + 15, x + 11, y + 10, 2.4f, dark); stroke(x + 2, y + 5, x + 2, y + 11, 2, white); stroke(x + 2, y + 5, x + 7, y + 9, 2, white); stroke(x, y, x, y + 14, 1.1f, white); stroke(x, y, x + 10, y + 9.5f, 1.1f, white); stroke(x, y + 14, x + 10, y + 9.5f, 1.1f, white); }
    } else if (p.is.step == 1) {
        const char* names[3] = {"Gas station", "Store", "Clothes"}; const char* far_[3] = {"420 m", "0.9 km", "1.3 km"}; const uint32_t c[3] = {teal, yellow, pink};
        for (int i = 0; i < 3; i++) {
            const float y = y0 + 6 + i * 36, m = y + 18; if (i == 1) { rounded(x0, y, x1, y + 36, 0, light); rounded(x0, y, x0 + 3, y + 36, 0, pink); } else if (i == 2) rounded(x0 + 12, y, x1 - 12, y + 1, 0, line);
            stroke(x0 + 24, m, x0 + 24, m, 7, c[i]); text(names[i], x0 + 44, y, 240, y + 35, 14, FW_SEMIBOLD, white, DT_LEFT); text(far_[i], 240, y, x1 - 46, y + 35, 14, FW_NORMAL, i == 1 ? white : grey, DT_RIGHT);
            const float k = x1 - 24; if (i == 1) stroke(k, m, k, m, 10, pink); const uint32_t q = i == 1 ? dark : 0x8D96A2; stroke(k - 4, m, k + 4, m, 0.9f, q); stroke(k, m - 4, k, m + 4, 0.9f, q);
        }
    } else if (p.is.step == 2) {
        const bool key = !p.is.drive.empty(), pad = !p.is.first.empty(); const float size = 19, gap = 26, rows = float(key + pad); float y = rows == 2 ? y0 + 34 : mid;
        auto name = [&](const char* t) { text(t, x0 + 20, y - 18, x0 + 130, y + 16, 15, FW_SEMIBOLD, white, DT_LEFT); };
        if (key) { name("Keyboard"); const float a = cap(p.is.drive, 0, 0, size, false); cap(p.is.drive, x1 - 20 - a / 2, y, size, true); y += 52; }
        if (key && pad) rounded(x0 + 12, mid, x1 - 12, mid + 1, 0, line);
        if (pad) { name("Controller"); const float a = cap(p.is.first, 0, 0, size, false), b = cap(p.is.second, 0, 0, size, false), x = x1 - 20 - b; cap(p.is.second, x + b / 2, y, size, true); cap(p.is.first, x - gap - a / 2, y, size, true); const float c = x - gap / 2; stroke(c - 4, y, c + 4, y, 1.1f, grey); stroke(c, y - 4, c, y + 4, 1.1f, grey); }
        if (!key && !pad) { rounded(200 - 61, mid - 18, 200 + 61, mid + 18, 6, pink); text("Auto drive", 200 - 61, mid - 18, 200 + 61, mid + 16, 16, FW_BOLD, dark, DT_CENTER); }
    } else if (p.is.step == 3) {
        const char* names[3] = {"Yeet", "Fast", "Calm"}; const char* how[3] = {"Takes every gap, may bump into things", "Hurries, but keeps more room", "The game's own driving"};
        for (int i = 0; i < 3; i++) {
            const float y = y0 + 6 + i * 36, m = y + 18; const bool on = p.is.style == 2 - i; if (on) { rounded(x0, y, x1, y + 36, 0, light); rounded(x0, y, x0 + 3, y + 36, 0, pink); } else if (i && p.is.style != 3 - i) rounded(x0 + 12, y, x1 - 12, y + 1, 0, line);
            stroke(x0 + 22, m, x0 + 22, m, 7, on ? pink : 0x525C69); stroke(x0 + 22, m, x0 + 22, m, on ? 3 : 5.5f, on ? dark : head); text(names[i], x0 + 40, y, x0 + 100, y + 35, 14, FW_BOLD, white, DT_LEFT); text(how[i], x0 + 96, y, x1 - 14, y + 35, 13, FW_NORMAL, on ? white : grey, DT_RIGHT);
        }
    } else {
        auto row = [&](int i, const char* name) { const float y = y0 + 6 + i * 36; if (i) rounded(x0 + 12, y, x1 - 12, y + 1, 0, line); text(name, x0 + 16, y, 260, y + 35, 14, FW_SEMIBOLD, white, DT_LEFT); return y + 18; };
        const float m = row(0, "Your keys and buttons"); { float x = x1 - 18; if (!p.is.first.empty()) { const std::string t = p.is.first + " + " + p.is.second; const float a = cap(t, 0, 0, 13, false); cap(t, x - a / 2, m, 13, true); x -= a + 8; } if (!p.is.drive.empty()) { const float a = cap(p.is.drive, 0, 0, 13, false); cap(p.is.drive, x - a / 2, m, 13, true); } }
        { const float m = row(1, "Line in the colours of your stops"); const uint32_t c[3] = {yellow, 0xFF821A, teal}; for (int i = 0; i < 3; i++) stroke(x1 - 62 + i * 19, m, x1 - 62 + i * 19, m, 6.5f, c[i]); }
        { const float m = row(2, "Glow on the road"); rounded(x1 - 50, m - 8, x1 - 18, m + 8, 8, pink); stroke(x1 - 27, m, x1 - 27, m, 5.5f, dark); }
    }
    cut[0] = cut[1] = 0; cut[2] = kGuideWide; cut[3] = kGuideHigh;
    const GuideText t = guideText(p.is); text(t.title, kGuideEdge, 184, kGuideWide - kGuideEdge, 208, 17, FW_BOLD, white, DT_LEFT); text(t.body, kGuideEdge, 212, kGuideWide - kGuideEdge, 258, 14, FW_NORMAL, grey, DT_LEFT | DT_WORDBREAK);
    auto button = [&](float x, const std::string& name, int is, bool main) { rounded(x, kGuideRow, x + kGuideButton, kGuideRow + 30, 5, is == 2 || (main && !is) ? pink : is ? 0xF9F9F9 : light); text(name, x, kGuideRow, x + kGuideButton, kGuideRow + 29, 13, FW_BOLD, main || is ? dark : white, DT_CENTER); };
    const std::string yes = !p.is.pad ? "" : p.is.ps ? "Cross: " : "A: ", no = !p.is.pad ? "" : p.is.ps ? "Circle: " : "B: ";
    button(kGuideEdge, no + (p.is.step ? "Back" : "Skip"), p.prev, false); button(kGuideWide - kGuideEdge - kGuideButton, yes + (p.is.step + 1 < kGuideSteps ? "Next" : "Start"), p.next, true);
    for (int i = 0; i < kGuideSteps; i++) { const float x = kGuideWide / 2.f + (i - (kGuideSteps - 1) / 2.f) * 16; stroke(x, kGuideRow + 15, x, kGuideRow + 15, 3.5f, i == p.is.step ? pink : 0x525C69); }
    if (p.px >= 0) { const float x = p.px / s, y = p.py / s; stroke(x, y, x, y, 5, 0); stroke(x, y, x, y, 4.2f, white); stroke(x, y, x, y, 2.8f, 0); }      // the game draws its pointer below us
    const float r = 6 * s;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float dx = std::fmax(0, std::fmax(r - x - 0.5f, x + 0.5f - (w - r))), dy = std::fmax(0, std::fmax(r - y - 0.5f, y + 0.5f - (h - r))); float a = r - std::hypot(dx, dy) + 0.5f; a = a < 0 ? 0 : a > 1 ? 1 : a;
        uint32_t& q = bits[y * w + x]; q &= 0xFFFFFF; a *= q == back || q == head ? 0.96f : 1; uint32_t out = uint32_t(a * 255 + 0.5f) << 24; for (int k = 0; k < 24; k += 8) out |= uint32_t((q >> k & 0xFF) * a + 0.5f) << k; q = out;
    }
}
