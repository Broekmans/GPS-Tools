// The settings in the window on the open map: the same ones as in the VISE menu, except the one that hides this window.
// Included by markers.h only. The map's update changes them, the window's thread only reads.
#pragma once

struct Setting { const char *name, *help; char kind; };      // kind: t on or off, c one of a few, n a number, k a key
#include "listgroups.h"
const Setting kSettingRows[kSettings] = {
    {"Use GPS Tools", "Off: the game's normal GPS route.", 't'},
    {"Route style", "Sets the four numbers below. Custom: you changed them yourself.", 'c'},
    {"Extra metres per corner", "How far to drive extra to avoid one corner. Higher gives fewer corners.", 'n'},
    {"Prefer highways", "How many extra corners one kilometre of highway is worth. Below 0: highways are avoided.", 'n'},
    {"Longest detour", "Never longer than this many times the game's own route.", 'n'},
    {"Longest vs straight line", "At most this many times the straight-line distance. Lower gives shorter routes.", 'n'},
    {"Hold a key to add a stop", "Off: every click on the map adds a stop. On: only with the stop key, or a long press.", 't'},
    {"Stop key", "The key to hold while you click on the map. Click here to change it.", 'k'},
    {"Switch key", "Switches between GPS Tools and the game's route. Click here to change it.", 'k'},
    {"Stop list on screen", "Your stops at the bottom right of the screen while you drive.", 'c'},
    {"All stops on the minimap", "Off: only the next stop.", 't'},
    {"Shortest route keeps the end", "Off: the Shortest route button may make any stop the end.", 't'},
    {"Route line in stop colours", "The line to each stop has the colour of its pin. Off: one colour.", 't'},
    {"Line in colours of the icons", "The line to a stop on an icon has the colour of that icon.", 't'},
    {"Route on the road", "How your route looks on the road ahead.", 'c'},
    {"Glow on the road", "Light around it in the colour of the line, best seen at night.", 'c'},
    {"Detour via map markers", "The route goes past your map markers first. Not used while it has stops.", 't'},
    {"Remove markers after use", "A marker of your route disappears once you have passed it.", 't'},
    {"Avoid red wanted areas", "The route goes round where the police look for you, during a chase and after it.", 't'},
    {"Stop markers while you play", "Your stops as pins on the screen, with the distance to the next one.", 't'},
    {"Stop marker size", "How big those pins and the distance are.", 'c'},
    {"Thickness on the map", "How thick your route line is on the open map. The minimap stays as it is.", 'c'},
    {"Dev mode", "On: writes what you do with the mod to vise.log, only on your PC. Off: nothing is written down.", 't'},
    {"Outline on the map", "A dark edge around your route line on the open map, so it stands out.", 'c'},
    {"Demo run", "Needs Dev mode. The mod shows and checks itself. Quick test skips waiting, Real drive does not, Empty roads drives fast without traffic.", 'c'},
    {"Use during missions", "For the route to a waypoint you set yourself. Off: the mod waits until the mission is over.", 't'},
    {"Change the mission's route", "The mission's own route gets your route style too. Needs the setting above.", 't'},
    {"Driving style", "Yeet: flat out, takes every gap and keeps going. It may bump into things. Fast: hurries, with more room to spare. Calm: the game's own driving.", 'c'},
    {"Minimap on foot", "Keeps the minimap on screen while you walk: only with a route, or always.", 'c'},
    {"Live choices", "Needs Dev mode. Shows what auto drive sees and picks while it drives: lanes, gaps and why. For Yeet and Fast.", 't'},
    {"Auto drive key", "Starts and stops auto drive while you drive. Click here to change it.", 'k'},
    {"Auto drive buttons", "On a controller, while you drive: hold the first, then the second with it.", 'c'},
    {"Map window button", "On a controller, on the open map: hold it to use this window, and again to go back.", 'c'}};
const char* const kListShort[] = {"Off", "Always", "After the map"};

