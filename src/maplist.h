// The list of stops while the map is open. The game's scripts stand still then, so it is a small window of our own above the
// game, which no mouse message ever reaches. The rows can be dragged into another order, each has an X that removes it, and
// a button finds the shortest order, another one removes the route. The tabs at the bottom show the saved routes, a click loads one and its X deletes it, or the settings.
// The map's update and its panning follow the mouse, the window's thread only draws. Included by markers.h only.
#pragma once
#include "listpaint.h"
#include "guide.h"
#include "saved.h"
#include "find.h"
#include "padread.h"

constexpr uint32_t kMapPan = 0x22DAAC0;           // bool(map, how far): dragging the map with the mouse ends here
const uint8_t kMapPanCode[11] = {0x56, 0x48, 0x83, 0xEC, 0x60, 0xC5, 0x78, 0x29, 0x44, 0x24, 0x50};
bool (*g_mapPan)(void*, const void*);             // null: cannot be held, so no dragging in the list

std::atomic<bool> g_drive{false};               // Auto drive is wanted: drive.h

#include "above.h"
struct MapList {
    std::vector<Marker> rows;                     // the stops in driving order, the end last
    RECT game{}; uint64_t shown = 0;              // when the map last asked for it
    HWND window = nullptr;                        // the game's own
    POINT mouse{}; bool down = false, mine = false; uint64_t up = 0;      // mine: the button went down on the list
    int drag = -1, from = -1, to = -1, look = -1; bool away = false;      // the row that is held; a move that is still to be made; a row that was only clicked; the held row has been elsewhere
    float x = -1, y = -1; bool moving = false, moved = false; POINT grab{};      // where it is, in percent of the room there is; being dragged by its title; to be kept
    float size = 1; bool sizing = false;          // of the window, by its corner; being dragged by that
    float me[2]{}; bool known = false;
    int cross = -1, remove = -1, pressed = 0; bool sort = false, clear = false, back = false, backs = false;      // back: Round trip was clicked; backs: that button is there
    uint64_t clearAt = 0;      // the X or button that is held; what is still to be done; the first click on Clear route
    int view = kViewRoute; bool off = false, here = false, save = false; uint64_t seen = 0;     // off: GPS Tools is switched off; here: there is a route that can be saved
    int setting = -1, arrow = 0, change = -1, by = 0; bool restore = false; uint64_t restoreAt = 0;      // the setting that is held, on which arrow; the change to make; the first click on Restore defaults
    bool canUndo = false, undo = false, pen = false; int rename = -1, naming = -1; std::string total;      // something to undo; to be done; the pen is held; the saved route to name, the one that waits for its name
    bool shut = false;                            // the X in the title is held: only without the map
    int typing = -1; std::string typed; bool typedFresh = false;      // the saved route whose name is being typed, and what is there so far
    std::vector<FindRow> found; int find = -1, foundLast = -1; bool add = false, adds = false, along = false;      // the finder: the row that was clicked, on its plus; the kind chosen last; there is a route with room for one more; look along the route
    unsigned open = 0; int hang = -1;              // the categories that are open, as long as the game runs; where the top stays after one was clicked, from the top of the game
    std::vector<ListRow> ideas; int ideasOpen = -1, idea = -1;      // the suggested routes in the view of the route; opened or closed by the player, -1: open as long as there is no route; the one that was clicked
    std::vector<ListRow> routes; size_t own = 0; int row = -1, load = -1, erase = -1, ask = -1; uint64_t askAt = 0;      // own: so many are saved ones, the others are suggested; row: the route that is held; ask: its X was clicked once
    int guide = -1; uint64_t guideAt = 0;         // the step of the tutorial that is shown instead of the list, -1: none; when it came by itself, 0: the player asked for it
    const char* told = ""; uint64_t toldAt = 0;                            // what came of saving
} g_list;
// The shortest order needs the roads, and those are the search's: the button asks for a new search, which leaves its answer here for the map.
SRWLOCK g_sortLock = SRWLOCK_INIT; uint64_t g_sortAsked, g_sortSaid; bool g_sortBest; std::vector<Marker> g_sortRows; std::vector<int> g_sortOrder;      // guarded by the lock. said: when the answer came; best: it was the shortest already
const char* sortText() {
    AcquireSRWLockShared(&g_sortLock); const uint64_t now = GetTickCount64(), asked = g_sortAsked, said = g_sortSaid; const bool best = g_sortBest; ReleaseSRWLockShared(&g_sortLock);
    return asked && now - asked < 4000 ? "Searching..." : said && now - said < 2500 ? best ? "Already shortest" : "Shortest set" : "Shortest route";
}
SRWLOCK g_listLock = SRWLOCK_INIT; std::atomic<bool> g_listStop{false}; std::atomic<HANDLE> g_listThread{nullptr};

