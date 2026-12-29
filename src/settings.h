// Settings: GpsTools.ini, and the page in the VISE menu (Insert > Extensions & Custom Menus).
// Included by plugin.cpp only. The search thread reads settings, the menu changes them from its own
// thread, and the tick does the slow work: saving the file and telling the menu about new values.
#pragma once
#include "testbuild.h"

// The buttons of a controller that can be chosen. PadDrive: 0 none, else 1 + 4 * the one that is held first + the one with it; PadMap: 0 none, else 1 + the one that is held.
constexpr int kPadDrives = 13, kPadMaps = 4;
constexpr int kPadFirst[3] = {7, 8, 4};           // SDL's numbers: the left stick pressed in, the right one, View. The others are 0 to 3
std::atomic<bool> g_padPs{false};                 // the last controller was a PlayStation one
inline const char* padFirstName(int i, bool ps) { static const char* const n[2][3] = {{"LS", "RS", "View"}, {"L3", "R3", "Create"}}; return n[ps][i]; }
inline const char* padWithName(int i, bool ps) { static const char* const n[2][4] = {{"A", "B", "X", "Y"}, {"Cross", "Circle", "Square", "Triangle"}}; return n[ps][i]; }
inline std::string padDriveName(int v, bool ps) { return v < 1 || v >= kPadDrives ? "Off" : std::string(padFirstName((v - 1) / 4, ps)) + " + " + padWithName((v - 1) % 4, ps); }
inline std::string padMapName(int v, bool ps) { return v < 1 || v >= kPadMaps ? "Off" : std::string("Hold ") + padFirstName(v - 1, ps); }

struct Config { bool enabled = true, dump = false, trips = false, markers = false, tidy = true, holdKey = false, minimapStops = true, mapList = true, lineColours = true, iconColours = true, inView = true, heat = true, keepEnd = false, dev = false, live = false, tutorial = true, missions = false, missionRoute = false; bool randomDrives = false; int randomCar = 0, randomLength = 1, randomTraffic = 1; int footMap = 0; unsigned tryOn = 0, tryOff = 0; int trySpeed = 0, tryPush = 0, tryStops = 0; float tryRoute[8][3] = {}; int driveHow = 2, demo = 0, switchKey = VK_F11, stopKey = 'T', driveKey = 'B', padDrive = 1, padMap = 1, stopList = 1, arrows = 1, glow = 3, pins = 0, mapLine = 2, outline = 3; float mapListX = 13.5f, mapListY = 54.3f, mapListSize = 102, cornerMetres = 1250, highway = 2, maxDetour = 2.5f, maxStraight = 1.6f; };
std::atomic<bool> g_inMissions{false}, g_missionRoute{false};      // the same as in g_cfg, for where that is asked very often
std::atomic<bool> g_rough{false};                 // the driving style Yeet
void inUse(const Config& c) { g_dev = c.dev; g_rough = c.driveHow == 2; g_inMissions = c.missions; g_missionRoute = c.missionRoute; }
SRWLOCK g_cfgLock = SRWLOCK_INIT;                 // guards the next five
Config g_cfg;
SRWLOCK g_fileLock = SRWLOCK_INIT;               // the ini itself and g_cfgTime; taken before g_cfgLock, never after
FILETIME g_cfgTime;
bool g_unsaved, g_showInMenu;                     // changed in the menu / changed elsewhere, menu is behind
uint64_t g_changedAt;

std::wstring iniPath(const wchar_t* extra = L"") { return std::wstring(g_dir) + L"GpsTools.ini" + extra; }
void sane(Config& c) {
    if (!(c.cornerMetres >= 0 && c.cornerMetres <= 50000)) c.cornerMetres = Config().cornerMetres;
    if (!(c.highway >= -5 && c.highway <= 20)) c.highway = Config().highway;
    if (!(c.maxDetour >= 1 && c.maxDetour <= 100)) c.maxDetour = Config().maxDetour;
    if (!(c.maxStraight >= 1 && c.maxStraight <= 100)) c.maxStraight = Config().maxStraight;
}

