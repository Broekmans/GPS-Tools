// The window on the open map with a controller. Holding a button (the left stick pressed in, or what the player chose) goes to the window and back; a short press is given to the game. In the window a pointer of
// our own goes from button to button and presses there, so all that a click does works the same. Included by maplist.h only.
#pragma once
constexpr uint64_t kPadHold = 400;                // ms
constexpr uint64_t kPadMoving = 120;              // ms: the stick was pushed for so long already when it was pressed in: the player is moving the map, and then a hold is not for the window (a player could not move the map any more, 2026-12-30)
struct Place { int spot, part; float x0, y0, x1, y1; };
// Everything in the window that can be clicked, found by looking at the window itself, so it is right for every view. pad: a setting is one place, and no pen: typing a name takes a keyboard.
std::vector<Place> listPlaces(const MapList& l, bool pad) {
    std::vector<Place> all; const RECT r = listRect(l); const float s = listScale(l); if (s <= 0) return all;
    const float high = (r.bottom - r.top) / s; const size_t rows = listRows(l); const bool action = hasButton(l), set = l.view == kViewSettings; const int ideas = ideaRows(l); const std::vector<int> ids = set ? settingRows(l.open) : std::vector<int>();
    constexpr float kStep = 4;
    for (float y = kStep / 2; y < high; y += kStep) for (float x = kStep / 2; x < kListWidth; x += kStep) {
        bool cross = false; int part = 0; const int spot = listSpot(x, y, rows, cross, action, l.view, l.canUndo, l.rows.size(), l.here, l.backs, ideas);
        if (spot == kOnNothing || spot == kOnGrip) continue;
        if (spot == kOnTitle) { if (pad || x < kShutLeft || x >= kListWidth - 8 || y < 7 || y >= 33) continue; }      // its X
        else if (spot >= 0 && set) { const int id = size_t(spot) < ids.size() ? ids[spot] : kGroupRow; if (!pad && id < kGroupRow && (kSettingRows[id].kind == 'n' || kSettingRows[id].kind == 'c') && !(part = settingArrow(x))) continue; }      // only its arrows
        else if (spot >= 0 && l.view == kViewSaved) { const bool own = spot < int(l.own); part = !own ? 0 : cross ? 1 : onPen(x) ? 2 : 0; if (pad && (part == 2 || spot >= int(l.routes.size()))) continue; }
        else if (spot >= 0) { part = cross; if (pad && l.view == kViewFind && (spot >= int(l.found.size()) || (part && !l.adds))) continue; }
        Place* p = nullptr; for (size_t i = all.size(); i-- && !p;) if (all[i].spot == spot && all[i].part == part) p = &all[i];
        const float x0 = x - kStep / 2, y0 = y - kStep / 2, x1 = x + kStep / 2, y1 = y + kStep / 2;
        if (!p) all.push_back({spot, part, x0, y0, x1, y1}); else { p->x0 = std::fmin(p->x0, x0); p->y0 = std::fmin(p->y0, y0); p->x1 = std::fmax(p->x1, x1); p->y1 = std::fmax(p->y1, y1); }
    }
    return all;
}
// From one place to the next: up and down to the nearest line, there to what is closest to the column the player is in; left and right along the line.
int placeNext(const std::vector<Place>& all, int from, int dir, float& column) {
    auto cx = [&](int i) { return (all[i].x0 + all[i].x1) / 2; }; auto cy = [&](int i) { return (all[i].y0 + all[i].y1) / 2; }; int best = -1;
    if (dir > 2) { for (int i = 0; i < int(all.size()); i++) { const float d = (cx(i) - cx(from)) * (dir == 3 ? -1 : 1); if (std::fabs(cy(i) - cy(from)) < 10 && d > 4 && (best < 0 || d < std::fabs(cx(best) - cx(from)))) best = i; } if (best >= 0) column = cx(best); return best < 0 ? from : best; }
    float line = 1e9f; auto down = [&](int i) { return (cy(i) - cy(from)) * (dir == 1 ? -1 : 1); };
    for (int i = 0; i < int(all.size()); i++) if (down(i) > 10) line = std::fmin(line, down(i));
    for (int i = 0; i < int(all.size()); i++) if (down(i) > 10 && down(i) < line + 8 && (best < 0 || std::fabs(cx(i) - column) < std::fabs(cx(best) - column))) best = i;
    return best < 0 ? from : best;
}
// Once per frame of the open map, before the mouse is looked at.
void padListFrame() {
    static uint32_t was; static uint64_t frame, used, since, again; static uint64_t pushed; static bool fired, inside, rest, moving; static int spot, part, dir, held; static float column; static POINT cursor;
    PadUi& u = g_padUi; const uint64_t now = GetTickCount64(); HWND w; const bool front = gameInFront(w), fresh_ = now - frame > 500; frame = now;
    AcquireSRWLockShared(&g_cfgLock); const int chosen = g_cfg.padMap; ReleaseSRWLockShared(&g_cfgLock); static int button; if (const int b = chosen > 0 ? kPadFirst[chosen - 1] : -1; b != button) { if (!(was >> (button < 0 ? 31 : button) & 1)) { button = b; since = 0; } } g_padWindow = button; const uint32_t bit = button < 0 ? 0 : 1u << button;      // another one counts once the old one is up
    const PadState in = front ? padState() : PadState{}; if (fresh_) { was = in.buttons; since = pushed = 0; u.focus = u.down = u.seen = false; }      // what was held when the map opened means nothing here
    uint32_t fresh = in.buttons & ~was; const uint32_t gone = was & ~in.buttons; was = in.buttons; u.ps = in.ps;
    AcquireSRWLockShared(&g_listLock); MapList l = g_list; ReleaseSRWLockShared(&g_listLock); const bool shown = l.shown && now - l.shown < 250 && !openList(), touched = in.buttons || std::hypot(in.x, in.y) > 0.4f;
    if (fresh_ && shown && l.guide >= 0 && g_padLast && in.there && padTaken()) { u.seen = true; used = now; }      // the map was opened with it
    if (std::hypot(in.x, in.y) <= 0.4f) pushed = 0; else if (!pushed) pushed = now;
    if (touched) { used = now; if (shown && !u.seen && padTaken()) u.seen = true; }
    POINT at; if (GetCursorPos(&at)) { const int far_ = std::abs(at.x - cursor.x) + std::abs(at.y - cursor.y); if (fresh_) cursor = at; else if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) || far_ > 12) { cursor = at; if (now - used > 500) u.seen = u.focus = false; } }      // the mouse: that one now. The game puts the pointer somewhere itself as well
    if (!shown || !front) u.focus = false;
    const bool guide = l.guide >= 0, woke = guide && !u.focus; if (guide) { u.focus = shown && front && u.seen; since = 0; }      // the tutorial has A and B right away
    else if (shown && u.seen) {
        g_padStickHide = now + 400;               // until it is clear which press it is
        if (fresh & bit) { since = now; fired = false; inside = u.focus; moving = !inside && button == 7 && pushed && now - pushed >= kPadMoving; }      // out of the window it always works
        if (since && !fired && !moving && now - since >= kPadHold && in.buttons & bit) { fired = true; rest = false; u.focus = !u.focus; u.down = false; spot = 0; part = 0; dir = 0; column = 160; fresh = 0; say("GpsTools: the controller is for %s", u.focus ? "the window" : "the map"); }
        if (gone & bit) { if (since && !fired && !inside && now - since < kPadHold) g_padPulse = now + 100; since = 0; }
    } else { since = 0; }
    static bool hadSteps; if (u.focus && guide) { g_padSteps = now + 400; hadSteps = true; } else if (hadSteps && in.buttons & 3) g_padSteps = now + 400; else if (hadSteps) { hadSteps = false; g_padSteps = 0; }      // the same for its two buttons
    static bool had; const bool ours = u.focus && !guide; if (ours || (had && in.buttons)) { g_padHide = now + 400; had = true; } else if (had) { had = false; g_padHide = 0; }      // after the window until everything is let go, or the last press would still do something
    if (!u.focus) { u.down = false; return; }
    const bool a = in.buttons & 1, b = fresh >> 1 & 1;
    if (l.typing >= 0) { if (b || (fresh & 1)) typeCommit(); u.down = false; return; }
    if (g_pickInList) { if (b || (fresh & 1)) stopPicking(); u.down = false; return; }
    if (guide) {
        u.down = false; u.mouse = {-30000, -30000}; spot = part = 0; const int by = woke ? 0 : fresh & 1 ? 1 : b ? -1 : 0; if (!by) return;      // the press it woke up with does nothing
        AcquireSRWLockExclusive(&g_listLock); guideStep(g_list, by); const bool over = g_list.guide < 0 && g_list.guideAt; ReleaseSRWLockExclusive(&g_listLock); if (over) u.focus = false; return;      // opened in the settings: back to those
    }
    const std::vector<Place> all = listPlaces(l, true); if (all.empty()) { u.focus = false; return; }
    const RECT r = listRect(l); const float s = listScale(l); auto to = [&](float x, float y) { u.mouse = {LONG(r.left + x * s), LONG(r.top + y * s)}; };
    if (!(in.buttons & bit) && std::hypot(in.x, in.y) < 0.3f) rest = true;      // the stick that was pressed in is seldom quite straight: it chooses nothing until it has been let go
    int d = 0; for (int i = 0; i < 4; i++) if (in.buttons >> (kPadUp + i) & 1) d = i + 1;
    if (!d && rest && std::hypot(in.x, in.y) > 0.55f) d = std::fabs(in.y) >= std::fabs(in.x) ? in.y < 0 ? 1 : 2 : in.x < 0 ? 3 : 4;
    int go = 0; if (d != dir) { dir = d; again = now + 400; go = d; } else if (d && now >= again) { again = now + 110; go = d; }      // held: on it goes
    if (u.down && l.drag >= 0) {                  // a row in hand
        if (b) { AcquireSRWLockExclusive(&g_listLock); g_list.drag = -1; ReleaseSRWLockExclusive(&g_listLock); spot = l.drag; part = 0; u.down = false; to(-100, -100); return; }      // put back
        const int n = int(l.rows.size()); if (go == 1 && held > 0) held--; if (go == 2 && held + 1 < n) held++;
        spot = held; part = 0; u.down = a; to(160, kListHead + (held + 0.5f) * kListRow); return;
    }
    if (b) { u.focus = u.down = false; say("GpsTools: the controller is for the map"); return; }
    int i = -1; for (int k = 0; k < int(all.size()); k++) if (all[k].spot == spot && all[k].part == part) i = k;
    if (i < 0) { float best = 1e9f; for (int k = 0; k < int(all.size()); k++) { const float dx = (all[k].x0 + all[k].x1) / 2 - (u.mouse.x - r.left) / s, dy = (all[k].y0 + all[k].y1) / 2 - (u.mouse.y - r.top) / s, m = spot >= 0 ? float(k) : std::hypot(dx, dy * 3); if (m < best) { best = m; i = k; } } if (spot >= 0) for (int k = 0; k < int(all.size()); k++) if (all[k].spot >= 0 && !all[k].part) { i = k; if (all[k].spot >= spot) break; } }      // it went away: the row nearest to it, or what is closest
    const int tab = (fresh >> kPadRight & 1) - (fresh >> kPadLeft & 1);
    if (tab && !a) {                              // the views, from the left
        int k = 0; while (kTabOrder[k] != l.view) k++;
        AcquireSRWLockExclusive(&g_listLock); g_list.view = kTabOrder[(k + tab + 4) % 4]; g_list.hang = -1; g_list.ask = -1; g_list.restoreAt = g_list.clearAt = 0; ReleaseSRWLockExclusive(&g_listLock);
        spot = part = 0; column = 160; u.down = false; to(-100, -100); return;      // the next frame knows its rows
    }
    if (go && !a) {
        const std::vector<int> ids = l.view == kViewSettings ? settingRows(l.open) : std::vector<int>(); const int id = all[i].spot >= 0 && all[i].spot < int(ids.size()) ? ids[all[i].spot] : kGroupRow;
        if (go > 2 && id < kGroupRow && (kSettingRows[id].kind == 'n' || kSettingRows[id].kind == 'c')) { AcquireSRWLockExclusive(&g_listLock); g_list.change = id; g_list.by = go == 3 ? -1 : 1; ReleaseSRWLockExclusive(&g_listLock); }
        else i = placeNext(all, i, go, column);
    }
    spot = all[i].spot; part = all[i].part; if (fresh & 1) held = spot; u.down = a && (u.down || (fresh & 1)); to((all[i].x0 + all[i].x1) / 2, (all[i].y0 + all[i].y1) / 2);
}
// Below that, as long as the controller is for the window: that the map does not move now, and the way back.
std::string padSign(const MapList& l) { const PadUi u = g_padUi; return !u.focus || l.typing >= 0 || l.drag >= 0 ? "" : std::string("Controller is in this window     ") + (u.ps ? "Circle" : "B") + ": back to the map"; }
// The line below the window: what the buttons do now.
std::string padLine(const MapList& l, int marked, bool cross, char kind) {
    const PadUi u = g_padUi; if (!u.seen) return "";
    if (!u.focus) { const int b = g_padWindow; return b < 0 ? "" : b == 7 ? "Press in and hold the left stick to use this window" : b == 8 ? "Press in and hold the right stick to use this window" : u.ps ? "Hold Create to use this window" : "Hold View to use this window"; }
    const std::string yes = u.ps ? "Cross: " : "A: ", no = u.ps ? "Circle: " : "B: ", tabs = u.ps ? "L1 R1: tabs" : "LB RB: tabs", gap = "     ";
    if (l.typing >= 0) return yes + "keep the name";
    if (l.drag >= 0) return "Up, down: move" + gap + no + "put back";
    const std::string does = marked < 0 ? "choose" : l.view == kViewRoute ? cross ? "remove" : l.rows.size() > 1 ? "show, hold: move" : "show" : l.view == kViewSaved ? cross ? "delete" : "load" : "choose";
    return (l.view == kViewSettings && (kind == 'n' || kind == 'c') ? "Left, right: change" : yes + does) + gap + tabs;      // the way back to the map is below it
}