bool settingOn(int i, const Config& c) {
    switch (i) { case kSetOn: return c.enabled; case kSetHold: return c.holdKey; case kSetMini: return c.minimapStops; case kSetKeepEnd: return c.keepEnd;
        case kSetLine: return c.lineColours; case kSetTint: return c.iconColours; case kSetMarkers: return c.markers; case kSetTidy: return c.tidy; case kSetHeat: return c.heat; case kSetInView: return c.inView; case kSetDev: return c.dev; case kSetLive: return c.live; case kSetMissions: return c.missions; case kSetMissionRoute: return c.missionRoute; }
    return false;
}
std::string settingText(int i, const Config& c) {
    char t[32] = ""; switch (i) { case kSetStyle: return kStyleNames[styleOf(c)]; case kSetList: return kListShort[c.stopList]; case kSetArrows: return kRoadNames[c.arrows]; case kSetGlow: return kGlowNames[c.glow]; case kSetPins: return kPinNames[c.pins]; case kSetFootMap: return kFootNames[c.footMap]; case kSetDemo: return kDemoNames[c.demo]; case kSetDrive: return kDriveNames[c.driveHow]; case kSetWidth: return kWidthNames[c.mapLine]; case kSetOutline: return kOutlineNames[c.outline]; case kSetStopKey: return keyName(c.stopKey); case kSetSwitchKey: return keyName(c.switchKey); case kSetDriveKey: return keyName(c.driveKey); case kSetPadDrive: return padDriveName(c.padDrive, g_padPs); case kSetPadMap: return padMapName(c.padMap, g_padPs);
        case kSetCorner: snprintf(t, sizeof t, "%.0f m", c.cornerMetres); break; case kSetHighway: snprintf(t, sizeof t, "%g", c.highway); break;
        case kSetDetour: snprintf(t, sizeof t, "%g x", c.maxDetour); break; case kSetStraight: snprintf(t, sizeof t, "%g x", c.maxStraight); }
    return t;
}
std::atomic<uint64_t> g_mapRedraw{0};             // a setting for the route was changed on the open map: mapTick draws it again
std::atomic<int> g_mapDrawn{-1};                   // whether the mod was on when that was done: closing the map needs no second time
void routeChanged() { const uint64_t now = GetTickCount64(); g_mapRedraw = now; g_restyled = now; }      // the second for when the map closes before that
float stepped(float v, float step, float by, float low, float high) { v = (std::round(v / step) + by) * step; return v < low ? low : v > high ? high : v; }
void stepSetting(int i, int by) {                 // by: -1 or 1; a switch only goes over
    const Config c = [] { AcquireSRWLockShared(&g_cfgLock); const Config now = g_cfg; ReleaseSRWLockShared(&g_cfgLock); return now; }();
    if (i == kSetStyle) { const int now = styleOf(c); onStyle(nullptr, now == kCustom ? by > 0 ? 0 : kCustom - 1 : (now + by + kCustom) % kCustom); g_styleShown = -1; }      // -1: the menu has to follow
    else if (i == kSetStopKey || i == kSetSwitchKey || i == kSetDriveKey) { g_pickInList = GetTickCount64(); (i == kSetStopKey ? onPickStopKey : i == kSetDriveKey ? onPickDriveKey : onPickKey)(nullptr); return; }
    else change([&](Config& n) {
        switch (i) { case kSetOn: n.enabled = !n.enabled; break; case kSetHold: n.holdKey = !n.holdKey; break; case kSetMini: n.minimapStops = !n.minimapStops; break; case kSetKeepEnd: n.keepEnd = !n.keepEnd; break;
            case kSetLine: n.lineColours = !n.lineColours; break; case kSetTint: n.iconColours = !n.iconColours; break; case kSetArrows: n.arrows = (n.arrows + by + 5) % 5; break; case kSetGlow: n.glow = (n.glow + by + 4) % 4; break; case kSetPins: n.pins = (n.pins + by + 3) % 3; break; case kSetWidth: n.mapLine = (n.mapLine + by + 4) % 4; break; case kSetMarkers: n.markers = !n.markers; break; case kSetTidy: n.tidy = !n.tidy; break; case kSetHeat: n.heat = !n.heat; break; case kSetInView: n.inView = !n.inView; break; case kSetDev: n.dev = !n.dev; break; case kSetLive: n.live = !n.live; break; case kSetMissions: n.missions = !n.missions; break; case kSetMissionRoute: n.missionRoute = !n.missionRoute; break; case kSetDemo: n.demo = (n.demo + by + 4) % 4; break; case kSetDrive: n.driveHow = (n.driveHow + by + 3) % 3; break; case kSetFootMap: n.footMap = (n.footMap + by + 3) % 3; break; case kSetPadDrive: n.padDrive = (n.padDrive + by + kPadDrives) % kPadDrives; break; case kSetPadMap: n.padMap = (n.padMap + by + kPadMaps) % kPadMaps; break; case kSetOutline: n.outline = (n.outline + by + 4) % 4; break;
            case kSetList: n.stopList = (n.stopList + by + 3) % 3; break; case kSetCorner: n.cornerMetres = stepped(n.cornerMetres, 250, by, 0, 5000); break; case kSetHighway: n.highway = stepped(n.highway, 0.5f, by, -5, 5); break;
            case kSetDetour: n.maxDetour = stepped(n.maxDetour, 0.25f, by, 1, 5); break; case kSetStraight: n.maxStraight = stepped(n.maxStraight, 0.1f, by, 1, 4); }
        g_showInMenu = true;
    });
    if (i <= kSetStraight || i == kSetMarkers || i == kSetHeat || i == kSetMissions) routeChanged();
}
void settingsBack() {                             // the window stays where it is
    AcquireSRWLockShared(&g_cfgLock); const float x = g_cfg.mapListX, y = g_cfg.mapListY, size = g_cfg.mapListSize; ReleaseSRWLockShared(&g_cfgLock);
    onDefaults(nullptr); change([&](Config& c) { c.mapListX = x; c.mapListY = y; c.mapListSize = size; }); routeChanged(); say("GpsTools: settings back to their defaults");
}