Config currentConfig() {                          // re-reads the file whenever somebody saved it
    AcquireSRWLockExclusive(&g_fileLock);         // g_cfgLock only for a moment: the drawing threads want it too
    AcquireSRWLockShared(&g_cfgLock); const bool unsaved = g_unsaved; ReleaseSRWLockShared(&g_cfgLock);
    WIN32_FILE_ATTRIBUTE_DATA fa; FILE* f = nullptr;
    if (!unsaved && GetFileAttributesExW(iniPath().c_str(), GetFileExInfoStandard, &fa) && CompareFileTime(&fa.ftLastWriteTime, &g_cfgTime))
        f = _wfopen(iniPath().c_str(), L"rb");    // fails while it is being saved: next time then
    if (f) {
        g_cfgTime = fa.ftLastWriteTime;
        Config c; char line[256];
        while (fgets(line, sizeof line, f)) {
            char key[32]; float v;
            if (sscanf(line, " %31[A-Za-z] = %f", key, &v) != 2) continue;   // comments start with ;
            if (!_stricmp(key, "Enabled")) c.enabled = v != 0;
            else if (!_stricmp(key, "DumpGraph")) c.dump = v != 0;
            else if (!_stricmp(key, "LogTrips")) c.trips = v != 0;
            else if (!_stricmp(key, "DetourMarkers")) c.markers = v != 0;
            else if (!_stricmp(key, "HoldStopKey")) c.holdKey = v != 0;
            else if (!_stricmp(key, "StopKey")) c.stopKey = v >= 0 && v < 255 ? int(v) : 0;
            else if (!_stricmp(key, "StopList")) c.stopList = v >= 0 && v <= 2 ? int(v) : 1;
            else if (!_stricmp(key, "MinimapStops")) c.minimapStops = v != 0;
            else if (!_stricmp(key, "MapList")) c.mapList = v != 0;
            else if (!_stricmp(key, "LineColours")) c.lineColours = v != 0;
            else if (!_stricmp(key, "IconColours")) c.iconColours = v != 0;
            else if (!_stricmp(key, "RoadArrows")) c.arrows = v >= 0 && v <= 4 ? int(v) : 1;
            else if (!_stricmp(key, "RoadGlow")) c.glow = v >= 0 && v <= 3 ? int(v) : 1;
            else if (!_stricmp(key, "MapListSize")) c.mapListSize = v >= 70 && v <= 145 ? v : 100;
            else if (!_stricmp(key, "MissionUse")) c.missions = v != 0;
            else if (!_stricmp(key, "MissionRoute")) c.missionRoute = v != 0;
            else if (!_stricmp(key, "AutoDriveStyle")) c.driveHow = v >= 0 && v <= 2 ? int(v) : 2;
#ifdef GPS_TEST
            else if (!_stricmp(key, "TryOn")) c.tryOn = unsigned(strtoul(strchr(line, '=') + 1, nullptr, 16));      // Dev mode only and with TrySpeed, not in the file that comes with the mod: another way of driving fast, to try while driving
            else if (!_stricmp(key, "TryOff")) c.tryOff = unsigned(strtoul(strchr(line, '=') + 1, nullptr, 16));
            else if (!_stricmp(key, "TryRoute")) {      // the same: the demo drives these places, "x,y,z;x,y,z", up to eight, the height may be left out
                c.tryStops = 0; const char* s = strchr(line, '=') + 1; float x, y, z; int k; while (c.tryStops < 8 && (k = sscanf(s, "%f,%f,%f", &x, &y, &z)) >= 2) { float* to = c.tryRoute[c.tryStops++]; to[0] = x; to[1] = y; to[2] = k == 3 ? z : 5; if (!(s = strchr(s, ';'))) break; s++; }
            }
            else if (!_stricmp(key, "TryPush")) c.tryPush = v >= 0 && v <= 100 ? int(v) : 0;      // the same: how aggressive the driver is, in hundredths
            else if (!_stricmp(key, "TrySpeed")) c.trySpeed = v >= 0 && v <= 90 ? int(v) : 0;
#endif
            else if (!_stricmp(key, "LiveChoices")) c.live = v != 0;
            else if (!_stricmp(key, "FootMinimap")) c.footMap = v >= 0 && v <= 2 ? int(v) : 0;
            else if (!_stricmp(key, "DevMode")) c.dev = v != 0;
#ifdef GPS_TEST
            else if (!_stricmp(key, "RandomDrives")) c.randomDrives = v != 0;      // Dev mode only: one test drive after another
            else if (!_stricmp(key, "RandomCar")) c.randomCar = v >= 0 && v <= 6 ? int(v) : 0;
            else if (!_stricmp(key, "RandomLength")) c.randomLength = v >= 0 && v <= 2 ? int(v) : 1;
            else if (!_stricmp(key, "RandomTraffic")) c.randomTraffic = v != 0;
            else if (!_stricmp(key, "DemoRun")) c.demo = v >= 0 && v <= 3 ? int(v) : 0;
#endif
            else if (!_stricmp(key, "MapLineOutline")) c.outline = v >= 0 && v <= 3 ? int(v) : 3;
            else if (!_stricmp(key, "MapLineWidth")) c.mapLine = v >= 0 && v <= 3 ? int(v) : 0;
            else if (!_stricmp(key, "MarkerSize")) c.pins = v >= 0 && v <= 2 ? int(v) : 0;
            else if (!_stricmp(key, "MarkersInView")) c.inView = v != 0;
            else if (!_stricmp(key, "AvoidWantedAreas")) c.heat = v != 0;
            else if (!_stricmp(key, "ShortestKeepsEnd")) c.keepEnd = v != 0;
            else if (!_stricmp(key, "MapListX")) c.mapListX = v >= 0 && v <= 100 ? v : -1;
            else if (!_stricmp(key, "MapListY")) c.mapListY = v >= 0 && v <= 100 ? v : -1;
            else if (!_stricmp(key, "RemoveMarkers")) c.tidy = v != 0;
            else if (!_stricmp(key, "SwitchKey")) c.switchKey = v >= 0 && v < 255 ? int(v) : 0;
            else if (!_stricmp(key, "DriveKey")) c.driveKey = v >= 0 && v < 255 ? int(v) : 0;
            else if (!_stricmp(key, "PadDrive")) c.padDrive = v >= 0 && v < kPadDrives ? int(v) : 1;
            else if (!_stricmp(key, "Tutorial")) c.tutorial = v != 0;
            else if (!_stricmp(key, "PadMap")) c.padMap = v >= 0 && v < kPadMaps ? int(v) : 1;
            else if (!_stricmp(key, "CornerMetres")) c.cornerMetres = v;        // CornerCost, up to 0.3.0, had the wrong unit
            else if (!_stricmp(key, "PreferHighways")) c.highway = v;
            else if (!_stricmp(key, "MaxDetour")) c.maxDetour = v;
            else if (!_stricmp(key, "MaxStraight")) c.maxStraight = v;
        }
        fclose(f); sane(c); AcquireSRWLockExclusive(&g_cfgLock); const bool use = !g_unsaved; if (use) { g_cfg = c; inUse(c); g_showInMenu = true; } ReleaseSRWLockExclusive(&g_cfgLock);      // a change made meanwhile wins
        if (use) say("GpsTools: settings read (Enabled=%d CornerMetres=%.0f PreferHighways=%.2f MaxDetour=%.2f MaxStraight=%.2f)", c.enabled, c.cornerMetres, c.highway, c.maxDetour, c.maxStraight);
    }
    ReleaseSRWLockExclusive(&g_fileLock);
    AcquireSRWLockShared(&g_cfgLock); const Config c = g_cfg; ReleaseSRWLockShared(&g_cfgLock); return c;
}