size_t listRows(const MapList& l) { return l.view == kViewSettings ? settingRows(l.open).size() : l.view == kViewSaved ? std::max<size_t>(1, l.routes.size()) : l.view == kViewFind ? std::max<size_t>(1, l.found.size()) : l.rows.size(); }
bool hasButton(const MapList& l) { return l.view == kViewFind || (l.view == kViewSettings || (l.view == kViewSaved ? l.here : !l.rows.empty())); }
bool ideasShown(const MapList& l) { return l.ideasOpen < 0 ? l.rows.empty() : l.ideasOpen > 0; }
int ideaRows(const MapList& l) { return l.view != kViewRoute || l.ideas.empty() ? -1 : ideasShown(l) ? int(l.ideas.size()) : 0; }
float routeScale(const MapList& l) { return float(l.game.bottom - l.game.top) / 1080 * l.size; }
// The tutorial goes a step on or back. Before the first and after the last it is over.
void guideStep(MapList& l, int by) { l.guide += by; if (l.guide >= kGuideSteps || l.guide < 0) l.guide = -1; }
float listScale(const MapList& l) {               // the settings fit on the screen with every category open
    if (l.guide >= 0) return float(l.game.bottom - l.game.top) / 1080 * kGuideLarge;
    static const int all = listHeight(settingRows(~0u).size(), true, kViewSettings); const float most = 1080.f / (all + (g_padUi.seen ? kPadLine + kPadSign : 0));
    return l.view == kViewSettings && l.size > most ? routeScale(l) / l.size * most : routeScale(l);
}
RECT listRect(const MapList& l) {
    if (l.guide >= 0) { const float s = listScale(l); const int w = int(kGuideWide * s), h = int(kGuideHigh * s), x = (l.game.left + l.game.right - w) / 2, y = (l.game.top + l.game.bottom - h) / 2; return {x, y, x + w, y + h}; }      // in the middle
    const float s = listScale(l), s0 = routeScale(l); const int w = int(kListWidth * s), w0 = int(kListWidth * s0), h = int((listHeight(listRows(l), hasButton(l), l.view) + ideasHeight(ideaRows(l))) * s), base = int(listHeight(l.rows.size(), !l.rows.empty()) * s0), e = int(kListEdge * s0 / l.size);
    const int left = l.x < 0 ? l.game.left + e : l.game.left + int(std::lround((l.game.right - l.game.left - w0) * l.x / 100)), low = l.y < 0 ? l.game.bottom - e : l.game.top + base + int(std::lround((l.game.bottom - l.game.top - base) * l.y / 100));
    const int room = g_padUi.seen ? int((kPadLine + kPadSign) * s) : 0;      // for the lines with the buttons
    const int top = std::max(int(l.game.top), (l.view == kViewSettings || l.view == kViewFind) && l.hang >= 0 ? std::min(int(l.game.top) + l.hang, int(l.game.bottom) - room - h) : std::min(low, int(l.game.bottom) - room) - h);      // the place is that of the route's view; the others have the same bottom, so the tabs stay under the mouse
    return {left, top, left + w, top + h};
}
int listAt(const MapList& l, bool& cross) { const RECT r = listRect(l); const float s = listScale(l); if (l.guide >= 0) { cross = false; return guideSpot((l.mouse.x - r.left) / s, (l.mouse.y - r.top) / s); } const int spot = listSpot((l.mouse.x - r.left) / s, (l.mouse.y - r.top) / s, listRows(l), cross, hasButton(l), l.view, l.canUndo, l.rows.size(), l.here, l.backs, ideaRows(l)); if (l.view == kViewSaved && spot >= int(l.own) && !l.routes.empty()) cross = false; return spot; }
std::atomic<bool> g_shutAsked{false};      // it was clicked: told by openListTick
bool shutAt(const MapList& l) { const RECT r = listRect(l); const float s = listScale(l), x = (l.mouse.x - r.left) / s, y = (l.mouse.y - r.top) / s; return openList() && l.guide < 0 && x >= kShutLeft && x < kListWidth - 8 && y >= 7 && y < 33; }
bool penAt(const MapList& l) { bool c; const int spot = listAt(l, c); return l.view == kViewSaved && spot >= 0 && spot < int(l.own) && onPen((l.mouse.x - listRect(l).left) / listScale(l)); }
int arrowAt(const MapList& l) { return settingArrow((l.mouse.x - listRect(l).left) / listScale(l)); }
int listRow(const MapList& l) {                   // the row nearest to the pointer: where a dragged one would go
    const RECT r = listRect(l); const int n = int(l.rows.size()), i = int(std::floor(((l.mouse.y - r.top) / listScale(l) - kListHead) / kListRow)); return i < 0 ? 0 : i >= n ? n - 1 : i;
}
bool gameInFront(HWND& w) { DWORD front = 0; w = GetForegroundWindow(); GetWindowThreadProcessId(w, &front); return w && front == GetCurrentProcessId(); }

