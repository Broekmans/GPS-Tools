// Names for the stops in the lists: the name of the icon a stop is on, or else the street it is at. Only reads from the game.
// The game has the roads of about a third of the map in memory: a stop far away gets its name once the game has loaded the roads there.
// Included by markers.h only. The map's update and the tick look names up, the list's window only takes those that were found.
#pragma once
#include "streets.h"

constexpr uint32_t kTextLock = 0xAB444B8, kLockText = 0x4B40, kUnlockText = 0x4D9DAB0;      // a critical section; void(it)
constexpr uint32_t kFindText = 0x37580D0;         // entry*(handle*, number, true, null): entry: +0 its class, +8 the text in UTF-8
constexpr uint32_t kIsText = 0x3756770;           // at +8 in the class of a plain text
constexpr uint32_t kIconName = 0xC8;       // number of a text: "Burger Shot - Downtown", "Mission Blip: Kevin"
constexpr uint32_t kNodeStreet = 0x20;            // of a road point
constexpr float kStreetNear = 120;                // metres
const uint8_t kFindTextCode[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x78}, kFindTextRest[17] = {0xC5, 0xF9, 0x7F, 0x74, 0x24, 0x60, 0x4C, 0x89, 0xCE, 0x44, 0x89, 0xC5, 0x89, 0xD3, 0x48, 0x89, 0xCF},
    kLockTextCode[8] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53},
    kUnlockTextCode[8] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A}, kIsTextCode[8] = {0x48, 0x8B, 0x41, 0x08, 0xC5, 0xF8, 0x57, 0xC0};
constexpr uint32_t kTextTables = 0xAB44480, kTextCount = 0xAB4449C, kTextOrder = 0xAB444A0, kInTable = 0x3758400, kTablesCode = 0x37581AD;      // tables by number; how many are in use; in which order, the number in the upper half; entry*(parts, their list, number)
const uint8_t kInTableCode[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0x2D}, kTablesCodeIs[24] = {0x8B, 0x0D, 0xE9, 0xC2, 0x3E, 0x07, 0x8B, 0x6C, 0x24, 0x2C, 0x4C, 0x8B, 0x25, 0xE2, 0xC2, 0x3E, 0x07, 0x4C, 0x8B, 0x35, 0xBB, 0xC2, 0x3E, 0x07};
bool g_names, g_textTables;                       // the functions above are what they should be; and the list of the tables, for inGameTexts
// The box the game shows for an icon: a table from the icon's name number to a record with the box's title. For shops the two are the same,
// for strangers and missions only the record has a text: "The Unknown Stuntman".
constexpr uint32_t kTitleGroups = 0xA922C18, kTitles = 0xA922C20, kTitleCode = 0x2B30056, kTitleStep = 0x2B300EA;      // how many groups, a power of two; the groups: 16 bytes that say what is in a place, 16 places of {number, -, record}
constexpr uint32_t kTitle = 0x18;                 // in the record
const uint8_t kTitleCodeIs[26] = {0x44, 0x8B, 0x05, 0xBB, 0x2B, 0xDF, 0x07, 0x45, 0x85, 0xC0, 0x0F, 0x84, 0xC7, 0x00, 0x00, 0x00, 0x41, 0x89, 0xC9, 0x48, 0x8B, 0x05, 0xB0, 0x2B, 0xDF, 0x07}, kTitleStepIs[19] = {0x48, 0x69, 0xCA, 0x10, 0x01, 0x00, 0x00, 0x41, 0xC1, 0xE2, 0x04, 0x48, 0x01, 0xC8, 0x49, 0x8B, 0x74, 0x02, 0x18};
bool g_titles;
// Meditation spots and hunting areas are not in there: their box shows what the game's progress page has, "Swamp Meditation". A table of the same kind, with the title in the place itself.
constexpr uint32_t kProgress = 0x9E24E78, kProgressCode = 0x450D95D, kProgressStep = 0x450D99C, kProgressPlace = 0x450D9C6;      // -> +0x10 how many groups, +0x18 the groups: 16 bytes, 16 places of 0x48 bytes: number, .., title at +0x20
const uint8_t kProgressCodeIs[29] = {0x48, 0x8B, 0x05, 0x14, 0x75, 0x91, 0x05, 0x48, 0x85, 0xC0, 0x0F, 0x84, 0xAF, 0x00, 0x00, 0x00, 0x44, 0x8B, 0x50, 0x10, 0x45, 0x85, 0xD2, 0x0F, 0x84, 0xA2, 0x00, 0x00, 0x00}, kProgressStepIs[13] = {0x49, 0x69, 0xC0, 0x90, 0x04, 0x00, 0x00, 0xC4, 0xC1, 0x79, 0x6F, 0x0C, 0x01}, kProgressPlaceIs[9] = {0x4B, 0x8D, 0x3C, 0xDB, 0x39, 0x0C, 0xF8, 0x74, 0x21};
bool g_progress;
void namesInit() {
    // VISE puts a jump over the first 14 or 16 bytes, to answer for texts that mods have replaced; it calls the game's for all others.
    const uint8_t *find = g_base + kFindText, jump[6] = {0xFF, 0x25}; const bool hooked = !memcmp(find, jump, 6) || find[0] == 0xE9;
    const bool restIs = !memcmp(find + 16, kFindTextRest, 9) && (find[25] == 0xE9 || !memcmp(find + 25, kFindTextRest + 9, 5)) && !memcmp(find + 30, kFindTextRest + 14, 3);      // VISE 1.2.2 leaves the start alone and has its jump there (seen in the game, 2026-12-30)
    g_names = (hooked || !memcmp(find, kFindTextCode, 16)) && restIs && !memcmp(g_base + kLockText, kLockTextCode, 8) && !memcmp(g_base + kUnlockText, kUnlockTextCode, 8) && !memcmp(g_base + kIsText, kIsTextCode, 8);
    g_titles = !memcmp(g_base + kTitleCode, kTitleCodeIs, sizeof kTitleCodeIs) && !memcmp(g_base + kTitleStep, kTitleStepIs, sizeof kTitleStepIs);
    g_progress = !memcmp(g_base + kProgressCode, kProgressCodeIs, sizeof kProgressCodeIs) && !memcmp(g_base + kProgressStep, kProgressStepIs, sizeof kProgressStepIs) && !memcmp(g_base + kProgressPlace, kProgressPlaceIs, sizeof kProgressPlaceIs);
    g_textTables = !memcmp(g_base + kInTable, kInTableCode, sizeof kInTableCode) && !memcmp(g_base + kTablesCode, kTablesCodeIs, sizeof kTablesCodeIs); if (!g_textTables) say("GpsTools: the game keeps its tables of texts differently, the finder shows no unknown kinds of places of other mods");
    if (g_names && !(g_titles && g_progress)) say("GpsTools: the game keeps the titles of its icons differently, some stops get another name");
}