// Puts new values in the file's own lines, so comments and anything else in it stay.
bool saveConfig(const Config& c) {
    std::string in, out; char buf[512]; size_t n;
    if (FILE* f = _wfopen(iniPath().c_str(), L"rb")) { while ((n = fread(buf, 1, sizeof buf, f)) > 0) in.append(buf, n); fclose(f); }
    else if (GetFileAttributesW(iniPath().c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    struct { const char* key; char text[32]; bool done; } v[] = {{"Enabled", "", false}, {"CornerMetres", "", false}, {"PreferHighways", "", false}, {"MaxDetour", "", false}, {"MaxStraight", "", false}, {"SwitchKey", "", false}, {"DetourMarkers", "", false}, {"RemoveMarkers", "", false}, {"HoldStopKey", "", false}, {"StopKey", "", false}, {"StopList", "", false}, {"MinimapStops", "", false}, {"MapList", "", false}, {"MapListX", "", false}, {"MapListY", "", false}, {"LineColours", "", false}, {"ShortestKeepsEnd", "", false}, {"IconColours", "", false}, {"RoadArrows", "", false}, {"AvoidWantedAreas", "", false}, {"MarkersInView", "", false}, {"MapListSize", "", false}, {"RoadGlow", "", false}, {"MarkerSize", "", false}, {"MapLineWidth", "", false}, {"DevMode", "", false}, {"MapLineOutline", "", false}, {"DemoRun", "", false}, {"MissionUse", "", false}, {"MissionRoute", "", false}, {"AutoDriveStyle", "", false}, {"FootMinimap", "", false}, {"RandomDrives", "", false}, {"RandomCar", "", false}, {"RandomLength", "", false}, {"RandomTraffic", "", false}, {"LiveChoices", "", false}, {"DriveKey", "", false}, {"PadDrive", "", false}, {"PadMap", "", false}, {"Tutorial", "", false}};
    snprintf(v[0].text, 32, "%d", c.enabled); snprintf(v[1].text, 32, "%.0f", c.cornerMetres); snprintf(v[2].text, 32, "%g", c.highway);
    snprintf(v[3].text, 32, "%g", c.maxDetour); snprintf(v[4].text, 32, "%g", c.maxStraight); snprintf(v[5].text, 32, "%d", c.switchKey); snprintf(v[6].text, 32, "%d", c.markers); snprintf(v[7].text, 32, "%d", c.tidy); snprintf(v[8].text, 32, "%d", c.holdKey); snprintf(v[9].text, 32, "%d", c.stopKey); snprintf(v[10].text, 32, "%d", c.stopList); snprintf(v[11].text, 32, "%d", c.minimapStops); snprintf(v[12].text, 32, "%d", c.mapList); snprintf(v[13].text, 32, "%g", c.mapListX); snprintf(v[14].text, 32, "%g", c.mapListY); snprintf(v[15].text, 32, "%d", c.lineColours); snprintf(v[16].text, 32, "%d", c.keepEnd); snprintf(v[17].text, 32, "%d", c.iconColours); snprintf(v[18].text, 32, "%d", c.arrows); snprintf(v[19].text, 32, "%d", c.heat); snprintf(v[20].text, 32, "%d", c.inView); snprintf(v[21].text, 32, "%.0f", c.mapListSize); snprintf(v[22].text, 32, "%d", c.glow); snprintf(v[23].text, 32, "%d", c.pins); snprintf(v[24].text, 32, "%d", c.mapLine); snprintf(v[25].text, 32, "%d", c.dev);
    snprintf(v[26].text, 32, "%d", c.outline); snprintf(v[27].text, 32, "%d", c.demo); snprintf(v[28].text, 32, "%d", c.missions); snprintf(v[29].text, 32, "%d", c.missionRoute); snprintf(v[30].text, 32, "%d", c.driveHow); snprintf(v[31].text, 32, "%d", c.footMap); snprintf(v[32].text, 32, "%d", c.randomDrives); snprintf(v[33].text, 32, "%d", c.randomCar); snprintf(v[34].text, 32, "%d", c.randomLength); snprintf(v[35].text, 32, "%d", c.randomTraffic); snprintf(v[36].text, 32, "%d", c.live); snprintf(v[37].text, 32, "%d", c.driveKey); snprintf(v[38].text, 32, "%d", c.padDrive); snprintf(v[39].text, 32, "%d", c.padMap); snprintf(v[40].text, 32, "%d", c.tutorial);
#ifndef GPS_TEST
    for (int i : {27, 32, 33, 34, 35}) { v[i].key = ""; v[i].done = true; }      // the test drives: not in the public version, so never in its file
#endif
    if (in.empty()) in = "[GpsTools]\n";
    for (size_t at = 0; at < in.size();) {
        size_t end = in.find('\n', at); if (end == std::string::npos) end = in.size(); else end++;
        std::string line = in.substr(at, end - at); at = end;
        char key[32]; float old;
        if (sscanf(line.c_str(), " %31[A-Za-z] = %f", key, &old) == 2) for (auto& x : v) if (!_stricmp(key, x.key)) {
            size_t tail = line.find_last_not_of("\r\n") + 1; line = std::string(x.key) + "=" + x.text + line.substr(tail); x.done = true;
        }
        out += line;
    }
    if (out.back() != '\n') out += "\r\n";
    for (auto& x : v) if (!x.done) out += std::string(x.key) + "=" + x.text + "\r\n";
    FILE* f = _wfopen(iniPath(L".new").c_str(), L"wb"); if (!f) return false;
    bool ok = fwrite(out.data(), 1, out.size(), f) == out.size(); ok = fclose(f) == 0 && ok;
    if (ok && MoveFileExW(iniPath(L".new").c_str(), iniPath().c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(iniPath(L".new").c_str()); return false;
}
void saveIfChanged(bool now) {
    AcquireSRWLockExclusive(&g_fileLock); AcquireSRWLockExclusive(&g_cfgLock);
    const bool due = g_unsaved && (now || GetTickCount64() - g_changedAt >= 500); const Config c = g_cfg; if (due) g_unsaved = false;      // not at every step of a slider
    ReleaseSRWLockExclusive(&g_cfgLock);
    if (due) {
        const bool ok = saveConfig(c);
        WIN32_FILE_ATTRIBUTE_DATA fa; if (GetFileAttributesExW(iniPath().c_str(), GetFileExInfoStandard, &fa)) g_cfgTime = fa.ftLastWriteTime;
        say("GpsTools: settings %s (Enabled=%d CornerMetres=%.0f PreferHighways=%.2f MaxDetour=%.2f MaxStraight=%.2f)", ok ? "saved" : "could not be saved, they last until the game closes",
            c.enabled, c.cornerMetres, c.highway, c.maxDetour, c.maxStraight);
    }
    ReleaseSRWLockExclusive(&g_fileLock);
}

// vise-menu's table for plugins, vise_menu_get_ext_v1. Every call returns 0 when it worked.
struct MenuExt {
    uint32_t size; uint16_t major, minor;
    int (*addPage)(const char* id, const char* title, const char* about, uint64_t* handle);
    int (*removePage)(uint64_t);                                                                        // and its rows
    int (*addAction)(const char* page, const char* label, const char* about, void (*)(void*), void*, uint64_t*);
    int (*addToggle)(const char* page, const char* label, const char* about, int on, void (*)(void*, int), void*, uint64_t*);
    int (*removeRow)(uint64_t);
    int (*setToggle)(uint64_t, int);
    int (*isOpen)();
    int (*addInt)(const char* page, const char* label, const char* about, int v, int min, int max, int step, void (*)(void*, int), void*, uint64_t*);
    int (*addFloat)(const char* page, const char* label, const char* about, float v, float min, float max, float step, void (*)(void*, float), void*, uint64_t*);
    int (*addList)(const char* page, const char* label, const char* about, const char* const* options, uint32_t count, int chosen, void (*)(void*, int), void*, uint64_t*);
    int (*addHeading)(const char* page, const char* text, uint64_t*);
    int (*setInt)(uint64_t, int);
    int (*setFloat)(uint64_t, float);
    int (*setList)(uint64_t, int);
    int (*addText)(const char* page, const char* label, const char* text, uint64_t*);   // from here on: newer menus only
    int (*setText)(uint64_t, const char*);
};
static_assert(sizeof(MenuExt) == 0x88 && offsetof(MenuExt, setFloat) == 0x68, "menu table layout");
const MenuExt* g_menu; uint64_t g_page, g_rowMini, g_rowMapList, g_rowLine, g_rowTint, g_rowOutline, g_rowDev, g_rowLive, g_rowWidth, g_rowArrows, g_rowGlow, g_rowInView, g_rowPins, g_rowHeat, g_rowKeepEnd, g_rowOn, g_rowCorner, g_rowHighway, g_rowDetour, g_rowStraight, g_rowShown, g_rowMine, g_rowGame, g_rowKey, g_rowStyle, g_rowMarkers, g_rowTidy, g_rowHold, g_rowStopKey, g_rowList, g_rowMissions, g_rowMissionRoute, g_rowDriveKey, g_rowPadDrive, g_rowPadMap, g_rowFast, g_rowFootMap;

const MenuExt* findMenu() {
    HMODULE m = GetModuleHandleW(L"vise-menu.asi"); if (!m) return nullptr;
    auto get = reinterpret_cast<const MenuExt* (*)()>(reinterpret_cast<void*>(GetProcAddress(m, "vise_menu_get_ext_v1")));
    const MenuExt* e = get ? get() : nullptr;
    return e && e->major == 1 && e->size >= offsetof(MenuExt, addText) ? e : nullptr;
}
template <class F> void change(F set) {           // called by the menu: only note it, never call the menu back
    AcquireSRWLockExclusive(&g_cfgLock);
    set(g_cfg); sane(g_cfg); inUse(g_cfg); g_unsaved = true; g_changedAt = GetTickCount64();
    ReleaseSRWLockExclusive(&g_cfgLock);
}
void onEnabled(void*, int v) { change([&](Config& c) { c.enabled = v != 0; }); }
void onCorner(void*, int v) { change([&](Config& c) { c.cornerMetres = float(v); }); }
void onHighway(void*, float v) { change([&](Config& c) { c.highway = v; }); }
void onDetour(void*, float v) { change([&](Config& c) { c.maxDetour = v; }); }
void onStraight(void*, float v) { change([&](Config& c) { c.maxStraight = v; }); }
void onDefaults(void*) { change([&](Config& c) { bool dump = c.dump, trips = c.trips, tutorial = c.tutorial; c = Config(); c.dump = dump; c.trips = trips; c.tutorial = tutorial; g_showInMenu = true; }); }

// Route styles: names for sets of the four numbers. Tried on 1,280 trips over the real road map (test/real_map.cpp).
struct Style { const char* name; float cornerMetres, highway, maxDetour, maxStraight; };
const Style kStyles[] = {{"Balanced", 1250, 2, 2.5f, 1.6f}, {"Fewest corners", 4000, 0.5f, 3, 2}, {"Mostly highway", 1250, 5, 3, 2}, {"Avoid highways", 1250, -2, 3, 2}};
constexpr int kCustom = 4;
const char* const kStyleNames[] = {kStyles[0].name, kStyles[1].name, kStyles[2].name, kStyles[3].name, "Custom"};
int styleOf(const Config& c) {
    for (int i = 0; i < kCustom; i++) { const Style& s = kStyles[i];
        if (std::fabs(c.cornerMetres - s.cornerMetres) < 1 && std::fabs(c.highway - s.highway) < 0.01f && std::fabs(c.maxDetour - s.maxDetour) < 0.01f && std::fabs(c.maxStraight - s.maxStraight) < 0.01f) return i; }
    return kCustom;
}
std::atomic<int> g_styleShown{0}; std::atomic<uint64_t> g_restyled{0};      // what the menu row says; when a style was chosen
void onStyle(void*, int v) {
    g_styleShown = v; if (v < 0 || v >= kCustom) return;      // Custom is only what other numbers are called: the tick puts the row right
    const Style& s = kStyles[v];
    change([&](Config& c) { if (styleOf(c) != v) g_restyled = GetTickCount64(); c.cornerMetres = s.cornerMetres; c.highway = s.highway; c.maxDetour = s.maxDetour; c.maxStraight = s.maxStraight; g_showInMenu = true; });
}

void onMarkers(void*, int v) { change([&](Config& c) { if (c.markers != (v != 0)) g_restyled = GetTickCount64(); c.markers = v != 0; }); }

void onHold(void*, int v) { change([&](Config& c) { c.holdKey = v != 0; }); }
// The list of stops on screen; the setting is 0: off, 1: always, 2: a few seconds after the map was closed.
const char* const kListNames[] = {"Off", "Always", "After closing the map"};
void onList(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 2) c.stopList = v; }); }
void onMapList(void*, int v) { change([&](Config& c) { c.mapList = v != 0; }); }
void onTint(void*, int v) { change([&](Config& c) { c.iconColours = v != 0; }); }
void onInView(void*, int v) { change([&](Config& c) { c.inView = v != 0; }); }
const char* const kDriveNames[] = {"Calm", "Fast", "Yeet"}; const char* const kDemoNames[] = {"Off", "Quick test", "Real drive", "Empty roads"}; const char* const kRoadNames[] = {"Off", "Arrows", "Large arrows", "Dashes", "Solid line"}; const char* const kGlowNames[] = {"Off", "Slight", "Medium", "Strong"}; const char* const kWidthNames[] = {"Normal", "Thick", "Thicker", "Thickest"}; const char* const kPinNames[] = {"Small", "Medium", "Large"};
const char* const kOutlineNames[4] = {"Off", "Thin", "Medium", "Thick"};
void onArrows(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 4) c.arrows = v; }); }
// Test drives by hand, on the settings page while Dev mode is on: -1 stops one, else a kind as in DemoRun
std::atomic<unsigned> g_demoAsked{0}; std::atomic<int> g_demoKind{0}; uint64_t g_rowTest[9];
void onTestDrive(void* kind) { g_demoKind = int(reinterpret_cast<intptr_t>(kind)); g_demoAsked++; }
void onRandom(void*, int v) { change([&](Config& c) { c.randomDrives = v != 0; }); }
const char* const kCarNames[] = {"Every kind in turn", "Very fast", "Heavy and slow", "Small and light", "Strong, little grip", "High on its wheels", "The car I am in"}; const char* const kLongNames[] = {"Short", "Normal", "Long"};      // as street.CARS in the script
void onRandomCar(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 6) c.randomCar = v; }); }
void onRandomLength(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 2) c.randomLength = v; }); }
void onRandomTraffic(void*, int v) { change([&](Config& c) { c.randomTraffic = v != 0; }); }
void testRows(bool on, bool random, int car, int length, bool traffic) {
    static bool shown; if (on && g_rowTest[0]) { if (random != shown) g_menu->setToggle(g_rowTest[5], random); shown = random; return; } shown = random; if (on == (g_rowTest[0] != 0)) return;
    if (!on) { for (uint64_t& r : g_rowTest) { if (r) g_menu->removeRow(r); r = 0; } return; }
    g_menu->addHeading("gpstools", "Test drives", &g_rowTest[0]);
    struct { const char *name, *about; int kind; } const k[] = {{"Start a real drive", "Puts you in a car if you have none, makes a route and drives it. Opening the map stops it.", 2}, {"Start a drive on empty roads", "The same at speed, without other traffic.", 3},
        {"Start the quick test", "Tries the parts of the mod one by one and skips waiting.", 1}, {"Stop the test drive", "You take the wheel again.", -1}};
    for (int i = 0; i < 4; i++) g_menu->addAction("gpstools", k[i].name, k[i].about, onTestDrive, reinterpret_cast<void*>(intptr_t(k[i].kind)), &g_rowTest[i + 1]);
    g_menu->addToggle("gpstools", "Random drives", "On: one drive after another, each on a new random route in a random car, until you turn it off. Opening the map or a mission ends a drive; the next one begins when you are back in the world. Default off.", random, onRandom, nullptr, &g_rowTest[5]);
    g_menu->addList("gpstools", "Random drives: car", "Which cars the random drives use. Counts from the next drive on. Default Every kind in turn.", kCarNames, 7, car, onRandomCar, nullptr, &g_rowTest[6]);
    g_menu->addList("gpstools", "Random drives: length", "Short: two places close by. Normal: three to five. Long: five or six, further apart. Counts from the next drive on. Default Normal.", kLongNames, 3, length, onRandomLength, nullptr, &g_rowTest[7]);
    g_menu->addToggle("gpstools", "Random drives: traffic", "Off: the drives are on roads without other traffic. Changing this begins a new drive. Default on.", traffic, onRandomTraffic, nullptr, &g_rowTest[8]);
}
void onDev(void*, int v) { change([&](Config& c) { c.dev = v != 0; }); }
void onLive(void*, int v) { change([&](Config& c) { c.live = v != 0; }); }
void onOutline(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 3) c.outline = v; }); }
void onWidth(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 3) c.mapLine = v; }); }
void onPins(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 2) c.pins = v; }); }
void onGlow(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 3) c.glow = v; }); }
void onLine(void*, int v) { change([&](Config& c) { c.lineColours = v != 0; }); }
void onKeepEnd(void*, int v) { change([&](Config& c) { c.keepEnd = v != 0; }); }
void onMinimap(void*, int v) { change([&](Config& c) { c.minimapStops = v != 0; }); }
void onHeat(void*, int v) { change([&](Config& c) { if (c.heat != (v != 0)) g_restyled = GetTickCount64(); c.heat = v != 0; }); }
void onMissions(void*, int v) { change([&](Config& c) { if (c.missions != (v != 0)) g_restyled = GetTickCount64(); c.missions = v != 0; }); }
void onMissionRoute(void*, int v) { change([&](Config& c) { c.missionRoute = v != 0; }); }
void onDriveStyle(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 2) c.driveHow = v; }); }
const char* const kFootNames[] = {"Off", "With a route", "Always"};
void onPadDrive(void*, int v) { change([&](Config& c) { if (v >= 0 && v < kPadDrives) c.padDrive = v; }); }
void onPadMap(void*, int v) { change([&](Config& c) { if (v >= 0 && v < kPadMaps) c.padMap = v; }); }
void onFootMap(void*, int v) { change([&](Config& c) { if (v >= 0 && v <= 2) c.footMap = v; }); }
void onTidy(void*, int v) { change([&](Config& c) { c.tidy = v != 0; }); }