void typeCommit();      // in typing.h
#include "padlist.h"
// Looks at the mouse. True while a press that began on the list lasts, and shortly after: the map must not see it.
std::atomic<bool> g_listThrough{false};           // the press is on the tutorial, beside its buttons: no click on the map, but the map can be dragged by it
bool listMouse() {
    static uint64_t away; HWND w; const uint64_t now = GetTickCount64(); const bool front = gameInFront(w), pad = g_padUi.focus, down = front && (pad ? g_padUi.down : openList() ? g_openDown.load() : (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0); if (!front) away = now; const bool wakes = away && now - away < 400;      // the click that gives the game the focus back does nothing in the list
    AcquireSRWLockExclusive(&g_listLock); MapList& l = g_list; GetCursorPos(&l.mouse); if (pad) l.mouse = g_padUi.mouse;
    const bool shown = l.shown && now - l.shown < 250; const RECT r = listRect(l); const LONG left = r.left;
    bool cross; const int spot = listAt(l, cross);
    if (down && !l.down && wakes) { l.mine = shown && PtInRect(&r, l.mouse); l.cross = l.row = l.setting = l.drag = -1; l.pressed = 0; }
    else if (down && !l.down && shown && l.typing >= 0) { typeCommit(); l.mine = PtInRect(&r, l.mouse); l.cross = l.row = l.setting = l.drag = -1; l.pressed = 0; }      // a click while typing only keeps the name
    else if (down && !l.down) {
        l.mine = shown && PtInRect(&r, l.mouse); const bool real = l.mine && l.view != kViewSettings && (l.view == kViewRoute || spot < int(l.view == kViewFind ? l.found.size() : l.routes.size())); l.cross = real && cross ? spot : -1; l.pressed = l.mine && (spot == kOnButton || spot == kOnClear || spot == kOnBack || spot == kOnUndo || spot == kOnDrive || spot == kOnGuide || spot == kOnNext || spot == kOnPrev || spot == kOnNear || (spot == kOnAlong && l.adds) || onTab(spot) || spot <= kOnIdeas) ? spot : 0;
        l.setting = l.mine && l.view == kViewSettings && spot >= 0 ? spot : -1; l.arrow = arrowAt(l); if (g_pickInList) { l.setting = -1; stopPicking(); }      // a click ends the wait for a key
        l.row = real && (l.view == kViewSaved || l.view == kViewFind) && spot >= 0 && !cross ? spot : -1; l.pen = penAt(l);
        l.drag = l.mine && l.view == kViewRoute && g_mapPan && l.rows.size() > 1 && spot >= 0 && !cross ? spot : -1; l.away = false;
    }
    if (down && !l.down) { l.shut = l.mine && !wakes && shutAt(l); g_listThrough = l.mine && !wakes && l.guide >= 0 && spot == kOnNothing; }
    if (l.drag >= 0 && down && listRow(l) != l.drag) l.away = true;
    if (!down && l.down) {
        if (l.shut && shown && shutAt(l)) g_shutAsked = true;
        l.shut = false;
        l.up = now; if (l.drag >= 0 && shown) { if (!l.away && spot == l.drag && !cross) l.look = spot; else { l.from = l.drag; l.to = listRow(l); } } l.drag = -1;
        if (l.cross >= 0 && shown && cross && spot == l.cross) {      // let go beside it: nothing happens
            if (l.view == kViewRoute) l.remove = spot; else if (l.view == kViewFind) { l.find = spot; l.add = l.adds; l.hang = r.top - l.game.top; } else if (l.ask == spot && now - l.askAt < 4000) { l.erase = spot; l.ask = -1; } else { l.ask = spot; l.askAt = now; }      // a saved route only goes at the second click
        }
        if (l.row >= 0 && shown && !cross && spot == l.row && l.pen == penAt(l)) { if (l.view == kViewFind) { l.find = spot; l.add = false; l.hang = r.top - l.game.top; } else (l.pen ? l.rename : l.load) = spot; }
        if (l.setting >= 0 && shown && spot == l.setting) {
            const int id = settingRows(l.open)[spot];
            if (id >= kGroupRow) { l.hang = r.top - l.game.top; l.open ^= 1u << (id - kGroupRow); }      // its name stays under the mouse
            else { l.change = id; l.by = kSettingRows[id].kind == 'n' && !l.arrow ? 0 : l.arrow < 0 ? -1 : 1; }      // beside the arrows a number stays
        }
        if (l.pressed && shown && spot == l.pressed) {
            if (l.view == kViewFind && (spot == kOnClear || spot == kOnButton || spot == kOnBack)) l.hang = r.top - l.game.top;      // the place depends on how long the route is
            if (spot == kOnNext || spot == kOnPrev) guideStep(l, spot == kOnNext ? 1 : -1);
            else if (spot == kOnGuide) { l.guide = 0; l.guideAt = l.restoreAt = 0; }
            else if (spot == kOnClear) { if (l.rows.size() < 2 || now - l.clearAt < 4000) { l.clear = true; l.clearAt = 0; } else l.clearAt = now; }      // more than one place: only at the second click
            else if (spot == kOnIdeas) l.ideasOpen = !ideasShown(l); else if (spot < kOnIdeas) l.idea = kOnIdeas - 1 - spot;
            else if (spot == kOnBack) l.back = true;
            else if (spot == kOnUndo) l.undo = true;
            else if (spot == kOnNear || spot == kOnAlong) { l.along = spot == kOnAlong; l.hang = r.top - l.game.top; }
            else if (spot == kOnDrive) g_drive = !g_drive;      // begins once the map is closed; a second click takes it back
            else if (spot != kOnButton) { if (l.view != spot - kOnTab) l.hang = -1; l.view = spot - kOnTab; l.ask = -1; l.restoreAt = l.clearAt = 0; }
            else if (l.view != kViewSettings) (l.view == kViewSaved ? l.save : l.sort) = true;
            else if (now - l.restoreAt < 4000) { l.restore = true; l.restoreAt = 0; } else l.restoreAt = now;      // only at the second click
        }
        l.cross = l.row = l.setting = -1; l.pressed = 0;
    }
    if (down && !l.down && !wakes && l.mine && g_mapPan && spot == kOnTitle && !l.shut) { l.moving = true; l.grab = {l.mouse.x - r.left, l.mouse.y - r.top}; }
    if (down && !l.down && !wakes && l.mine && g_mapPan && spot == kOnGrip) { l.sizing = true; l.grab = {r.right - l.mouse.x, r.top}; }
    const bool sized = l.sizing && shown; if (sized) { const float to = float(l.mouse.x + l.grab.x - r.left) / (kListWidth * routeScale(l) / l.size), now_ = std::fmax(kListSmall, std::fmin(kListLarge, to)); if (std::fabs(now_ - l.size) * kListWidth >= 1) { l.size = now_; l.moved = true; } }
    if ((l.moving || (sized && l.moved)) && shown) {      // resizing keeps the corner at the top left, as long as there is room
        const RECT r = listRect(l); const int w = l.game.right - l.game.left - int(kListWidth * routeScale(l)), base = int(listHeight(l.rows.size(), !l.rows.empty()) * routeScale(l)), h = l.game.bottom - l.game.top - base; auto part = [](int at, int room) { const float f = room > 0 ? 100.f * at / room : 0; return f < 0 ? 0 : f > 100 ? 100 : f; };
        const POINT to = sized ? POINT{left, l.grab.y} : POINT{l.mouse.x - l.grab.x, l.mouse.y - l.grab.y}; if (l.moved || to.x != r.left || to.y != r.top) { l.x = part(to.x - l.game.left, w); l.y = part(to.y + (r.bottom - r.top) - base - l.game.top, h); l.hang = -1; l.moved = true; }      // a click alone moves nothing
    }
    if (!down || !shown) l.moving = l.sizing = false;
    if (!shown) { l.drag = l.cross = l.row = l.setting = -1; l.pressed = 0; }
    l.down = down; const bool hold = l.mine && (down || now - l.up < 300); if (!hold) l.mine = g_listThrough = false;
    ReleaseSRWLockExclusive(&g_listLock); return hold;
}
// Which icon lies under the cursor of the open map. The game asks it on every frame, also when our window is in between: then the answer is none, the game's own way.
// Otherwise the icon below the window is selected: the game shows its name there, and other mods their card, half behind the window.
constexpr uint32_t kMapIconAt = 0x2324D50;        // void(map cursor, {icon, handle, kind}, where on the screen, 0 to 1)
const uint8_t kMapIconAtCode[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x18};
void (*g_mapIconAt)(void*, void*, const float*);
bool behindList(const float* spot) {              // both the mouse and the game's cursor: with a controller that one is somewhere else
    AcquireSRWLockShared(&g_listLock); const MapList& l = g_list; const RECT r = listRect(l); const POINT at = {LONG(l.game.left + spot[0] * (l.game.right - l.game.left)), LONG(l.game.top + spot[1] * (l.game.bottom - l.game.top))}; POINT m{};
    const bool is = l.shown && GetTickCount64() - l.shown < 250 && !g_padUi.focus && GetCursorPos(&m) && PtInRect(&r, m) && PtInRect(&r, at); ReleaseSRWLockShared(&g_listLock); return is;
}
void iconAtHook(void* cursor, void* out, const float* spot) { if (behindList(spot)) memset(out, 0, 16); else g_mapIconAt(cursor, out, spot); }
void lookAt(float x, float y); void lookEnd();
bool panHook(void* map, const void* by) { if (listMouse() && !g_listThrough) return false; lookEnd(); return g_mapPan(map, by); }      // the player moves the map: that wins

template <class T> std::vector<T> movedRow(std::vector<T> v, int from, int to) {
    if (from < 0 || to < 0 || from >= int(v.size()) || to >= int(v.size())) return v;
    T x = v[from]; v.erase(v.begin() + from); v.insert(v.begin() + to, x); return v;
}

// The waypoint goes to a place that was a stop until now.
void putEnd(const Marker& last) {
    g_stopsMade++; uint8_t* waypoint = at<uint8_t*>(g_base, kMarkerLists); const float at3[3] = {last.x, last.y, last.z}; g_endIcon = 0;
    if (last.poi) { if (at<void*>(waypoint, 8)) reinterpret_cast<void (*)(void*, uint32_t)>(g_base + kClearWaypoint)(waypoint, 0); if (putOnIcon(last.handle, at3)) g_endIcon = last.handle; }
    else dropStopIcon(last.handle);
    if (!g_endIcon) reinterpret_cast<void (*)(void*, const float*, float, void*)>(g_base + kSetWaypoint)(waypoint, at3, at3[2], nullptr);
    markersSeen();                                                                 // the search for the new end takes the stops along
}
// The player clicked the end away on the map, and there are stops: the last of them is the end now. Runs right after the game has dealt with that click.
void endDeleted() {
    if (!g_endDeleted) return;
    g_endDeleted = false;
    AcquireSRWLockExclusive(&g_stopLock); const bool any = !g_stops.empty(); const Marker last = any ? g_stops.back() : Marker{}; if (any) { g_stops.pop_back(); g_stopsGoal[0] = last.x; g_stopsGoal[1] = last.y; } const size_t left = g_stops.size(); ReleaseSRWLockExclusive(&g_stopLock);
    if (!any) return;
    AcquireSRWLockExclusive(&g_markLock); g_closest.clear(); ReleaseSRWLockExclusive(&g_markLock);
    putEnd(last); say("GpsTools: end removed on the map, the route now ends at the stop before it, %.0f, %.0f, with %zu to go before that", last.x, last.y, left);
}

// Another order of the rows, or the rows without the end. The numbers and colours follow. When another place becomes the end, the
// waypoint moves there, and the old end becomes a stop if it is still in the list. Runs in the map's own update.
bool setOrder(const std::vector<Marker>& rows, std::vector<Marker> v) {
    const std::vector<Marker> now = stopsNow(); float was[3]; if (v.empty() || !waypointAt(was) || now.size() + 1 != rows.size()) return false;
    for (size_t i = 0; i < now.size(); i++) if (!(now[i] == rows[i])) return false;       // changed in the meantime
    const Marker last = v.back(); const bool same = !last.handle; bool keep = false; for (const Marker& m : v) keep |= !m.handle;      // the end has no handle here
    if (!same && keep) {
        const uint32_t poi = waypointPoi(), icon = poi ? poi : makeStopIcon(was);
        if (!icon) { say("GpsTools: the game made no icon for the old end, the order stays"); return false; }
        for (Marker& m : v) if (!m.handle) m = {icon, was[0], was[1], poi != 0, was[2], 0};
    }
    v.pop_back(); for (size_t i = 0; i < v.size(); i++) v[i].n = int(i) + 1;
    AcquireSRWLockExclusive(&g_stopLock); g_stops = v; if (!same) { g_stopsGoal[0] = last.x; g_stopsGoal[1] = last.y; } ReleaseSRWLockExclusive(&g_stopLock);
    AcquireSRWLockExclusive(&g_markLock); g_closest.clear(); if (same) g_routed.clear(); ReleaseSRWLockExclusive(&g_markLock);      // mapTick draws the route again
    if (same) return true;
    for (const Marker& m : v) if (std::hypot(m.x - was[0], m.y - was[1]) < 1) markersNew(m);
    putEnd(last); return true;
}
void reorderStops(const std::vector<Marker>& rows, int from, int to) {
    if (from != to && setOrder(rows, movedRow(rows, from, to))) say("GpsTools: row %d of the list dragged to %d%s", from + 1, to + 1, from + 1 == int(rows.size()) || to + 1 == int(rows.size()) ? ", the route has another end" : "");
}
void removeRow(const std::vector<Marker>& rows, int i) {      // the X of a row. Without the end, the last stop is the new end; without the only row there is no route
    if (i < 0 || i >= int(rows.size())) return;
    if (rows.size() == 1) { say("GpsTools: the only place of the route removed in the list"); clearHook(at<uint8_t*>(g_base, kMarkerLists), 0); return; }
    const Marker gone = rows[i];
    if (!gone.handle) { std::vector<Marker> v = rows; v.pop_back(); if (!setOrder(rows, v)) return; }
    else {
        if (!dropStops([&](const Marker& o) { return o == gone; })) return;
        AcquireSRWLockExclusive(&g_stopLock); for (Marker& o : g_stops) if (o.n > gone.n) o.n--; ReleaseSRWLockExclusive(&g_stopLock);      // the later ones move up
    }
    say("GpsTools: %s at %.0f, %.0f removed in the list, %zu left", gone.handle ? "stop" : "end", gone.x, gone.y, stopsNow().size());
}
// The other button: the whole route goes, as with a click on each of its places.
void clearRoute(size_t places) {
    const int n = clearStops(); clearHook(at<uint8_t*>(g_base, kMarkerLists), 0); say("GpsTools: route cleared in the list, %zu place%s, %d stop%s", places, places == 1 ? "" : "s", n, n == 1 ? "" : "s");
}
#include "undo.h"
bool tripLeft(const float end[2], size_t stops, const float* me, float& metres, float& seconds, bool& more);      // in triptotal.h
std::string tripText(float metres, float seconds, bool more);
// The button: asks the next search for the shortest order, and has the route searched again.
void askShortest(const std::vector<Marker>& rows) {
    AcquireSRWLockExclusive(&g_sortLock); g_sortAsked = GetTickCount64(); g_sortSaid = 0; g_sortRows = rows; g_sortOrder.clear(); ReleaseSRWLockExclusive(&g_sortLock);
    AcquireSRWLockExclusive(&g_markLock); g_routed.clear(); ReleaseSRWLockExclusive(&g_markLock);      // mapTick draws the route again
}
// The search's part, with the roads at hand.
void findShortest(World& w, const float from[2], bool keepEnd) {
    AcquireSRWLockExclusive(&g_sortLock); std::vector<Marker> rows; if (g_sortAsked && g_sortOrder.empty() && GetTickCount64() - g_sortAsked < 4000) rows = g_sortRows; ReleaseSRWLockExclusive(&g_sortLock);
    if (rows.size() < 2) return;
    LARGE_INTEGER t0, t1, hz; QueryPerformanceCounter(&t0);
    std::vector<Dir> places{{from[0], from[1]}}; for (const Marker& m : rows) places.push_back({m.x, m.y});
    const auto d = Router::roadLengths(w, places); std::vector<int> order = Router::shortestOrder(d, keepEnd), now; for (size_t i = 0; i < rows.size(); i++) now.push_back(int(i) + 1);
    const float before = Router::orderLength(d, now), after = Router::orderLength(d, order); if (after > before - 20) order = now;      // not for a few metres
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&hz); std::string t; for (int i : order) t += (t.empty() ? "" : ", ") + std::to_string(i);
    say("GpsTools: shortest order of the list is %s: %.0f m by road instead of %.0f m (%.0f ms)", t.c_str(), after, before, double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart));
    AcquireSRWLockExclusive(&g_sortLock); g_sortOrder = order; ReleaseSRWLockExclusive(&g_sortLock);
}
constexpr float kNudge = 15;                      // metres: the game moves a waypoint on a shop a little by itself, that is no other route
void useShortest(const std::vector<Marker>& rows) {      // the map's part, once there is an answer
    AcquireSRWLockExclusive(&g_sortLock); std::vector<int> order; std::vector<Marker> asked; if (!g_sortOrder.empty()) { order.swap(g_sortOrder); asked = g_sortRows; g_sortAsked = 0; } ReleaseSRWLockExclusive(&g_sortLock);
    if (order.empty() || order.size() != rows.size() || asked.size() != rows.size()) return;
    bool same = true; std::vector<Marker> v; for (size_t i = 0; i < rows.size(); i++) { if (rows[i].handle != asked[i].handle || std::hypot(rows[i].x - asked[i].x, rows[i].y - asked[i].y) > kNudge) return; v.push_back(rows[order[i] - 1]); same &= order[i] == int(i) + 1; }
    if (!same && !setOrder(rows, v)) return;
    AcquireSRWLockExclusive(&g_sortLock); g_sortSaid = GetTickCount64(); g_sortBest = same; ReleaseSRWLockExclusive(&g_sortLock);
}