// Whether a text is in the game's own files, of which it has a list of tables in memory. The ones mods add are not in there, wherever they keep them. 1 yes, 0 no, -1 not known.
int inGameTexts(uint32_t number) {
    if (!g_textTables || !g_names || !number) return -1;
    int found = -1; reinterpret_cast<void (*)(void*)>(g_base + kLockText)(g_base + kTextLock);
    const uint32_t n = at<uint32_t>(g_base, kTextCount); const uint64_t* order = at<const uint64_t*>(g_base, kTextOrder); const uint8_t* const* tables = at<const uint8_t* const*>(g_base, kTextTables);
    if (n && n < 4096 && order && tables) {
        found = 0;
        for (uint32_t i = n; i-- > 0 && !found;) {
            uint64_t which = 0; const uint8_t* table = nullptr; uint32_t parts = 0; void* list = nullptr; if (!peek(order + i, &which, 8) || !peek(tables + (which >> 32), &table, 8) || !table || !peek(table + 4, &parts, 4) || !peek(table + 8, &list, 8)) { found = -1; break; }
            if (parts && list && reinterpret_cast<const void* (*)(uint32_t, void*, uint32_t)>(g_base + kInTable)(parts, list, number)) found = 1;
        }
    }
    reinterpret_cast<void (*)(void*)>(g_base + kUnlockText)(g_base + kTextLock); return found;
}
std::string gameText(uint32_t number) {           // empty when there is none
    if (!g_names || !number) return {};
    std::string s; char t[96] = {}; uint64_t handle = 0xFFFFFFFF00000000;
    reinterpret_cast<void (*)(void*)>(g_base + kLockText)(g_base + kTextLock);
    const uint8_t* e = reinterpret_cast<const uint8_t* (*)(void*, uint32_t, bool, void*)>(g_base + kFindText)(&handle, number, true, nullptr);
    const uint8_t* kind = nullptr; const void* is = nullptr; const char* text = nullptr;
    if (e && peek(e, &kind, 8) && peek(kind + 8, &is, 8) && is == g_base + kIsText && peek(e + 8, &text, 8))
        for (size_t i = 0; i + 1 < sizeof t && peek(text + i, t + i, 1) && t[i]; i++) {}
    reinterpret_cast<void (*)(void*)>(g_base + kUnlockText)(g_base + kTextLock);
    t[sizeof t - 1] = 0; if (t[0] == '~') return {};                               // a style, not a name
    for (const char* c = t; *c; c++) s += uint8_t(*c) < 32 || *c == '|' || *c == '\\' ? ' ' : *c == '"' ? '\'' : *c;      // the script gets them as "a|b|c"
    if (strlen(t) + 1 >= sizeof t) { while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty()) s.pop_back(); }      // cut off: not in the middle of a letter
    return s;
}
uint32_t titleOf(uint32_t number) {               // the text of the title in an icon's box, 0 when it has none of its own
    uint32_t groups = 0; const uint8_t *all = nullptr, *record = nullptr; if (!g_titles || !number || !peek(g_base + kTitleGroups, &groups, 4) || !peek(g_base + kTitles, &all, 8) || !groups || groups > 65536 || groups & (groups - 1)) return 0;
    for (uint32_t n = 0, i = number >> 7; n < groups; n++, i++) {
        uint8_t g[0x110]; if (!peek(all + size_t(i & (groups - 1)) * sizeof g, g, sizeof g)) return 0;
        bool room = false;
        for (int k = 0; k < 16; k++) { room |= g[k] == 0x80; if (g[k] != (number & 0x7F) || at<uint32_t>(g, 16 + k * 16) != number) continue;
            uint32_t title = 0; memcpy(&record, g + 24 + k * 16, 8); return peek(record + kTitle, &title, 4) ? title : 0; }
        if (room) return 0;
    }
    return 0;
}
uint32_t progressTitle(uint32_t number) {         // the same from the progress page
    const uint8_t *root = nullptr, *all = nullptr; uint32_t groups = 0; if (!g_progress || !number || !peek(g_base + kProgress, &root, 8) || !peek(root + 0x10, &groups, 4) || !peek(root + 0x18, &all, 8) || !groups || groups > 65536 || groups & (groups - 1)) return 0;
    for (uint32_t n = 0, i = number >> 7; n < groups; n++, i++) {
        uint8_t g[0x490]; if (!peek(all + size_t(i & (groups - 1)) * sizeof g, g, sizeof g)) return 0;
        bool room = false;
        for (int k = 0; k < 16; k++) { room |= g[k] == 0x80; if (g[k] == (number & 0x7F) && at<uint32_t>(g, 16 + k * 0x48) == number) return at<uint32_t>(g, 16 + k * 0x48 + 0x20); }
        if (room) return 0;
    }
    return 0;
}
std::string iconName(const uint8_t* icon) {       // what the game calls it when the mouse is on it
    const uint32_t number = at<uint32_t>(icon, kIconName); std::string s = gameText(titleOf(number)); if (s.empty()) s = gameText(number); if (s.empty()) s = gameText(progressTitle(number));
    constexpr char kKind[] = "Mission Blip: "; if (!s.compare(0, sizeof kKind - 1, kKind)) s.erase(0, sizeof kKind - 1);      // only the name, not what kind of place it is
    return s;
}
uint32_t streetText(uint32_t code) {
    size_t a = 0, b = sizeof kStreets / sizeof *kStreets; while (a < b) { const size_t m = (a + b) / 2; if (kStreets[m].code < code) a = m + 1; else b = m; }
    return code && a < sizeof kStreets / sizeof *kStreets && kStreets[a].code == code ? kStreets[a].text : 0;
}
uint32_t streetAt(float x, float y) {             // the text of the nearest street, 0 when there is none near or the roads there are not loaded
    const uint8_t* roads = at<const uint8_t*>(g_base, kPathfind); if (!roads) return 0;
    std::vector<uint8_t> v; float best = kStreetNear; uint32_t street = 0;
    for (uint32_t r = 0; r <= kMaxRegion; r++) {
        const uint8_t* reg = at<const uint8_t*>(roads, 0xC30 + r * 8); uint8_t head[10]; if (!reg || !peek(reg, head, sizeof head)) continue;
        const uint32_t n = at<uint16_t>(head, 8); v.resize(n * 0x34); if (!n || !peek(at<const void*>(head, 0), v.data(), v.size())) continue;
        for (uint32_t i = 0; i < n; i++) {
            const uint8_t* p = v.data() + i * 0x34; const float dx = at<float>(p, 0) - x, dy = at<float>(p, 4) - y; if (!(std::fabs(dx) < best && std::fabs(dy) < best)) continue;
            const float d = std::hypot(dx, dy); const uint32_t t = d < best ? streetText(at<uint32_t>(p, kNodeStreet)) : 0; if (t) { best = d; street = t; }
        }
    }
    return street;
}
// A point on the road some 30 metres from here, on the street that is nearest: a search from a place to that same place finds nothing. False: none there.
bool roadBeside(const float at3[3], float to[3]) {
    const uint8_t* roads = at<const uint8_t*>(g_base, kPathfind); if (!roads) return false;
    struct Point { float x, y, z, d; uint32_t street; }; std::vector<Point> near_; std::vector<uint8_t> v;
    for (uint32_t r = 0; r <= kMaxRegion; r++) {
        const uint8_t* reg = at<const uint8_t*>(roads, 0xC30 + r * 8); uint8_t head[10]; if (!reg || !peek(reg, head, sizeof head)) continue;
        const uint32_t n = at<uint16_t>(head, 8); v.resize(n * 0x34); if (!n || !peek(at<const void*>(head, 0), v.data(), v.size())) continue;
        for (uint32_t i = 0; i < n; i++) { const uint8_t* p = v.data() + i * 0x34; const Point q{at<float>(p, 0), at<float>(p, 4), at<float>(p, 8), std::hypot(at<float>(p, 0) - at3[0], at<float>(p, 4) - at3[1]), streetText(at<uint32_t>(p, kNodeStreet))}; if (q.d < 90 && std::fabs(q.z - at3[2]) < 12 && q.street) near_.push_back(q); }
    }
    const Point *here = nullptr, *best = nullptr; for (const Point& q : near_) if (!here || q.d < here->d) here = &q;
    for (int same = 1; same >= 0 && !best; same--) for (const Point& q : near_) if (q.d >= 25 && (!same || q.street == here->street) && (!best || q.d < best->d)) best = &q;
    if (!best) return false; to[0] = best->x; to[1] = best->y; to[2] = best->z; return true;
}