// Picking the switch key, the key for stops or the one for auto drive: the row starts it, then the next usable key pressed is the one.
std::atomic<int> g_picking{0};                    // 1: started, keys still down; 2: waiting for a key
enum { kPickSwitch, kPickStop, kPickDrive }; std::atomic<int> g_pickWhich{0};
void onPickKey(void*) { g_pickWhich = kPickSwitch; g_picking = 1; }
void onPickStopKey(void*) { g_pickWhich = kPickStop; g_picking = 1; }
void onPickDriveKey(void*) { g_pickWhich = kPickDrive; g_picking = 1; }
inline int& keyOf(Config& c, int which) { return which == kPickStop ? c.stopKey : which == kPickDrive ? c.driveKey : c.switchKey; }
bool usableKey(int k) {                           // not the menu's own keys, mouse, modifiers or gamepad codes
    return (k >= '0' && k <= '9') || (k >= 'A' && k <= 'Z') || (k >= VK_F1 && k <= VK_F24 && k != VK_F4) || (k >= VK_NUMPAD0 && k <= VK_DIVIDE && k != VK_SEPARATOR)
        || (k >= VK_PRIOR && k <= VK_HOME) || k == VK_DELETE || (k >= VK_OEM_1 && k <= VK_OEM_3) || (k >= VK_OEM_4 && k <= VK_OEM_7);
}
// Keys the game uses: its standard ones, and what the player's own bindings.ini says ("Horn = N", "RB = Q, Mouse5").
bool gameKey(int k) {
    if (k > 0 && k < 128 && strchr("ACDEFGHIJKLNOQRSUVWX7890", k)) return true;
    if (k == VK_F2 || k == VK_F5 || k == VK_F6 || k == VK_F8 || k == VK_F10 || k == VK_OEM_4 || k == VK_OEM_6) return true;
    FILE* f = _wfopen((std::wstring(g_dir) + L"..\\..\\..\\..\\bindings.ini").c_str(), L"rb"); if (!f) return false;
    char line[256]; bool used = false;
    while (!used && fgets(line, sizeof line, f)) {
        char* v = strchr(line, '='); if (line[0] == '#' || line[0] == ';' || !v) continue;
        for (char* t = strtok(v + 1, ", \t\r\n"); t && !used; t = strtok(nullptr, ", \t\r\n")) {
            const int n = (t[0] | 32) == 'f' && t[1] ? atoi(t + 1) : 0;
            if (n) used = k == VK_F1 + n - 1; else if (!t[1] && (t[0] > '9' || t[0] < '0')) used = (t[0] >= 'a' && t[0] <= 'z' ? t[0] - 32 : t[0]) == k;
        }
    }
    fclose(f); return used;
}
bool menuKey(int k) { return k == VK_INSERT || k == VK_F4 || k == VK_RETURN || k == VK_BACK || k == VK_TAB || k == VK_SPACE || (k >= VK_LEFT && k <= VK_DOWN); }
inline int driveKeyOf(const Config& c) { return c.driveKey == c.switchKey ? 0 : c.driveKey; }      // an older ini can have that key as the switch key already: that one goes first
std::string keyName(int k) {
    char t[32]; const char* fixed = k == 0 ? "none" : k == VK_PRIOR ? "Page Up" : k == VK_NEXT ? "Page Down" : k == VK_END ? "End" : k == VK_HOME ? "Home" : k == VK_DELETE ? "Delete"
        : k == VK_MULTIPLY ? "Num *" : k == VK_ADD ? "Num +" : k == VK_SUBTRACT ? "Num -" : k == VK_DECIMAL ? "Num ." : k == VK_DIVIDE ? "Num /" : nullptr;
    if (fixed) return fixed;
    if (k >= VK_F1 && k <= VK_F24) { snprintf(t, sizeof t, "F%d", k - VK_F1 + 1); return t; }
    if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) { snprintf(t, sizeof t, "Num %d", k - VK_NUMPAD0); return t; }
    UINT c = MapVirtualKeyA(k, MAPVK_VK_TO_CHAR) & 0x7FFF;
    if (c > 32 && c < 127) return std::string(1, char(c));
    snprintf(t, sizeof t, "key %d", k); return t;
}
std::atomic<uint64_t> g_pickInList{0};            // a key is being picked in the window on the map: when that was last on screen
SRWLOCK g_pickLock = SRWLOCK_INIT; std::string g_pickText;      // what it says then, guarded by the lock
void showKey(const char* text, int which) {
    if (g_pickInList) { AcquireSRWLockExclusive(&g_pickLock); g_pickText = text; ReleaseSRWLockExclusive(&g_pickLock); return; }      // the menu follows later, from the tick
    const uint64_t row = which == kPickStop ? g_rowStopKey : which == kPickDrive ? g_rowDriveKey : g_rowKey; if (row && findMenu() == g_menu) g_menu->setText(row, text);
}
void stopPicking() { if (g_pickInList) { g_picking = 0; g_pickInList = 0; } }
// True while a key is being picked: the switch itself has to wait. `down` tells whether a key is held.
template <class Down> bool pickKey(Down down) {
    static uint64_t until; uint64_t now = GetTickCount64();
    if (g_pickInList && now - g_pickInList > 500) stopPicking();      // the map was closed
    if (!g_picking) { g_pickInList = 0; return false; }
    const int which = g_pickWhich;
    int held = 0; bool any = false;
    for (int k = 8; k < 255; k++) if ((usableKey(k) || menuKey(k) || k == VK_ESCAPE) && down(k)) { any = true; if (!held || usableKey(k)) held = k; }
    if (g_picking == 1) {
        showKey("press a key now, Esc cancels", which);
        if (!any) { g_picking = 2; until = now + 10000; }      // the key that chose the row is released
        return true;
    }
    static const char* const kTaken[] = {"that is the switch key, press another one", "that is the stop key, press another one", "that is the auto drive key, press another one"};
    int taken = -1; AcquireSRWLockShared(&g_cfgLock); for (int i = 0; i < 3; i++) if (i != which && held && keyOf(g_cfg, i) == held) taken = i; ReleaseSRWLockShared(&g_cfgLock);
    if (held && usableKey(held) && gameKey(held)) showKey("the game uses that key, press another one", which);
    else if (held && usableKey(held) && taken >= 0) showKey(kTaken[taken], which);
    else if (held && usableKey(held)) {
        change([&](Config& c) { keyOf(c, which) = held; g_showInMenu = true; });
        say("GpsTools: the %s key is now %s", which == kPickStop ? "stop" : which == kPickDrive ? "auto drive" : "switch", keyName(held).c_str()); g_picking = 0;
    } else if (held == VK_ESCAPE || now >= until) { AcquireSRWLockExclusive(&g_cfgLock); g_showInMenu = true; ReleaseSRWLockExclusive(&g_cfgLock); g_picking = 0; }
    else if (held) showKey("the menu uses that key, press another one", which);
    return true;
}