#include "fit.h"
#include "suggest.h"
std::string farText(float d) { char t[24]; if (d < 995) snprintf(t, sizeof t, "%d m", int(d / 10 + 0.5f) * 10); else snprintf(t, sizeof t, "%.1f km", d / 1000); return t; }
DWORD WINAPI listThread(void*) {
    HINSTANCE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&listThread), &self);
    WNDCLASSW c{}; c.lpfnWndProc = DefWindowProcW; c.hInstance = self; c.lpszClassName = L"GpsToolsList"; RegisterClassW(&c);
    HWND w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, self, nullptr);
    if (!w) return 0;
    HDC dc = CreateCompatibleDC(nullptr); HBITMAP bitmap = nullptr; uint32_t* bits = nullptr; int bw = 0, bh = 0; bool visible = false; std::string last;
    while (!g_listStop) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        AcquireSRWLockShared(&g_listLock); MapList l = g_list; ReleaseSRWLockShared(&g_listLock);
        HWND game; const bool front = gameInFront(game), show = l.shown && GetTickCount64() - l.shown < (front ? 250 : 1000) && (front || gameWindowSeen(l.window)); if (!front) { game = l.window; l.mouse = {-30000, -30000}; }      // the pointer is another program's
        if (!show) { if (visible) ShowWindow(w, SW_HIDE); visible = false; last.clear(); Sleep(30); continue; }
        const RECT r = listRect(l); const int width = r.right - r.left, height = r.bottom - r.top; if (width < 50 || height < 20) { Sleep(30); continue; }
        auto put = [&](int tall, const std::string& key, auto paint) {      // draws it anew when something changed
            if (key == last) return true;
            if (!bitmap || bw != width || bh != tall) {
                BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -tall, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* out = nullptr;
                HBITMAP fresh = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &out, nullptr, 0); if (!fresh) return false;
                SelectObject(dc, fresh); if (bitmap) DeleteObject(bitmap);
                bitmap = fresh; bits = static_cast<uint32_t*>(out); bw = width; bh = tall;
            }
            paint(); POINT to{r.left, r.top}, zero{0, 0}; SIZE size{width, tall}; BLENDFUNCTION f{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(w, nullptr, &to, &size, dc, &zero, 0, &f, ULW_ALPHA); last = key; return true;
        };
        if (l.guide >= 0) {
            GuidePicture g; g.scale = listScale(l); bool no; const int on = listAt(l, no); auto lit = [&](int b) { return on != b ? 0 : l.pressed == b ? 2 : l.down ? 0 : 1; }; g.next = lit(kOnNext); g.prev = lit(kOnPrev);
            GuideInfo& i = g.is; i.step = l.guide; i.pad = g_padUi.focus; i.ps = g_padPs; AcquireSRWLockShared(&g_cfgLock); const int key = driveKeyOf(g_cfg), stop = g_cfg.stopKey, both = g_cfg.padDrive, win = g_cfg.padMap; i.hold = g_cfg.holdKey; i.style = g_cfg.driveHow; ReleaseSRWLockShared(&g_cfgLock);
            if (stop) i.stop = keyName(stop); if (win > 0) i.window = padFirstName(win - 1, i.ps); if (key) i.drive = keyName(key); if (both > 0) { i.first = padFirstName((both - 1) / 4, i.ps); i.second = padWithName((both - 1) % 4, i.ps); }
            if (!i.pad && PtInRect(&r, l.mouse)) { g.px = l.mouse.x - r.left; g.py = l.mouse.y - r.top; }
            std::string key_ = "guide"; for (int v : {int(r.left), int(r.top), width, height, i.step, i.style, int(i.pad), int(i.ps), int(i.hold), g.next, g.prev, g.px, g.py}) key_ += "," + std::to_string(v);
            if (!put(height, key_ + i.stop + "|" + i.drive + "|" + i.first + "|" + i.second + "|" + i.window, [&] { paintGuide(dc, bits, width, height, g); })) { Sleep(100); continue; }
            placeOverGame(w, game, front); visible = true; Sleep(front ? 12 : 30); continue;
        }
        ListPicture p; p.scale = listScale(l); p.dragging = l.drag >= 0; const int target = p.dragging ? listRow(l) : -1; bool cross; const int spot = listAt(l, cross);
        const bool inside = PtInRect(&r, l.mouse); p.grip = l.sizing ? 2 : !l.down && spot == kOnGrip; p.title = l.moving ? 2 : !l.down && spot == kOnTitle && !shutAt(l); p.shut = !openList() ? 0 : !shutAt(l) ? 1 : l.shut ? 3 : l.down ? 1 : 2; p.marked = p.dragging ? target : l.cross >= 0 ? l.cross : l.setting >= 0 && spot == l.setting ? spot : !l.down && spot >= 0 ? spot : -1;
        if ((l.view == kViewSaved && p.marked >= int(l.routes.size())) || (l.view == kViewFind && p.marked >= int(l.found.size())) || (l.view != kViewRoute && l.down && l.row >= 0)) p.marked = l.row;
        p.cross = cross && spot == p.marked; p.pen = !p.cross && p.marked >= 0 && spot == p.marked && penAt(l); p.undo = l.canUndo; p.undoing = spot != kOnUndo ? 0 : l.pressed == spot ? 2 : !l.down; p.drive = l.here; p.drives = g_drive; p.driving = spot != kOnDrive ? 0 : l.pressed == spot ? 2 : !l.down; p.total = l.total; p.button = spot != kOnButton ? 0 : l.pressed == spot ? 2 : !l.down; p.tab = onTab(spot) && (!l.down || l.pressed == spot) ? spot - kOnTab : -1;
        p.section = ideaRows(l) >= 0; p.open = ideasShown(l); p.ideas = l.ideas; p.idea = spot > kOnIdeas || p.dragging || (l.down && l.pressed != spot) ? -1 : spot == kOnIdeas ? -2 : kOnIdeas - 1 - spot;
        p.view = l.view; p.saved = !l.own ? "Saved" : "Saved (" + std::to_string(l.own) + ")";
        p.say = !hasButton(l) ? "" : l.view == kViewSettings ? l.restoreAt && GetTickCount64() - l.restoreAt < 4000 ? "Sure? Click again" : "Restore defaults" : l.view == kViewRoute || l.view == kViewFind ? l.rows.size() > 1 ? sortText() : "" : l.toldAt && GetTickCount64() - l.toldAt < 2500 ? l.told : "Save this route";
        if ((l.view == kViewRoute || l.view == kViewFind) && !l.rows.empty()) { p.clear = l.rows.size() > 1 && l.clearAt && GetTickCount64() - l.clearAt < 4000 ? "Sure? Click again" : "Clear route"; p.clearing = spot != kOnClear ? 0 : l.pressed == spot ? 2 : !l.down; }
        if (l.view == kViewSettings) { p.clear = "Show tutorial"; p.clearing = spot != kOnGuide ? 0 : l.pressed == spot ? 2 : !l.down; }
        if ((l.view == kViewRoute || l.view == kViewFind) && l.backs) { p.back = "Round trip"; p.backing = spot != kOnBack ? 0 : l.pressed == spot ? 2 : !l.down; }
        // The game draws no route line for somebody on foot, and nobody knows that: it looked as if the mod did not work (2026-12-29)
        if (l.view == kViewRoute && !l.rows.empty()) { AcquireSRWLockShared(&g_playerLock); const bool foot = g_player.n && !g_player.vehicle; ReleaseSRWLockShared(&g_playerLock); if (foot) p.hint = "Get in a vehicle to see the route"; }
        if (inside && !g_padUi.focus) { p.px = l.mouse.x - r.left; p.py = l.mouse.y - r.top; }
        std::string key = std::to_string(r.left) + "," + std::to_string(r.top) + "," + std::to_string(p.marked) + "," + std::to_string(p.px) + "," + std::to_string(p.py) + "," + std::to_string(p.dragging) + std::to_string(p.title) + std::to_string(p.grip) + std::to_string(p.cross) + std::to_string(p.button) + std::to_string(p.tab) + std::to_string(p.view) + std::to_string(p.clearing) + std::to_string(p.pen) + std::to_string(p.undo) + std::to_string(p.undoing) + std::to_string(p.drive) + std::to_string(p.drives) + std::to_string(p.driving) + std::to_string(p.backing) + std::to_string(p.idea) + std::to_string(p.section) + std::to_string(p.open) + p.back + p.total + p.say + p.clear + p.saved + p.hint;
        if (p.section) for (const ListRow& q : p.ideas) key += "|" + q.name + q.far_;
        if (l.view == kViewSettings) {
            AcquireSRWLockShared(&g_cfgLock); const Config c = g_cfg; ReleaseSRWLockShared(&g_cfgLock); const bool pick = g_pickInList != 0; const int key_ = g_pickWhich == kPickStop ? kSetStopKey : g_pickWhich == kPickDrive ? kSetDriveKey : kSetSwitchKey;
            const std::vector<int> ids = settingRows(l.open); for (int i : ids) if (i >= kGroupRow) p.rows.push_back({kSettingGroups[i - kGroupRow].name, "", 0, false, 'h', (l.open >> (i - kGroupRow) & 1) != 0}); else p.rows.push_back({kSettingRows[i].name, pick && i == key_ ? "press a key" : settingText(i, c), 0, false, kSettingRows[i].kind, settingOn(i, c)});
            if (pick) { p.marked = int(std::find(ids.begin(), ids.end(), key_) - ids.begin()); AcquireSRWLockShared(&g_pickLock); p.help = g_pickText; ReleaseSRWLockShared(&g_pickLock); if (!p.help.empty()) p.help[0] = char(toupper(p.help[0])); }
            else if (p.marked >= 0 && p.marked < int(ids.size())) { const int i = ids[p.marked]; p.help = i >= kGroupRow ? kSettingGroups[i - kGroupRow].help : kSettingRows[i].help; if (p.rows[p.marked].kind == 'n' || p.rows[p.marked].kind == 'c') p.arrow = arrowAt(l); }
            key += p.help + std::to_string(p.arrow); for (const ListRow& q : p.rows) key += "|" + q.name + q.far_ + (q.on ? "+" : "-");
        } else if (l.view == kViewFind) {         // the kinds, and under the pointer the name of the place it would be
            p.adds = l.adds; p.along = l.along && l.adds; p.looking = spot == kOnNear ? 1 : spot == kOnAlong ? 2 : 0; for (const FindRow& f : l.found) { ListRow q; q.name = int(p.rows.size()) == p.marked && !f.place.empty() ? f.place : kPlaceKinds[f.kind].name; q.look = f.look; q.colour = f.look.back; q.on = f.none; q.far_ = f.away ? "not close" : f.none ? "in route" : p.along ? f.extra >= 0 ? extraText(f.extra) : farText(f.far_) + " off" : !l.known ? "" : farText(f.far_); p.rows.push_back(q); }
            p.more = p.marked >= 0 && p.marked < int(l.found.size()) && l.found[p.marked].kind == l.foundLast && !l.found[p.marked].none; if (p.rows.empty()) p.rows.push_back({l.off ? "GPS Tools is switched off" : "Nothing discovered yet", "", 0, false});
            key += std::to_string(p.adds) + std::to_string(p.more) + std::to_string(p.along) + std::to_string(p.looking); for (const ListRow& q : p.rows) key += "|" + q.name + q.far_ + std::to_string(q.look.sprite);
        } else if (l.view == kViewSaved) { p.rows = l.routes; if (p.rows.empty()) p.rows.push_back({l.off ? "GPS Tools is switched off" : l.here ? "Nothing saved yet" : "No saved routes", "", 0, false}); if (l.ask >= 0 && l.ask < int(p.rows.size()) && GetTickCount64() - l.askAt < 4000) p.rows[l.ask].name = "Delete? Click the X again"; if (l.naming >= 0 && l.naming < int(l.routes.size()) && l.naming != l.ask) { p.rows[l.naming].name = "Close the map to type a name"; } if (l.typing >= 0 && l.typing < int(l.routes.size())) { p.typing = l.typing; p.fresh = l.typedFresh; p.rows[p.typing].name = l.typed; p.caret = GetTickCount64() / 500 % 2 == 0; } key += "t" + std::to_string(p.typing) + std::to_string(p.fresh) + std::to_string(p.caret); for (const ListRow& q : p.rows) key += "|" + q.name + q.far_; }
        else for (const Marker& k : movedRow(l.rows, l.drag, target)) {
            ListRow q; const std::string place = nameOf(k.x, k.y, k.poi); q.name = place.empty() ? k.handle ? "Stop " + std::to_string(k.n) : "End" : (k.handle ? std::to_string(k.n) + ". " : "") + place; q.ring = k.poi; const uint32_t tint = tintOf(k.handle, k.n); q.colour = tint ? tint & 0xFFFFFF : 0xCDE822; if (k.poi) q.look = lookOf(k.handle);
            if (l.known) q.far_ = farText(std::hypot(k.x - l.me[0], k.y - l.me[1]));
            key += "|" + q.name + q.far_ + (q.ring ? "o" : ".") + std::to_string(q.colour) + "," + std::to_string(q.look.sprite) + "," + std::to_string(q.look.paint) + "," + std::to_string(q.look.back); p.rows.push_back(q);
        }
        p.focus = g_padUi.focus; p.line = padLine(l, p.marked, p.cross, l.view == kViewSettings && p.marked >= 0 && p.marked < int(p.rows.size()) ? p.rows[p.marked].kind : 0); p.sign = padSign(l); key += "~" + std::to_string(p.focus) + p.line + p.sign; const int tall = height + int(((p.line.empty() ? 0 : kPadLine) + (p.sign.empty() ? 0 : kPadSign)) * p.scale);
        if (!put(tall, key, [&] { paintList(dc, bits, width, tall, p); })) { Sleep(100); continue; }
        placeOverGame(w, game, front); visible = true;
        Sleep(front ? 12 : 30);
    }
    DestroyWindow(w); DeleteDC(dc); if (bitmap) DeleteObject(bitmap); UnregisterClassW(c.lpszClassName, self); return 0;
}