struct PlaceName { float x, y; bool icon; std::string text; uint64_t next; };      // next: when to look again, as long as there is no name
SRWLOCK g_nameLock = SRWLOCK_INIT; std::vector<PlaceName> g_placeNames;            // the lock guards the list
std::string nameOf(float x, float y, bool icon) {      // what was found before
    std::string s; AcquireSRWLockShared(&g_nameLock); for (const PlaceName& p : g_placeNames) if (p.icon == icon && std::hypot(p.x - x, p.y - y) < 1) s = p.text;
    ReleaseSRWLockShared(&g_nameLock); return s;
}
std::string findName(float x, float y, uint32_t icon) {      // icon: the game's own icon it is on, or 0
    if (!g_names) return {};
    const uint64_t now = GetTickCount64(); AcquireSRWLockShared(&g_nameLock);
    for (const PlaceName& p : g_placeNames) if (p.icon == (icon != 0) && std::hypot(p.x - x, p.y - y) < 1 && (!p.text.empty() || now < p.next)) { std::string s = p.text; ReleaseSRWLockShared(&g_nameLock); return s; }
    ReleaseSRWLockShared(&g_nameLock);
    std::string s; if (const uint8_t* i = icon ? iconOf(icon) : nullptr) s = iconName(i);
    if (s.empty()) {      // all loaded roads are looked through for that: for one place at a time, not for nine in the same frame
        static std::atomic<uint64_t> free_{0}; if (now < free_) return {};
        free_ = now + 250; s = gameText(streetAt(x, y));
    }
    AcquireSRWLockExclusive(&g_nameLock); PlaceName* found = nullptr; for (PlaceName& p : g_placeNames) if (p.icon == (icon != 0) && std::hypot(p.x - x, p.y - y) < 1) found = &p;
    if (!found) { if (g_placeNames.size() >= 64) g_placeNames.erase(g_placeNames.begin()); g_placeNames.push_back({x, y, icon != 0, {}, 0}); found = &g_placeNames.back(); }
    found->text = s; found->next = now + 2000; ReleaseSRWLockExclusive(&g_nameLock);
    if (!s.empty()) say("GpsTools: %.0f, %.0f is called %s", x, y, s.c_str());
    return s;
}