// The last route to the player's waypoint, both ways, for the A/B test on the menu page.
// The game counts 150 per second of driving, but at the speed of its own traffic. Players are faster: 15 real drives took 0.6 of that.
inline double driveSeconds(const Stats& s) { return s.drive / 150 * 0.6; }
struct Comparison { bool any, shown; Stats mine, game; const char* why; float from[2], to[2]; int via; const char* note; bool stops; };   // why: there is only the game's route; via: markers passed; note: why (some) are not
SRWLOCK g_compareLock = SRWLOCK_INIT; Comparison g_compare; std::atomic<bool> g_compareNew{false}; std::atomic<unsigned> g_compareCount{0};
void compared(const Comparison& c) { AcquireSRWLockExclusive(&g_compareLock); g_compare = c; ReleaseSRWLockExclusive(&g_compareLock); g_compareNew = true; g_compareCount++; }
std::string describe(const Stats& s) {
    char t[120]; int sec = int(driveSeconds(s) + 0.5);          // the game counts 150 per second of driving
    snprintf(t, sizeof t, "%.1f corners, %.1f km, %.0f%% highway, %d:%02d min", s.corners, s.length / 1000., s.length ? 100. * s.highway / s.length : 0., sec / 60, sec % 60);
    return t;
}
void showComparison() {
    if (!g_rowShown || !g_compareNew.exchange(false)) return;
    AcquireSRWLockShared(&g_compareLock); Comparison c = g_compare; ReleaseSRWLockShared(&g_compareLock);
    if (!c.any) { g_menu->setText(g_rowShown, "Game's route"); g_menu->setText(g_rowMine, c.why ? c.why : "-"); g_menu->setText(g_rowGame, "-"); return; }
    char on[80]; snprintf(on, sizeof on, c.via ? "GPS Tools, detour via %d %s%s" : "GPS Tools", c.via, c.stops ? "stop" : "marker", c.via == 1 ? "" : "s");
    g_menu->setText(g_rowShown, c.shown ? on : "Game's route");
    g_menu->setText(g_rowMine, c.why ? (std::string("same as the game's: ") + c.why).c_str() : describe(c.mine).c_str());
    g_menu->setText(g_rowGame, describe(c.game).c_str());
}

