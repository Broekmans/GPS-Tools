// The settings in the window on the open map, and the categories they are in. No game in here: the tests use it too.
#pragma once
#include <vector>
enum { kSetOn, kSetStyle, kSetCorner, kSetHighway, kSetDetour, kSetStraight, kSetHold, kSetStopKey, kSetSwitchKey, kSetList, kSetMini, kSetKeepEnd, kSetLine, kSetTint, kSetArrows, kSetGlow, kSetMarkers, kSetTidy, kSetHeat, kSetInView, kSetPins, kSetWidth, kSetDev, kSetOutline, kSettings };
struct SettingGroup { const char *name, *help; std::vector<int> has; };
inline const std::vector<int> kSettingsFirst = {kSetOn, kSetSwitchKey};      // above the categories, always there
inline const std::vector<SettingGroup> kSettingGroups = {
    {"Route choice", "How your route is chosen: corners, highways, detours.", {kSetStyle, kSetCorner, kSetHighway, kSetDetour, kSetStraight, kSetHeat}},
    {"Adding stops", "How a click on the map adds a stop, and the Shortest route button.", {kSetHold, kSetStopKey, kSetKeepEnd}},
    {"Line and road", "Colours of the route line, and how it looks on the road.", {kSetLine, kSetTint, kSetWidth, kSetOutline, kSetArrows, kSetGlow}},
    {"Stops on screen", "The list, the pins and the minimap while you play.", {kSetList, kSetInView, kSetPins, kSetMini}},
    {"Map markers", "What the route does with the markers you placed on the map.", {kSetMarkers, kSetTidy}},
    {"Finding faults", "What the mod writes down about what you do. Normally nothing.", {kSetDev}}};
constexpr int kGroupRow = 100;                    // a row of the window: a setting, or this + a category
inline std::vector<int> settingRows(unsigned open) {      // open: a bit for each category
    std::vector<int> v = kSettingsFirst;
    for (size_t g = 0; g < kSettingGroups.size(); g++) { v.push_back(kGroupRow + int(g)); if (open >> g & 1) v.insert(v.end(), kSettingGroups[g].has.begin(), kSettingGroups[g].has.end()); }
    return v;
}
