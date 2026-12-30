// Draws the list of stops for the open map in the style of the game's own map screen: slate panels, white text, a pink accent.
// Only GDI and no game in here, so test/list_picture.cpp can draw it too.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include "iconart.h"

constexpr int kListWidth = 360, kListHead = 42, kListRow = 32, kSettingRow = 22, kFindRow = 28, kListHelp = 40, kListTabs = 48, kListAction = 36, kListEdge = 40, kListCross = 34, kListPen = 28, kPadLine = 26, kPadSign = 26;      // on a screen 1080 high; cross, pen: the width of the X at the right of a row, and of the pen beside it for a saved route
enum { kViewRoute, kViewSaved, kViewSettings, kViewFind };
constexpr int kTabOrder[4] = {kViewRoute, kViewFind, kViewSaved, kViewSettings}; constexpr float kTabWide = (kListWidth - 20) / 4.f;      // from the left
inline float tabMiddle(int view) { int i = 0; while (kTabOrder[i] != view) i++; return 10 + (i + 0.5f) * kTabWide; }
struct ListRow { std::string name, far_; uint32_t colour; bool ring; char kind = 0; bool on = false; IconLook look = {}; };           // colour 0xBBGGRR; kind: of a setting, h: a category, on: its switch, or open; look: of the map icon it is on
struct ListPicture {
    std::vector<ListRow> rows; int marked = -1;   // the row under the pointer or being dragged
    bool dragging = false, cross = false;         // cross: the pointer is on the X of the marked row
    int view = kViewRoute, title = 0, button = 0; // title: 1 the pointer is on it, 2 the window is being moved; the button: 1 the pointer is on it, 2 held down
    bool pen = false;                             // the pointer is on the pen of the marked row
    int typing = -1; bool fresh = false, caret = false;      // the row whose name is being typed; the old name is still there, marked
    int shut = 0;      // the X that shuts the window, only there without the map: 1 there, 2 under the mouse, 3 held
    bool undo = false; int undoing = 0;           // whether there is something to undo; like `button`
    bool adds = false, more = false;              // in the finder: there is a route to add a place to; a click on the marked row goes on to the next place
    bool along = false; int looking = 0;          // the finder looks along the route; the pointer is on 1: Near you, 2: Along the route
    bool drive = false, drives = false; int driving = 0;      // Auto drive: whether the button is there, whether it is on; like `button`
    std::string total;                            // of the whole trip, at the top right
    std::vector<ListRow> ideas; bool section = false, open = false; int idea = -1;      // the suggested routes: whether the heading is there, whether it is open; under the pointer: a row of it, -2 the heading
    int grip = 0;                                 // 1: the pointer is on the corner, 2: the window is being resized
    int tab = -1, arrow = 0;                      // the tab the pointer is on; the arrow of the marked setting: -1 or 1
    std::string back; int backing = 0;            // Round trip: like `clear`
    std::string clear; int clearing = 0;          // what the button that removes the route says, in the views of the route and the finder; like `button`
    std::string say = "Shortest route", saved = "Saved", hint, help;      // what the button says, empty: no button; the middle tab; what the marked setting does
    std::string sign;                             // below that, as long as the controller is for the window
    std::string line; bool focus = false;         // with a controller: what its buttons do, below the window; it is for the window
    float scale = 1; int px = -1, py = -1;        // the pointer
};
inline int rowHeight(int view) { return view == kViewSettings ? kSettingRow : view == kViewFind ? kFindRow : kListRow; }
inline int listHeight(size_t rows, bool action = true, int view = kViewRoute) { return kListHead + int(rows) * rowHeight(view) + (view == kViewSettings ? kListHelp : 0) + (action ? kListAction : 0) + (view == kViewFind ? kListAction : 0) + kListTabs; }      // the finder has a second row of buttons: where to look
// The suggested routes, between the buttons of the route and the tabs: a heading that opens and closes, and a row for each. ideas: how many rows are open, -1 without the heading.
constexpr int kIdeaHead = 30, kIdeaRow = kFindRow;
inline int ideasHeight(int ideas) { return ideas < 0 ? 0 : kIdeaHead + ideas * kIdeaRow; }
constexpr float kListSmall = 0.7f, kListLarge = 1.4f;      // how far the window can be resized; the settings stay smaller when they would not fit on the screen
constexpr int kListGrip = 16;                    // the corner at the bottom right that resizes it
enum { kOnNothing = -1, kOnTitle = -2, kOnButton = -3, kOnGrip = -4, kOnClear = -5, kOnUndo = -6, kOnDrive = -7, kOnNear = -8, kOnAlong = -9, kOnBack = -10, kOnGuide = -11, kOnNext = -12, kOnPrev = -13, kOnTab = -20, kOnIdeas = -100 };                          // or a row; kOnTab + the view; kOnIdeas, its heading, - 1 - the suggested route
inline bool onTab(int spot) { return spot >= kOnTab && spot <= kOnTab + kViewFind; }
static_assert(kOnTab + kViewFind < kOnPrev, "the tabs have numbers of their own");
constexpr int kShutLeft = kListWidth - 36;          // the X in the title, up to 8 from the edge
constexpr int kUndoLeft = 80, kUndoRight = 132, kDriveLeft = 138, kDriveRight = 212;   // those buttons are beside the title
inline bool onPen(float x) { return x >= kListWidth - kListCross - kListPen && x < kListWidth - kListCross; }
inline int settingArrow(float x) { return x >= 186 && x < 214 ? -1 : x >= kListWidth - 34 ? 1 : 0; }      // which arrow of a setting is there
// The row of buttons of the route: its shortest order, the way back and clear. The first is only there with two places or more.
constexpr float kThird = (kListWidth - 20) / 3.f;
inline int routeButton(float x, size_t places, bool back) {
    if (places < 2) return back && x < kListWidth / 2 ? kOnBack : kOnClear;
    if (!back) return x < kListWidth / 2 ? kOnButton : kOnClear;
    return x < 10 + kThird ? kOnButton : x < 10 + 2 * kThird ? kOnBack : kOnClear;
}
// What is at a place in the window, both in pixels of a screen 1080 high.
inline int listSpot(float x, float y, size_t rows, bool& cross, bool action, int view, bool undo = false, size_t places = SIZE_MAX, bool drive = false, bool back = false, int ideas = -1) {      // places: of the route, when the rows are something else
    const int more = view == kViewRoute ? ideasHeight(ideas) : 0, all = listHeight(rows, action, view) + more; int h = all; cross = false; if (x < 0 || y < 0 || x >= kListWidth || y >= h) return kOnNothing;
    if (y < kListHead && drive && (view == kViewRoute || view == kViewFind) && x >= kDriveLeft && x < kDriveRight && y >= 7 && y < 33) return kOnDrive;
    if (y < kListHead) return undo && view == kViewRoute && x >= kUndoLeft && x < kUndoRight && y >= 7 && y < 33 ? kOnUndo : kOnTitle;
    if (x >= kListWidth - kListGrip && y >= h - kListGrip) return kOnGrip;
    const int row = int((y - kListHead) / rowHeight(view)); if (row < int(rows)) { cross = view != kViewSettings && x >= kListWidth - kListCross; return row; }
    if (more && y >= h - kListTabs - more && y < h - kListTabs) { const float in = y - (h - kListTabs - more); return in < kIdeaHead ? kOnIdeas : kOnIdeas - 1 - std::min(ideas - 1, int((in - kIdeaHead) / kIdeaRow)); }
    if (x < 10 || x >= kListWidth - 10) return kOnNothing;
    if (y >= h - kListTabs + 4 && y < h - 8) return kOnTab + kTabOrder[std::min(3, int((x - 10) / kTabWide))];
    h -= more;
    if (view == kViewFind && y >= h - kListTabs - 30 - kListAction && y < h - kListTabs - kListAction) return x < kListWidth / 2 ? kOnNear : kOnAlong;
    if (!action || y < h - kListTabs - 30 || y >= h - kListTabs) return kOnNothing;
    if (places == SIZE_MAX) places = rows; if (view == kViewFind && !places) return kOnNothing;
    if (view == kViewSettings) return x < kListWidth / 2 ? kOnButton : kOnGuide;
    return view != kViewRoute && view != kViewFind ? kOnButton : routeButton(x, places, back);
}