void addMenuPage(const Config& c) {
    const MenuExt* m = findMenu(); if (!m) return;
    const char* id = "gpstools"; g_menu = m; for (uint64_t& r : g_rowTest) r = 0;
    if (int e = m->addPage(id, "GPS Tools", "Better GPS for your own waypoint: smoother routes, stops along the way, saved routes and coloured lines. Missions keep the game's own route, unless you choose otherwise below.", &g_page)) {
        g_page = 0; fault("GpsTools: the VISE menu refused the settings page (%d), the ini still works", e); return;
    }
    uint64_t row = 0; int bad = 0;                // the menu cuts titles at 80 characters and help texts at 240
    auto heading = [&](const char* text) { bad += 0 != m->addHeading(id, text, &row); };
    heading("GPS routes with fewer corners and more highway.");
    heading("Works on your own waypoints, in missions only if you want.");
    bad += 0 != m->addToggle(id, "Use GPS Tools", "On: routes with fewer corners and more highway. Off: the game's normal GPS route. Your current route is redrawn right away. While driving, use the switch key below.", c.enabled, onEnabled, nullptr, &g_rowOn);
    if (m->size >= sizeof(MenuExt)) {
        heading("A/B test: your current route, times are estimates");
        bad += 0 != m->addText(id, "On the map now", "set a waypoint first", &g_rowShown);
        bad += 0 != m->addText(id, "GPS Tools", "-", &g_rowMine);
        bad += 0 != m->addText(id, "Game's route", "-", &g_rowGame);
        bad += 0 != m->addText(id, "Switch key", keyName(c.switchKey).c_str(), &g_rowKey);
        bad += 0 != m->addAction(id, "Change the switch key", "Select this, then press the key you want. Esc cancels. Keys that the game uses are refused, avoid those of your other mods.", onPickKey, nullptr, &row);
        if (!g_rowShown || !g_rowMine || !g_rowGame) g_rowShown = 0;
        g_compareNew = g_compare.any || g_compare.why;
    }
    heading("Route style");
    g_styleShown = styleOf(c);
    bad += 0 != m->addList(id, "Style", "Balanced: fewer corners without big detours. Fewest corners: longer routes. Mostly highway: goes out of its way for highways. Avoid highways: takes the streets instead. Your current route is redrawn. Custom: you changed the numbers below.",
                           kStyleNames, kCustom + 1, g_styleShown, onStyle, nullptr, &g_rowStyle);
    heading("Routes with stops");
    bad += 0 != m->addToggle(id, "Hold a key to add a stop", "On: only a click with the stop key held, or a long press, adds a stop. Off: every click does. A long press, by mouse or controller, adds it where it fits best. Click a stop to remove it. Default off.", c.holdKey, onHold, nullptr, &g_rowHold);
    if (m->size >= sizeof(MenuExt)) {
        bad += 0 != m->addText(id, "Stop key", keyName(c.stopKey).c_str(), &g_rowStopKey);
        bad += 0 != m->addAction(id, "Change the stop key", "Select this, then press the key you want to hold on the map. Esc cancels. Keys that the game uses are refused.", onPickStopKey, nullptr, &row);
    }
    bad += 0 != m->addList(id, "Stop list on screen", "Your stops in driving order, at the bottom right of the screen. Always: as long as you have a route. After closing the map: for a few seconds. Default: Always.",
                           kListNames, 3, c.stopList, onList, nullptr, &g_rowList);
    bad += 0 != m->addToggle(id, "All stops on the minimap", "On: the minimap shows every stop of your route, each in its own colour, the same as in the list on screen. Off: only the next stop. Default on.", c.minimapStops, onMinimap, nullptr, &g_rowMini);
    bad += 0 != m->addToggle(id, "Stop list on the open map", "The window on the open map with your route, saved routes and these settings. Drag a row to change the order, the bottom row is the end. Drag the title to move it. Off: hidden, you can only turn it on again here.", c.mapList, onMapList, nullptr, &g_rowMapList);
    bad += 0 != m->addToggle(id, "Shortest route keeps the end", "The Shortest route button in that list puts your stops in the order with the least driving. On: your end stays the end. Off: any stop can become the end. Default off.", c.keepEnd, onKeepEnd, nullptr, &g_rowKeepEnd);
    bad += 0 != m->addToggle(id, "Route line in the stop colours", "On: the line to each stop has the colour of its pin, on the map and the minimap. The part to the end has the colour of its icon, or else the game's. Off: one colour. Default on.", c.lineColours, onLine, nullptr, &g_rowLine);
    bad += 0 != m->addToggle(id, "Line in the colours of the icons", "On: the line to a stop on an icon has the colour of that icon, also to the end of the route, and so have the lists. Other stops keep the colour of their pin. Off: the colour goes by the number of the stop. Default on.", c.iconColours, onTint, nullptr, &g_rowTint);
    bad += 0 != m->addList(id, "Line thickness on the map", "How thick the line of your route is on the open map. The minimap keeps the game's own. Default Thicker.", kWidthNames, 4, c.mapLine, onWidth, nullptr, &g_rowWidth);
    bad += 0 != m->addList(id, "Outline around the line on the map", "A dark edge around the line of your route on the open map, so it stands out from the streets. The minimap keeps the game's own. Default Thick.", kOutlineNames, 4, c.outline, onOutline, nullptr, &g_rowOutline);
    bad += 0 != m->addList(id, "Route on the road", "How your route looks on the road ahead, in the colours of its line. Stays away while another mod draws arrows there. Default Arrows.", kRoadNames, 5, c.arrows, onArrows, nullptr, &g_rowArrows);
    bad += 0 != m->addList(id, "Glow on the road", "Light in the colour of the line around it on the road, best seen at night. Default Strong.", kGlowNames, 4, c.glow, onGlow, nullptr, &g_rowGlow);
    bad += 0 != m->addToggle(id, "Stop markers while you play", "The stops and the end of your route as pins on the screen, where they are in the world, with the distance to the next one. Hidden while you hold d-pad down: the game shows its own then. Default on.", c.inView, onInView, nullptr, &g_rowInView);
    bad += 0 != m->addList(id, "Size of the stop markers", "How big those pins and the distance under the next one are. Default Small.", kPinNames, 3, c.pins, onPins, nullptr, &g_rowPins);
    heading("Map markers");
    bad += 0 != m->addToggle(id, "Detour via map markers", "Place a marker on the map and the route to your waypoint goes past it first. Up to 3 markers, in the best order. Not used while your route has stops. Default off.", c.markers, onMarkers, nullptr, &g_rowMarkers);
    bad += 0 != m->addToggle(id, "Remove markers after use", "On: a marker of your route disappears once you have passed it. Delete the route and all your markers go with it. Off: all markers stay.", c.tidy, onTidy, nullptr, &g_rowTidy);
    heading("Wanted areas");
    bad += 0 != m->addToggle(id, "Avoid red wanted areas", "On: your route goes round the red areas on the map where the police look for you, during a chase and after it. If you, a stop or your end is inside one, the route takes the shortest way through. Default on.", c.heat, onHeat, nullptr, &g_rowHeat);
    heading("Missions");
    bad += 0 != m->addToggle(id, "Use during missions", "On: GPS Tools goes on during missions, for the route to a waypoint you set yourself. Off: it waits until the mission is over. Auto drive always waits. Default off.", c.missions, onMissions, nullptr, &g_rowMissions);
    bad += 0 != m->addToggle(id, "Also change the mission's route", "On: the route of the mission itself gets your route style too, without your stops. Works only with the setting above on. Some missions have a fixed route, that one stays. Default off.", c.missionRoute, onMissionRoute, nullptr, &g_rowMissionRoute);
    heading("Auto drive, and on foot");
    bad += 0 != m->addList(id, "Auto drive style", "Yeet: flat out, takes every gap and keeps going. It may bump into things. Fast: hurries, with more room to spare. Calm: the game's own driving. Default Yeet.", kDriveNames, 3, c.driveHow, onDriveStyle, nullptr, &g_rowFast);
    if (m->size >= sizeof(MenuExt)) {
        bad += 0 != m->addText(id, "Auto drive key", keyName(c.driveKey).c_str(), &g_rowDriveKey);
        bad += 0 != m->addAction(id, "Change the auto drive key", "Starts and stops auto drive while you are in a vehicle with a route. Select this, then press the key you want. Esc cancels. Keys that the game uses are refused.", onPickDriveKey, nullptr, &row);
    }
    { static std::string names[kPadDrives + kPadMaps]; static const char* list[kPadDrives + kPadMaps]; for (int i = 0; i < kPadDrives + kPadMaps; i++) { names[i] = i < kPadDrives ? padDriveName(i, false) : padMapName(i - kPadDrives, false); list[i] = names[i].c_str(); }
      bad += 0 != m->addList(id, "Auto drive on a controller", "Hold the first button, then the second with it. LS, RS: a stick pressed in, L3 and R3 on PlayStation. A, B, X, Y are Cross, Circle, Square, Triangle there. Default LS + A.", list, kPadDrives, c.padDrive, onPadDrive, nullptr, &g_rowPadDrive);
      bad += 0 != m->addList(id, "Map window on a controller", "Hold this button on the open map to use the window there, and again to go back. LS, RS: a stick pressed in. Default LS.", list + kPadDrives, kPadMaps, c.padMap, onPadMap, nullptr, &g_rowPadMap); }
    bad += 0 != m->addList(id, "Minimap on foot", "Keeps the minimap on screen while you walk. With a route: only as long as you have one. Always: also without. Default Off.", kFootNames, 3, c.footMap, onFootMap, nullptr, &g_rowFootMap);
    heading("Fine-tuning, for the next route");
    bad += 0 != m->addInt(id, "Extra metres per corner", "How far you will drive extra through town to avoid one corner. Lower gives shorter routes, higher gives fewer corners. Default 1250.",
                          int(c.cornerMetres), 0, 5000, 250, onCorner, nullptr, &g_rowCorner);
    bad += 0 != m->addFloat(id, "Prefer highways", "How many extra corners one kilometre of highway is worth. 0: highways get no preference. Below 0: highways are avoided. Default 2.", c.highway, -5, 5, 0.5f, onHighway, nullptr, &g_rowHighway);
    heading("Length limits");
    bad += 0 != m->addFloat(id, "Longest detour", "A route is never longer than this many times the game's own route. Default 2.5.", c.maxDetour, 1, 5, 0.25f, onDetour, nullptr, &g_rowDetour);
    bad += 0 != m->addFloat(id, "Longest vs straight line", "A route is at most this many times the straight-line distance, unless the game's own route is that long too. Lower gives shorter routes. Default 1.6.", c.maxStraight, 1, 4, 0.1f, onStraight, nullptr, &g_rowStraight);
    heading("Finding faults");
    bad += 0 != m->addToggle(id, "Dev mode", "On: the mod writes what it does to vise.log, with the places you click and drive to. It never leaves your PC. Off: nothing of that is written down. Default off.", c.dev, onDev, nullptr, &g_rowDev);
    bad += 0 != m->addToggle(id, "Live choices", "Needs Dev mode. Shows what auto drive sees and picks while it drives: the lanes, the gaps between cars, and why it takes one or not. For driving styles Yeet and Fast. Default off.", c.live, onLive, nullptr, &g_rowLive);
    heading("Reset");
    bad += 0 != m->addAction(id, "Restore defaults", "Puts the settings on this page back to how they came.", onDefaults, nullptr, &row);
    if (bad) fault("GpsTools: the VISE menu refused %d rows on the settings page", bad);
    say("GpsTools: settings page added to the VISE menu (Extensions & Custom Menus > GPS Tools)");
}
void removeMenuPage() { if (g_page && findMenu() == g_menu) g_menu->removePage(g_page); g_page = 0; }