// Round trip: where the player is now becomes the end, after everything that is in the route. Undo takes it back.
constexpr float kBackNear = 100;                  // the route ends here already
void roundTrip(const std::vector<Marker>& here, const float me[3]) {
    SavedRoute r; for (const Marker& m : here) r.places.push_back({m.x, m.y, m.z, m.poi});
    float to[3] = {me[0], me[1], me[2]}; roadBeside(me, to); r.places.push_back({to[0], to[1], to[2], false}); loadRoute(r, "the way back added");
}

// Once per frame of the open map. True: the press on the map was meant for the list.
bool listFrame() {
    AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.mapList, off = !g_cfg.enabled; const bool tutorial = g_cfg.tutorial; const float atX = g_cfg.mapListX, atY = g_cfg.mapListY, size = g_cfg.mapListSize / 100; ReleaseSRWLockShared(&g_cfgLock);
    std::vector<Marker> rows; if (!off) rows = stopsNow(); float end[3]; HWND w; RECT c{}; POINT o{0, 0};
    const bool usable = on && g_stopsWork && !missionOff(), there = usable && !off && waypointAt(end); if (usable) readRoutes();
    static HWND window; const bool front = gameInFront(w); if (front) window = w; else w = gameWindowSeen(window) ? window : nullptr;      // without the focus the list stays, but nothing in it is clicked
    const bool stops = !rows.empty() || there, show = usable && (!stops || there) && w && GetClientRect(w, &c) && ClientToScreen(w, &o) && c.bottom >= 400;
    std::vector<Marker> here = rows; if (show && there) here.push_back({0, end[0], end[1], waypointPoi() != 0, end[2], 0});      // what can be saved, also a waypoint alone
    if (show) OffsetRect(&c, o.x, o.y);
    if (show && stops) { const uint32_t icon = waypointPoi(); for (const Marker& m : rows) findName(m.x, m.y, m.poi ? m.handle : 0); findName(end[0], end[1], icon); rows.push_back({0, end[0], end[1], icon != 0, end[2], 0}); }
    std::vector<ListRow> routes; if (!off) for (const SavedRoute& r : g_routes) if (routes.size() < kMostRoutes) { const size_t n = r.places.size() - 1; routes.push_back({r.name, n ? std::to_string(n) + (n == 1 ? " stop" : " stops") : "no stops", 0, false}); }
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    static uint64_t frame; const uint64_t now_ = GetTickCount64(); const bool opened = now_ - frame > 1000; frame = now_; if (show) { findFrame(here, opened); if (!findBusy() && !fitBusy()) undoFrame(here, opened); }
    std::vector<FindRow> found; AcquireSRWLockShared(&g_listLock); const bool finder = g_list.view == kViewFind, along = g_list.along && there && here.size() <= kMaxStops; ReleaseSRWLockShared(&g_listLock); const bool backs = there && me.n && here.size() <= kMaxStops && std::hypot(end[0] - me.pos[0], end[1] - me.pos[1]) > kBackNear; if (show && !off && finder && me.n) found = along ? alongRows(here, me.pos) : findRows(here, me.pos);
    std::string total; { float metres, seconds; bool more; if (show && stops && tripLeft(end, rows.size() - 1, me.n ? me.pos : nullptr, metres, seconds, more)) { total = tripText(metres, seconds, more); if (const size_t w = total.find("about "); total.size() > 19 && w != total.npos) total.erase(w, 6); } }      // beside the buttons there is no room for more
    int naming = -1; for (size_t i = 0; i < routes.size(); i++) if (nameWaits(g_routes[i])) naming = int(i);
    int typing = -1; std::string typed; bool fresh = false; const bool kept = typedFrame(); if (show && !off) for (size_t i = 0; i < routes.size(); i++) if (typing < 0 && typingNow(&g_routes[i], &typed, &fresh)) typing = int(i);
    static std::vector<Suggested> ideas; static bool sortNext; const size_t own = routes.size(); ideas.clear(); AcquireSRWLockShared(&g_listLock); const bool savedView = g_list.view == kViewSaved, routeView = g_list.view == kViewRoute; ReleaseSRWLockShared(&g_listLock); std::vector<ListRow> ideaRows_;
    if (show && !off && routeView && me.n) { readPlaces(); ideas = suggestedRoutes(g_find.all, me.pos); for (const Suggested& i : ideas) ideaRows_.push_back({i.route.name, std::to_string(i.route.places.size()) + (i.route.places.size() == 1 ? " place" : " places"), 0, false}); }
    const size_t away_ = routes.size(); if (show && !off && savedView) for (const HeatArea& a : avoidNow()) { const std::string name = findName(a.x, a.y, 0); routes.push_back({"Avoiding " + (name.empty() ? "a place" : name), "forget", 0, false, 's'}); }
    AcquireSRWLockExclusive(&g_listLock); if (!kept) { g_list.told = "Could not save the name"; g_list.toldAt = GetTickCount64(); } if (typing >= 0) g_list.view = kViewSaved; g_list.typing = typing; g_list.typed = typed; g_list.typedFresh = fresh; g_list.backs = backs; g_list.canUndo = show && !g_undo.past.empty(); g_list.total = total; g_list.naming = naming; if (found.size() != g_list.found.size()) g_list.row = g_list.view == kViewFind ? -1 : g_list.row; g_list.found = found; g_list.foundLast = g_find.last; g_list.adds = there && here.size() <= kMaxStops; if (rows.size() != g_list.rows.size()) { g_list.drag = g_list.cross = -1; g_list.clearAt = 0; }
    if (!g_list.moving && !g_list.sizing && !g_list.moved) { g_list.x = atX; g_list.y = atY; g_list.size = size; }
    if (show) { const uint64_t now = GetTickCount64(); if (now - g_list.seen > 1000) { const bool guide = tutorial && !off && !openList(); g_list.guide = guide ? 0 : -1; g_list.guideAt = guide ? now : 0; g_list.view = kViewRoute; g_list.ideasOpen = -1; g_list.hang = -1; g_list.restoreAt = g_list.clearAt = 0; } g_list.seen = now; g_list.off = off; if (routes.size() != g_list.routes.size()) g_list.ask = g_list.row = -1; if (ideaRows_.size() != g_list.ideas.size() && g_list.pressed < kOnIdeas) g_list.pressed = 0; g_list.ideas = ideaRows_; g_list.routes = routes; g_list.own = own; g_list.here = there; }      // an opened map begins with the route
    g_list.shown = show ? GetTickCount64() : 0; if (show) { g_list.rows = rows; g_list.game = c; g_list.window = w; g_list.known = me.n != 0; memcpy(g_list.me, me.pos, 8); }
    const bool known = show && tutorial && g_list.guideAt && (g_list.guide < 0 || GetTickCount64() - g_list.guideAt > 2000); ReleaseSRWLockExclusive(&g_listLock);      // it does not come back, also when the map is closed before the last step
    if (known) { change([](Config& c) { c.tutorial = false; }); say("GpsTools: the tutorial has been shown"); }
    if (show && !g_listThread) g_listThread = CreateThread(nullptr, 0, listThread, nullptr, 0, nullptr);
    padListFrame(); const bool hold = listMouse(); AcquireSRWLockExclusive(&g_listLock); const int from = g_list.from, to = g_list.to, look = g_list.look, gone = g_list.remove, load = g_list.load, erase = g_list.erase; const bool sort = g_list.sort, clear = g_list.clear, wayBack = g_list.back, save = g_list.save, undo = g_list.undo, restore = g_list.restore; const int set = g_list.change, by = g_list.by; g_list.change = -1; g_list.restore = false; if (g_pickInList && (!show || !front || g_list.view != kViewSettings)) stopPicking(); g_list.from = g_list.to = g_list.look = g_list.remove = g_list.load = g_list.erase = -1; const int idea = g_list.idea; g_list.idea = -1; const int find = g_list.find; const bool add = g_list.add; g_list.find = -1; const int rename = g_list.rename; g_list.rename = -1; g_list.back = g_list.sort = g_list.clear = g_list.save = g_list.undo = false;
    const bool keep = g_list.moved && !g_list.moving && !g_list.sizing; const float x = g_list.x, y = g_list.y, wide = std::round(g_list.size * 100); if (keep) g_list.moved = false; ReleaseSRWLockExclusive(&g_listLock);
    if (keep) change([&](Config& c) { c.mapListX = x; c.mapListY = y; c.mapListSize = wide; });          // saved once the map is closed
    if (show && (save || erase >= 0 || (load >= 0 && load < int(g_routes.size())))) {
        const char* told = ""; bool back = false; if (save) { if (there) findName(end[0], end[1], waypointPoi()); told = saveRoute(here); } else if (erase >= 0) deleteRoute(erase); else back = loadRoute(g_routes[load]);
        AcquireSRWLockExclusive(&g_listLock); if (save) { g_list.told = told; g_list.toldAt = GetTickCount64(); } if (back) g_list.view = kViewRoute; ReleaseSRWLockExclusive(&g_listLock); return hold;
    }
    if (show && load >= int(away_) && load < int(routes.size())) { avoidForget(load - away_); return hold; }
    if (show && idea >= 0 && idea < int(ideas.size())) {      // a suggested one
        const Suggested& i = ideas[idea]; if (loadRoute(i.route, ("suggested route \"" + i.route.name + "\" made").c_str())) { sortNext = i.sort; AcquireSRWLockExclusive(&g_listLock); g_list.ideasOpen = -1; ReleaseSRWLockExclusive(&g_listLock); }      // it closes, the route is what counts now
        return hold;
    }
    if (sortNext && show && stops && rows.size() > 1) { sortNext = false; undoJoin(); askShortest(rows); return hold; }
    if (show && rename >= 0 && rename < int(g_routes.size())) nameRoute(g_routes[rename]);
    if (show && find >= 0 && find < int(found.size())) { if (!found[find].none && !findBusy()) along ? findAlong(found[find].kind, here, me.pos) : findPlace(found[find].kind, add && there, here, me.pos); else if (found[find].none) lookAt(found[find].x, found[find].y); return hold; }
    if (show && wayBack && backs) { roundTrip(here, me.pos); return hold; }
    if (show && undo) { undoLast(here.size()); return hold; }
    if (show && restore) settingsBack(); else if (show && set >= 0 && by) stepSetting(set, by);
    if (show && g_pickInList) { g_pickInList = GetTickCount64(); pickKey([&](int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; }); }
    if (show && look >= 0 && look < int(rows.size())) lookAt(rows[look].x, rows[look].y);
    if (show && clear && there) { clearRoute(rows.size()); g_find.tried.clear(); g_find.last = -1; } else if (show && from >= 0) reorderStops(rows, from, to); else if (show && gone >= 0) removeRow(rows, gone); else if (show && sort) askShortest(rows); else if (show && stops) useShortest(rows);
    return hold;
}
void listEnd() { padGiveBack(); typeEnd(); g_listStop = true; if (HANDLE t = g_listThread.exchange(nullptr)) { WaitForSingleObject(t, 1000); CloseHandle(t); } }