// 32-bit pixels, premultiplied, top row first.
inline void paintList(HDC dc, uint32_t* bits, int w, int h, const ListPicture& p) {
    const float s = p.scale; const uint32_t back = 0x1F252E, head = 0x181D25, light = 0x3A424E, pink = 0xE299B8, line = 0x333B46;      // 0xRRGGBB
    auto rgb = [](uint32_t bgr) { return (bgr & 0xFF) << 16 | (bgr & 0xFF00) | (bgr >> 16 & 0xFF); };
    auto px = [&](float v) { return int(std::lround(v * s)); };
    auto mix = [&](int x, int y, uint32_t colour, float a) {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0) return;
        a = a > 1 ? 1 : a; uint32_t& q = bits[y * w + x], out = 0; for (int k = 0; k < 24; k += 8) out |= uint32_t((q >> k & 0xFF) * (1 - a) + (colour >> k & 0xFF) * a + 0.5f) << k; q = out;
    };
    auto box = [&](float x0, float y0, float x1, float y1, uint32_t c) { for (int y = px(y0); y < px(y1) && y < h; y++) for (int x = px(x0); x < px(x1) && x < w; x++) bits[y * w + x] = c; };
    auto rounded = [&](float x0, float y0, float x1, float y1, float r, uint32_t c) {      // sizes of a screen 1080 high
        x0 *= s; y0 *= s; x1 *= s; y1 *= s; r *= s;
        for (int y = int(y0); y <= int(y1); y++) for (int x = int(x0); x <= int(x1); x++) { const float dx = std::fmax(0, std::fmax(x0 + r - x - 0.5f, x + 0.5f - x1 + r)), dy = std::fmax(0, std::fmax(y0 + r - y - 0.5f, y + 0.5f - y1 + r)); mix(x, y, c, r - std::hypot(dx, dy) + 0.5f); }
    };
    auto disc = [&](float cx, float cy, float outer, float inner, uint32_t c) {
        for (int y = int(cy - outer - 1); y <= int(cy + outer + 1); y++) for (int x = int(cx - outer - 1); x <= int(cx + outer + 1); x++) { const float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy); mix(x, y, c, std::fmin(outer - d + 0.5f, inner > 0 ? d - inner + 0.5f : 1.f)); }
    };
    auto stroke = [&](float x0, float y0, float x1, float y1, float half, uint32_t c) {      // a line with round ends
        const float vx = x1 - x0, vy = y1 - y0, n = vx * vx + vy * vy;
        for (int y = int(std::fmin(y0, y1) - half - 1); y <= int(std::fmax(y0, y1) + half + 1); y++) for (int x = int(std::fmin(x0, x1) - half - 1); x <= int(std::fmax(x0, x1) + half + 1); x++) {
            float t = ((x + 0.5f - x0) * vx + (y + 0.5f - y0) * vy) / n; t = t < 0 ? 0 : t > 1 ? 1 : t; mix(x, y, c, half - std::hypot(x + 0.5f - x0 - t * vx, y + 0.5f - y0 - t * vy) + 0.5f);
        }
    };
    const int n = int(p.rows.size()), rh = rowHeight(p.view); const bool settings = p.view == kViewSettings; auto top = [&](int row) { return float(kListHead + rh * row); };
    for (int i = 0; i < w * h; i++) bits[i] = back;
    box(0, 0, kListWidth, kListHead, p.title ? light : head);
    for (int i = 1; i < n; i++) box(12, top(i), kListWidth - 12, top(i) + 1, line);
    if (settings) for (int i = 0; i < n; i++) if (p.rows[i].kind == 'h') box(0, top(i), kListWidth, top(i + 1), head);
    if (p.typing >= 0 && p.typing < n) { rounded(10, top(p.typing) + 3, kListWidth - 10, top(p.typing + 1) - 2, 5, pink); rounded(11.5f, top(p.typing) + 4.5f, kListWidth - 11.5f, top(p.typing + 1) - 3.5f, 4, 0x10141A); }
    else if (p.marked >= 0 && p.marked < n) { box(0, top(p.marked), kListWidth, top(p.marked + 1), light); box(0, top(p.marked), 3, top(p.marked + 1), pink); }
    const int ideas = p.view == kViewRoute && p.section ? p.open ? int(p.ideas.size()) : 0 : -1; const float more = float(ideasHeight(ideas));
    const float all = float(listHeight(n, !p.say.empty() || !p.clear.empty() || p.view == kViewFind, p.view)) + more, by = all - more - kListTabs - 30, bh = 30, ty = all - kListTabs + 4, tw = kTabWide, half = kListWidth / 2.f; const bool three = !p.back.empty() && !p.say.empty();
    const float sx = three ? 10 + kThird - 3 : p.clear.empty() ? kListWidth - 10 : half - 3, cl = three ? 10 + 2 * kThird + 3 : p.say.empty() && p.back.empty() ? 10 : half + 3, bl = three ? 10 + kThird + 1 : 10, br = three ? 10 + 2 * kThird - 1 : half - 3;      // the buttons share the row
    const float ny = by - kListAction; const bool finder = p.view == kViewFind;
    const float iy = all - kListTabs - more; auto ideaTop = [&](int i) { return iy + kIdeaHead + i * kIdeaRow; };
    if (ideas >= 0) { box(0, iy, kListWidth, iy + kIdeaHead, p.idea == -2 ? light : head); for (int i = 1; i < ideas; i++) box(12, ideaTop(i), kListWidth - 12, ideaTop(i) + 1, line); if (p.idea >= 0 && p.idea < ideas) { box(0, ideaTop(p.idea), kListWidth, ideaTop(p.idea + 1), light); box(0, ideaTop(p.idea), 3, ideaTop(p.idea + 1), pink); } }
    if (finder) { rounded(10, ny, kListWidth - 10, ny + bh, 5, head); rounded(p.along ? half : 10, ny, p.along ? kListWidth - 10 : half, ny + bh, 5, light); }
    if (!p.say.empty()) rounded(10, by, sx, by + bh, 5, p.button == 2 ? pink : p.button ? 0xF9F9F9 : light);
    if (!p.back.empty()) rounded(bl, by, br, by + bh, 5, p.backing == 2 ? pink : p.backing ? 0xF9F9F9 : light);
    if (!p.clear.empty()) rounded(cl, by, kListWidth - 10, by + bh, 5, p.clearing == 2 ? pink : p.clearing ? 0xF9F9F9 : light);
    rounded(10, ty, kListWidth - 10, all - 8, 5, head); for (int i = 0; i < 4; i++) if (kTabOrder[i] == p.view || kTabOrder[i] == p.tab) rounded(10 + i * tw, ty, 10 + (i + 1) * tw, all - 8, 5, light);
    const bool drive = p.drive && (p.view == kViewRoute || p.view == kViewFind); if (drive) rounded(kDriveLeft, 8, kDriveRight, 31, 5, p.driving == 2 || (p.drives && !p.driving) ? pink : p.driving ? 0xF9F9F9 : p.title ? 0x4A5462 : light);
    const bool undo = p.undo && p.view == kViewRoute; if (undo) rounded(kUndoLeft, 8, kUndoRight, 31, 5, p.undoing == 2 ? pink : p.undoing ? 0xF9F9F9 : p.title ? 0x4A5462 : light);
    SetBkMode(dc, TRANSPARENT);
    auto text = [&](const std::string& t, float x0, float y0, float x1, float y1, float size, int weight, uint32_t c, UINT where) {
        HFONT f = CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); HGDIOBJ old = SelectObject(dc, f);
        RECT r{px(x0), px(y0), px(x1), px(y1)}, m{0, 0, 0, 0}; SetTextColor(dc, rgb(c)); wchar_t u[200]; const int len = MultiByteToWideChar(CP_UTF8, 0, t.c_str(), int(t.size()), u, 199);      // names can have accents
        DrawTextW(dc, u, len, &m, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT); DrawTextW(dc, u, len, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS | where); SelectObject(dc, old); DeleteObject(f); return float(m.right) / s;
    };
    const uint32_t white = 0xFFFFFF, grey = 0xA9B0BA;
    const float wide = text(settings ? "SETTINGS" : finder ? "FIND NEAREST" : p.view == kViewSaved ? "SAVED ROUTES" : "ROUTE", 14, 0, 170, kListHead - 3, 15, FW_BOLD, white, DT_LEFT);
    if (drive) text("Auto drive", kDriveLeft, 8, kDriveRight, 30, 12, FW_BOLD, p.driving || p.drives ? 0x10141A : white, DT_CENTER);
    if (undo) text("Undo", kUndoLeft, 8, kUndoRight, 30, 12, FW_BOLD, p.undoing ? 0x10141A : white, DT_CENTER);
    const bool total = (p.view == kViewRoute || p.view == kViewFind) && !p.total.empty() && !p.grip && !p.title && !p.dragging && ((p.marked < 0 && p.idea == -1) || (p.focus && p.view == kViewRoute));
    const float end = float(p.shut ? kShutLeft - 4 : kListWidth - 14);
    if (p.shut) { if (p.shut > 1) rounded(kShutLeft, 8, kListWidth - 8, 31, 5, p.shut == 3 ? pink : 0xF9F9F9); text("\xC3\x97", kShutLeft, 6, kListWidth - 8, 30, 21, FW_BOLD, p.shut > 1 ? 0x10141A : grey, DT_CENTER); }
    if (total) text(p.total, drive ? kDriveRight + 4 : undo ? kUndoRight + 4 : p.view == kViewFind ? 130 : 90, 0, end, kListHead - 3, 13, FW_BOLD, white, DT_RIGHT);
    else if (!p.focus || p.typing >= 0 || p.dragging) text(p.typing >= 0 ? "Enter: keep, Esc: cancel" : p.grip ? "drag to resize" : p.title ? "drag to move" : p.dragging ? "let go to place" : p.idea >= 0 ? "click to set this route" : p.idea == -2 ? p.open ? "click to close" : "click to open" : settings ? "click to change" : p.view == kViewSaved ? p.pen ? "change the name" : "click to load" : p.view == kViewFind ? p.marked < 0 ? p.looking == 2 && !p.adds ? "set a route first" : p.along ? "close to your route" : "of what you discovered" : p.marked < n && p.rows[p.marked].on ? "click to show it" : p.along ? "add it on the way" : p.adds && p.cross ? "add as the first stop" : p.more ? "click: the next one" : "click to go there" : n > 1 ? "click: show, drag: move" : n ? "click to show" : "", 180, 0, end, kListHead - 3, 12, FW_NORMAL, p.title || p.grip ? white : grey, DT_RIGHT);
    bool under = false;                                                            // below a category: a little to the right
    for (int i = 0; i < n; i++) {
        const ListRow& r = p.rows[i]; const bool on = i == p.marked;
        if (settings && r.kind == 'h') { under = true; text(r.name, 32, top(i), kListWidth - 14, top(i + 1), 13, FW_BOLD, on || r.on ? white : 0xD5D9DE, DT_LEFT); continue; }
        if (i == p.typing) { if (p.fresh) { const float w0 = text(r.name, 0, -100, 1, -90, 14, FW_SEMIBOLD, white, DT_LEFT); GdiFlush(); box(20, top(i) + 7, 20 + std::fmin(w0, 316.f), top(i + 1) - 7, 0x7A4A60); } const float w1 = text(r.name, 20, top(i), kListWidth - 22, top(i + 1), 14, FW_SEMIBOLD, white, DT_LEFT); if (p.caret) { GdiFlush(); const float x = r.name.empty() ? 20 : std::fmin(21 + w1, kListWidth - 20.f); box(x, top(i) + 8, x + 1.5f, top(i + 1) - 8, pink); } continue; }
        if (!settings) { const int pen = p.view == kViewSaved ? kListPen : 0; text(r.name, p.view == kViewSaved ? 14 : 41, top(i), kListWidth - kListCross - (r.far_.empty() ? 4 : (pen ? 58 : 72) + pen), top(i + 1), 14, FW_SEMIBOLD, white, DT_LEFT); text(r.far_, kListWidth - kListCross - 68 - pen, top(i), kListWidth - kListCross - 4 - pen, top(i + 1), 14, FW_NORMAL, on ? white : grey, DT_RIGHT); continue; }
        text(r.name, under ? 22 : 14, top(i), r.kind == 't' ? kListWidth - 56 : 186, top(i + 1), 13, FW_SEMIBOLD, white, DT_LEFT);
        if (r.kind != 't') text(r.far_, 212, top(i), kListWidth - 32, top(i + 1), 13, r.kind == 'k' ? FW_BOLD : FW_NORMAL, on ? white : grey, DT_CENTER);
    }
    if (ideas >= 0) text("Suggested", 32, iy, kListWidth - 14, iy + kIdeaHead, 13, FW_BOLD, p.idea == -2 || p.open ? white : 0xD5D9DE, DT_LEFT);
    if (!p.line.empty()) { GdiFlush(); box(0, all, kListWidth, all + kPadLine, head); if (p.focus) box(0, all, kListWidth, all + 1.5f, pink); text(p.line, 8, all + 1, kListWidth - 8, all + kPadLine - 2, 12, FW_SEMIBOLD, p.focus ? white : grey, DT_CENTER); }
    if (!p.sign.empty()) { GdiFlush(); const float y = all + (p.line.empty() ? 0 : kPadLine); box(0, y, kListWidth, y + kPadSign, pink); text(p.sign, 8, y + 1, kListWidth - 8, y + kPadSign - 2, 13, FW_BOLD, 0x10141A, DT_CENTER); }
    if (ideas >= 0 && !p.hint.empty()) text(p.hint, 120, iy, kListWidth - 14, iy + kIdeaHead, 12, FW_SEMIBOLD, pink, DT_RIGHT);
    for (int i = 0; i < ideas; i++) { text(p.ideas[i].name, 32, ideaTop(i), kListWidth - 90, ideaTop(i + 1), 13, FW_SEMIBOLD, white, DT_LEFT); text(p.ideas[i].far_, kListWidth - 90, ideaTop(i), kListWidth - 14, ideaTop(i + 1), 13, FW_NORMAL, i == p.idea ? white : grey, DT_RIGHT); }
    if (settings && !p.help.empty()) {
        HFONT f = CreateFontW(-px(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); HGDIOBJ old = SelectObject(dc, f); RECT r{px(14), px(top(n) + 3), px(kListWidth - 14), px(top(n) + kListHelp)};
        wchar_t u[200]; const int len = MultiByteToWideChar(CP_UTF8, 0, p.help.c_str(), int(p.help.size()), u, 199); SetTextColor(dc, rgb(grey)); DrawTextW(dc, u, len, &r, DT_WORDBREAK | DT_NOPREFIX | DT_LEFT); SelectObject(dc, old); DeleteObject(f);
    }
    if (p.view == kViewFind && p.say.empty() && p.clear.empty()) text("No route yet", 10, by, kListWidth - 10, by + bh - 1, 12, FW_NORMAL, grey, DT_CENTER);      // the room is kept: the rows stay under the mouse when a route comes
    if (finder) for (int i = 0; i < 2; i++) { const bool is = p.along == (i == 1), can = i == 0 || p.adds; text(i ? "Along the route" : "Near you", i ? half : 10, ny, i ? kListWidth - 10 : half, ny + bh - 1, 13, FW_BOLD, !can ? 0x5B6470 : is || p.looking == i + 1 ? white : grey, DT_CENTER); }
    if (!p.say.empty()) text(p.say, 10, by, sx, by + bh - 1, three ? 12 : 13, FW_BOLD, p.button ? 0x10141A : white, DT_CENTER);
    if (!p.back.empty()) text(p.back, bl, by, br, by + bh - 1, three ? 12 : 13, FW_BOLD, p.backing ? 0x10141A : white, DT_CENTER);
    if (!p.clear.empty()) text(p.clear, cl, by, kListWidth - 10, by + bh - 1, three ? 12 : 13, FW_BOLD, p.clearing ? 0x10141A : white, DT_CENTER);
    const std::string tabs[4] = {"Route", "Find", p.saved, "Settings"}; for (int i = 0; i < 4; i++) text(tabs[i], 10 + i * tw, ty, 10 + (i + 1) * tw, all - 10, 13, FW_BOLD, kTabOrder[i] == p.view || kTabOrder[i] == p.tab ? white : grey, DT_CENTER);
    GdiFlush();
    box(14, kListHead - 9, 14 + wide, kListHead - 6, pink);                       // like the chosen tab at the top of the map
    if (finder) { const float m = p.along ? (half + kListWidth - 10) / 2 : (half + 10) / 2; box(m - 45, ny + bh - 3, m + 45, ny + bh - 1, pink); }
    box(tabMiddle(p.view) - tw / 2 + 18, all - 11, tabMiddle(p.view) + tw / 2 - 18, all - 9, pink);
    auto arrow = [&](float cy, bool open, bool lit) { const float u = 3.5f * s, ax = 19 * s, dx = open ? u : u / 2, dy = open ? u / 2 : u; const uint32_t c = lit || open ? pink : 0x7D8692; stroke(ax - dx, cy - dy, open ? ax : ax + dx, open ? cy + dy : cy, 0.9f * s, c); stroke(open ? ax : ax + dx, open ? cy + dy : cy, open ? ax + dx : ax - dx, open ? cy - dy : cy + dy, 0.9f * s, c); };
    if (ideas >= 0) arrow((iy + kIdeaHead / 2.f) * s, p.open, p.idea == -2);
    for (int i = 0; i < n; i++) {
        const float cy = (top(i) + rh / 2.f) * s, cx = (kListWidth - kListCross / 2.f - 2) * s, a = 4 * s; const bool hot = i == p.marked && p.cross && !p.dragging;
        if (settings) {
            const ListRow& r = p.rows[i]; const float x = kListWidth - 46, y = top(i) + rh / 2.f, in = r.on ? x + 23 : x + 9; const bool on = i == p.marked;
            if (r.kind == 'h') arrow(cy, r.on, on);
            else if (r.kind == 't') { rounded(x, y - 8, x + 32, y + 8, 8, r.on ? pink : 0x525C69); disc(in * s, y * s, 5.5f * s, 0, r.on ? 0x10141A : 0xD5D9DE); }
            else if (r.kind != 'k') for (int d : {-1, 1}) { const float ax = (d < 0 ? 200.f : kListWidth - 20.f) * s, u = 3.5f * s; const bool hit = on && p.arrow == d; if (hit) disc(ax, cy, 10 * s, 0, pink); const uint32_t c = hit ? 0x10141A : on ? white : 0x7D8692; stroke(ax - d * u / 2, cy - u, ax + d * u / 2, cy, 0.9f * s, c); stroke(ax + d * u / 2, cy, ax - d * u / 2, cy + u, 0.9f * s, c); }
            continue;
        }
        if (p.view == kViewRoute || (p.view == kViewFind && p.rows[i].look.sprite)) {                                                // the icon of the map as it is there, or a dot in the colour of the line
            const ListRow& r = p.rows[i]; const uint32_t art = artOf(r.look.sprite); const int size = px(15); std::vector<float> cover; if (art) cover = artCover(dc, art, size);
            if (cover.empty()) disc(22 * s, cy, 6.5f * s, r.ring ? 3.8f * s : 0, rgb(r.colour));
            else {
                const float y = top(i) + rh / 2.f; const uint32_t paint = rgb(r.look.paint), back_ = rgb(r.look.back); rounded(10, y - 12, 34, y + 12, 6, 0x0A0C10); rounded(11.5f, y - 10.5f, 32.5f, y + 10.5f, 4.8f, back_);
                const int x0 = int(std::lround(22 * s - size / 2.f)), y0 = int(std::lround(cy - size / 2.f)); for (int k = 0; k < size * size; k++) mix(x0 + k % size, y0 + k / size, paint, cover[k]);
            }
        }
        if (i == p.typing) continue;
        if (p.dragging || (p.view == kViewSaved && (p.rows[i].far_.empty() || p.rows[i].kind == 's'))) continue;
        if (p.view == kViewFind) {                                                 // a plus
            if (!p.adds || p.rows[i].on || p.rows[i].far_.empty()) continue;
            if (hot) disc(cx, cy, 10 * s, 0, pink);
            const uint32_t c = hot ? 0x10141A : i == p.marked ? white : 0x7D8692; stroke(cx - a, cy, cx + a, cy, 0.9f * s, c); stroke(cx, cy - a, cx, cy + a, 0.9f * s, c); continue;
        }
        if (p.view == kViewSaved) {                                                // a pen: its shaft, its point and the line it draws
            const float x = (kListWidth - kListCross - kListPen / 2.f) * s; const bool on = i == p.marked && p.pen; if (on) disc(x, cy, 10 * s, 0, pink);
            const uint32_t c = on ? 0x10141A : i == p.marked ? white : 0x7D8692; stroke(x - 1.8f * s, cy + 1.8f * s, x + 3.6f * s, cy - 3.6f * s, 1.5f * s, c); stroke(x - 4.4f * s, cy + 4.4f * s, x - 2.6f * s, cy + 2.6f * s, 0.7f * s, c);
        }
        if (hot) disc(cx, cy, 10 * s, 0, pink);
        const uint32_t c = hot ? 0x10141A : i == p.marked ? white : 0x7D8692; stroke(cx - a, cy - a, cx + a, cy + a, 0.9f * s, c); stroke(cx - a, cy + a, cx + a, cy - a, 0.9f * s, c);
    }
    for (int i = 0; i < 2; i++) { const float d = 5.f + 4 * i; stroke((kListWidth - 3 - d) * s, (all - 3) * s, (kListWidth - 3) * s, (all - 3 - d) * s, 0.8f * s, p.grip == 2 ? pink : p.grip ? white : 0x7D8692); }
    if (p.px >= 0) { disc(float(p.px), float(p.py), 5 * s, 3 * s, 0x000000); disc(float(p.px), float(p.py), 4.2f * s, 2.8f * s, 0xFFFFFF); }      // the game draws its pointer below us
    const float r = 6 * s;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float dx = std::fmax(0, std::fmax(r - x - 0.5f, x + 0.5f - (w - r))), dy = std::fmax(0, std::fmax(r - y - 0.5f, y + 0.5f - (h - r)));
        float a = r - std::hypot(dx, dy) + 0.5f; a = a < 0 ? 0 : a > 1 ? 1 : a;
        uint32_t& q = bits[y * w + x]; q &= 0xFFFFFF; a *= q == back || q == head ? 0.93f : 1; uint32_t out = uint32_t(a * 255 + 0.5f) << 24;
        for (int k = 0; k < 24; k += 8) out |= uint32_t((q >> k & 0xFF) * a + 0.5f) << k; q = out;
    }
}