void settingsTick() {
    static uint64_t next; uint64_t now = GetTickCount64();
    saveIfChanged(false);
    if (now >= next) { next = now + 1000; Config c = currentConfig(); if (!g_menu) addMenuPage(c); }   // the menu loads after us
    if (!g_page) return;
    if (findMenu() == g_menu) { AcquireSRWLockShared(&g_cfgLock); const bool dev = g_cfg.dev, random = g_cfg.randomDrives, traffic = g_cfg.randomTraffic; const int car = g_cfg.randomCar, length = g_cfg.randomLength; ReleaseSRWLockShared(&g_cfgLock); if (kTestBuild) testRows(dev, random, car, length, traffic); showComparison(); }
    { AcquireSRWLockShared(&g_cfgLock); int is = styleOf(g_cfg); ReleaseSRWLockShared(&g_cfgLock);
      if (g_rowStyle && is != g_styleShown && findMenu() == g_menu) { g_styleShown = is; g_menu->setList(g_rowStyle, is); } }
    AcquireSRWLockExclusive(&g_cfgLock); bool show = g_showInMenu; g_showInMenu = false; Config c = g_cfg; ReleaseSRWLockExclusive(&g_cfgLock);
    if (!show || findMenu() != g_menu) return;
    if (g_rowOn) g_menu->setToggle(g_rowOn, c.enabled);
    if (g_rowMarkers) g_menu->setToggle(g_rowMarkers, c.markers);
    if (g_rowHold) g_menu->setToggle(g_rowHold, c.holdKey);
    if (g_rowTidy) g_menu->setToggle(g_rowTidy, c.tidy);
    if (g_rowMini) g_menu->setToggle(g_rowMini, c.minimapStops);
    if (g_rowMapList) g_menu->setToggle(g_rowMapList, c.mapList);
    if (g_rowLine) g_menu->setToggle(g_rowLine, c.lineColours);
    if (g_rowDev) g_menu->setToggle(g_rowDev, c.dev);
    if (g_rowLive) g_menu->setToggle(g_rowLive, c.live);
    if (g_rowTint) g_menu->setToggle(g_rowTint, c.iconColours);
    if (g_rowWidth) g_menu->setList(g_rowWidth, c.mapLine);
    if (g_rowOutline) g_menu->setList(g_rowOutline, c.outline);
    if (g_rowArrows) g_menu->setList(g_rowArrows, c.arrows);
    if (g_rowGlow) g_menu->setList(g_rowGlow, c.glow);
    if (g_rowInView) g_menu->setToggle(g_rowInView, c.inView);
    if (g_rowPins) g_menu->setList(g_rowPins, c.pins);
    if (g_rowHeat) g_menu->setToggle(g_rowHeat, c.heat); if (g_rowMissions) g_menu->setToggle(g_rowMissions, c.missions); if (g_rowMissionRoute) g_menu->setToggle(g_rowMissionRoute, c.missionRoute); if (g_rowFast) g_menu->setList(g_rowFast, c.driveHow); if (g_rowFootMap) g_menu->setList(g_rowFootMap, c.footMap);
    if (g_rowPadDrive) g_menu->setList(g_rowPadDrive, c.padDrive);
    if (g_rowPadMap) g_menu->setList(g_rowPadMap, c.padMap);
    if (g_rowKeepEnd) g_menu->setToggle(g_rowKeepEnd, c.keepEnd);
    if (g_rowList) g_menu->setList(g_rowList, c.stopList);
    if (!g_picking) { for (int i = 0; i < 3; i++) showKey(keyName(keyOf(c, i)).c_str(), i); }
    if (g_rowCorner) g_menu->setInt(g_rowCorner, int(c.cornerMetres));
    if (g_rowHighway) g_menu->setFloat(g_rowHighway, c.highway);
    if (g_rowDetour) g_menu->setFloat(g_rowDetour, c.maxDetour);
    if (g_rowStraight) g_menu->setFloat(g_rowStraight, c.maxStraight);
}
