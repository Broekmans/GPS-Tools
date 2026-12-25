// The drawings of the map's icons for the list of the open map. The game's own pictures are only on the graphics card, so they are drawn here:
// nine traced from the map, the others are signs of the fonts that come with Windows. Only GDI and no game in here, like listpaint.h.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

struct IconLook { uint32_t sprite = 0, paint = 0, back = 0; };      // icon +0x100: joaat of the picture's name; the drawing and its background, 0xBBGGRR
enum : uint32_t { kArtGun = 1, kArtHeart, kArtPawn, kArtShoe, kArtSnake, kArtCrowned, kArtMask, kArtSkull, kArtRooster, kArtEmoji = 0x80000000 };      // or a character of Segoe UI Symbol, with kArtEmoji of Segoe UI Emoji
struct IconArt { uint32_t sprite, art; };
constexpr IconArt kIconArt[] = {
    {0x66DB6F9D, kArtGun}, {0xB634C66C, kArtHeart}, {0x6A1DF6AB, kArtPawn}, {0x65FAEDAD, kArtShoe}, {0xE8780CB6, kArtCrowned},
    {0x2E52CD0F, kArtSnake}, {0x944E8C34, kArtMask}, {0x41E65AA9, kArtSkull}, {0xF31B2A2A, kArtRooster},      // San4San, criminal fronts, Final Chapter, Guardia Brothers
    {0x9AF6BE37, 0x1F48E}, {0xB3BC59B5, 0x1F48E},                                               // jewelry
    {0x93B89D7C, 0x2702 | kArtEmoji},                                                          // hair
    {0x3B82B0C7, 0x1F455}, {0x31E11456, 0x1F455}, {0xF33EC03A, 0x1F455}, {0x8FA3C7FF, 0x1F457},                        // clothes
    {0x48B01986, 0x1F6D2 | kArtEmoji}, {0x881D1193, 0x2615}, {0x849B1D6F, 0x1F354}, {0x944EC65D, 0x1F374}, {0xD78F60F5, 0x1F377}, {0x7602FCD1, 0x1F378},      // food and drinks
    {0x6A226E4E, 0x26FD}, {0x9E25E68D, 0x1F50C}, {0xC3FC38E7, 0x1F6BF}, {0x40523E2E, 0x1F3A8}, {0x81D65F88, 0x1F527}, {0xBE6BE285, 0x1F527}, {0xC5CA9293, 0x1F527}, {0xC9A8F541, 0x1F3E8},      // fuel, car wash, paint, repairs
    {0x79B23F08, 0x1F698}, {0x682549AA, 0x1F698}, {0x19352B37, 0x1F698}, {0x0F7779E7, 0x1F699}, {0x0C5C458B, 0x1F3CD}, {0x4FDC4A20, 0x1F3CD},      // cars, motorcycles
    {0x51B0943E, 0x1F3A7}, {0xB6F0D362, 0x1F381}, {0xB3A91E6D, 0x1F4B5}, {0x9386A142, 0x1F3E0}, {0x5EB74940, 0x2693 | kArtEmoji},      // electronics, gifts, cash, home
    {0x7AE756E4, 0x1F4AA}, {0x2466D4D8, 0x26F3},                                               // fitness, golf
    {0x018AF01D, 0x1F3AF}, {0xE6C0D2AA, 0x1F3AF}, {0x759B4B45, 0x1F3AF}, {0xBAFB178B, 0x1F3AF}, {0x7A9FBA11, 0x1F3AF}, {0x34CA6433, 0x1F3AF}, {0x2264ACE3, 0x1F3AF},      // shooting ranges
    {0x65AC0C8E, 0x1F3C1}, {0x306259FB, 0x1F3C1}, {0x05EAE21E, 0x1F3C1}, {0x7FEC961B, 0x1F3C1}, {0xEA1316FD, 0x1F3C1}, {0xAE979184, 0x1F3C1}, {0x9BC02FAA, 0x1F3C1},      // races
};
inline uint32_t artOf(uint32_t sprite) { for (const IconArt& a : kIconArt) if (a.sprite == sprite) return a.art; return 0; }

struct ArtPoint { float x, y; }; using ArtShape = std::vector<std::vector<ArtPoint>>;      // closed lines; inside is where they wind round
inline ArtShape drawnArt(uint32_t art) {                                                       // y down, any size
    ArtShape s; auto arc = [](std::vector<ArtPoint>& v, float cx, float cy, float r, float from, float to) { for (int i = 0; i <= 24; i++) { const float a = (from + (to - from) * i / 24) * 3.14159265f / 180; v.push_back({cx + r * std::cos(a), cy + r * std::sin(a)}); } };
    if (art == kArtGun) {
        s.push_back({{132, 142}, {398, 142}, {398, 220}, {324, 220}, {305, 282}, {214, 282}, {192, 357}, {86, 357}, {90, 325}, {128, 260}, {128, 215}, {113, 202}});
        s.push_back({{236, 220}, {222, 257}, {288, 257}, {300, 220}});
    } else if (art == kArtHeart) {
        std::vector<ArtPoint> v; arc(v, 675, 184, 70, 196, 320); v.push_back({748, 162}); arc(v, 822, 188, 74, 215, 384); v.push_back({800, 203}); v.push_back({730, 180}); v.push_back({670, 169}); s.push_back(v);
        s.push_back({{573, 204}, {630, 195}, {690, 199}, {790, 230}, {850, 241}, {925, 232}, {920, 292}, {860, 299}, {800, 291}, {690, 260}, {630, 256}, {578, 265}}); s.push_back({{654, 286}, {810, 321}, {748, 386}});
    } else if (art == kArtPawn) {
        for (ArtPoint c : {ArtPoint{1136, 235}, ArtPoint{1352, 235}, ArtPoint{1244, 330}}) { std::vector<ArtPoint> v; arc(v, c.x, c.y, 55, 0, 360); s.push_back(v); }
        std::vector<ArtPoint> v; arc(v, 1244, 235, 120, 197, 343); arc(v, 1244, 235, 95, 343, 197); s.push_back(v); s.push_back({{1231, 125}, {1257, 125}, {1257, 290}, {1231, 290}});
    } else if (art == kArtShoe) {
        s.push_back({{92, 690}, {108, 670}, {130, 692}, {160, 702}, {188, 692}, {214, 660}, {238, 670}, {206, 712}, {220, 724}, {234, 718}, {262, 684}, {292, 694}, {270, 728}, {282, 740}, {296, 734}, {318, 708}, {380, 738}, {398, 765}, {398, 786}, {92, 786}});
        s.push_back({{92, 814}, {400, 814}, {396, 836}, {386, 843}, {104, 843}, {94, 836}});
    } else if (art == kArtSnake) {                                                             // three bends, thin at the tail
        s.push_back({{340, 170}, {328, 142}, {300, 124}, {262, 113}, {225, 118}, {194, 137}, {177, 165}, {178, 190}, {193, 207}, {225, 213}, {275, 213}, {312, 221}, {330, 240}, {334, 262}, {326, 285}, {305, 306}, {332, 296}, {352, 274}, {361, 245}, {354, 215}, {335, 197}, {305, 187}, {258, 185}, {222, 184}, {209, 176}, {213, 161}, {230, 149}, {258, 146}, {285, 155}, {305, 170}});
        s.push_back({{160, 203}, {149, 220}, {152, 240}, {170, 250}, {205, 254}, {255, 258}, {290, 268}, {306, 282}, {309, 298}, {325, 280}, {326, 262}, {312, 246}, {285, 237}, {230, 232}, {185, 228}, {166, 219}});
        s.push_back({{172, 345}, {152, 332}, {149, 312}, {162, 294}, {188, 286}, {218, 293}, {255, 312}, {290, 322}, {320, 321}, {345, 315}, {328, 340}, {300, 353}, {265, 349}, {225, 330}, {195, 318}, {174, 322}});
    } else if (art == kArtCrowned) {
        std::vector<ArtPoint> v; arc(v, 660, 226, 52, 160, 325); v.push_back({722, 222}); v.push_back({745, 258}); v.push_back({785, 285}); v.push_back({834, 298}); v.push_back({730, 400}); v.push_back({650, 335}); v.push_back({618, 290}); s.push_back(v);
        s.push_back({{752, 202}, {772, 222}, {805, 246}, {846, 262}, {834, 279}, {792, 265}, {762, 240}, {746, 217}});
        s.push_back({{764, 188}, {770, 122}, {778, 122}, {793, 172}, {808, 180}, {824, 148}, {834, 148}, {836, 192}, {876, 176}, {884, 184}, {858, 244}, {815, 228}, {785, 207}});
        for (ArtPoint c : {ArtPoint{774, 112}, ArtPoint{830, 143}, ArtPoint{886, 176}}) { std::vector<ArtPoint> o; arc(o, c.x, c.y, 10, 0, 360); s.push_back(o); }
    } else if (art == kArtMask) {                                                              // the holes go round the other way
        s.push_back({{300, 150}, {340, 155}, {372, 172}, {397, 203}, {407, 245}, {404, 290}, {387, 340}, {380, 425}, {345, 437}, {300, 440}, {258, 437}, {225, 425}, {217, 340}, {201, 290}, {198, 245}, {207, 203}, {230, 172}, {262, 155}});
        s.push_back({{232, 262}, {245, 281}, {272, 281}, {291, 263}, {262, 238}, {233, 240}}); s.push_back({{373, 240}, {344, 238}, {315, 263}, {334, 281}, {361, 281}, {374, 262}}); s.push_back({{250, 340}, {267, 363}, {340, 363}, {356, 337}, {335, 311}, {275, 311}});
    } else if (art == kArtSkull) {
        s.push_back({{300, 70}, {355, 130}, {410, 190}, {440, 250}, {455, 340}, {447, 420}, {430, 445}, {345, 455}, {325, 475}, {270, 462}, {190, 440}, {165, 400}, {140, 345}, {165, 270}, {185, 190}, {240, 120}});
        s.push_back({{240, 200}, {198, 245}, {208, 330}, {232, 390}, {300, 450}, {368, 390}, {388, 330}, {394, 240}, {350, 198}, {295, 184}});
        s.push_back({{295, 206}, {342, 220}, {372, 255}, {370, 312}, {332, 325}, {315, 343}, {280, 343}, {264, 325}, {228, 312}, {222, 255}, {250, 220}}); s.push_back({{238, 293}, {262, 303}, {279, 284}, {238, 255}}); s.push_back({{360, 255}, {317, 284}, {335, 303}, {360, 293}});
        s.push_back({{235, 335}, {256, 342}, {272, 364}, {298, 371}, {328, 364}, {344, 342}, {362, 335}, {352, 374}, {328, 402}, {298, 426}, {268, 402}, {245, 374}});
    } else if (art == kArtRooster) {
        s.push_back({{295, 160}, {320, 158}, {325, 136}, {340, 152}, {350, 130}, {362, 152}, {380, 145}, {386, 170}, {412, 198}, {385, 202}, {379, 215}, {387, 250}, {410, 285}, {420, 330}, {412, 370}, {390, 400}, {350, 425}, {335, 445}, {317, 465}, {303, 440}, {298, 420}, {250, 405}, {215, 385}, {190, 365}, {170, 367}, {159, 385}, {158, 410}, {147, 385}, {152, 360}, {175, 342}, {204, 340}, {182, 325}, {155, 328}, {125, 357}, {130, 325}, {150, 300}, {180, 290}, {218, 302}, {210, 283}, {185, 265}, {155, 262}, {128, 285}, {145, 250}, {175, 232}, {215, 232}, {250, 250}, {272, 285}, {278, 315}, {290, 320}, {305, 295}, {312, 250}, {318, 205}, {330, 185}, {308, 180}});
    }
    return s;
}
inline ArtShape signArt(HDC dc, uint32_t art) {                                                // the outline of a character
    const uint32_t c = art & 0xFFFFFF; wchar_t t[2] = {wchar_t(c), 0}; int n = 1; if (c > 0xFFFF) { t[0] = wchar_t(0xD800 + ((c - 0x10000) >> 10)); t[1] = wchar_t(0xDC00 + (c & 0x3FF)); n = 2; }
    ArtShape s; HFONT f = CreateFontW(-256, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, art & kArtEmoji ? L"Segoe UI Emoji" : L"Segoe UI Symbol"); if (!f) return s;
    const HGDIOBJ old = SelectObject(dc, f); const int mode = SetBkMode(dc, TRANSPARENT); BeginPath(dc); ExtTextOutW(dc, 0, 0, 0, nullptr, t, n, nullptr); EndPath(dc); FlattenPath(dc);
    const int k = GetPath(dc, nullptr, nullptr, 0);
    if (k > 0 && k < 20000) { std::vector<POINT> p(k); std::vector<BYTE> what(k); if (GetPath(dc, p.data(), what.data(), k) == k) for (int i = 0; i < k; i++) { if (what[i] == PT_MOVETO || s.empty()) s.emplace_back(); s.back().push_back({float(p[i].x), float(p[i].y)}); } }
    AbortPath(dc); SetBkMode(dc, mode); SelectObject(dc, old); DeleteObject(f); return s;
}
// How much of each pixel the drawing covers, 0..1, in a square of size x size pixels, as large as fits and in the middle.
inline std::vector<float> artCover(HDC dc, uint32_t art, int size) {
    std::vector<float> out; const ArtShape s = art < 32 ? drawnArt(art) : signArt(dc, art); float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& l : s) for (const ArtPoint& p : l) { x0 = std::fmin(x0, p.x); x1 = std::fmax(x1, p.x); y0 = std::fmin(y0, p.y); y1 = std::fmax(y1, p.y); }
    const float most = std::fmax(x1 - x0, y1 - y0); if (s.empty() || !(most > 0) || size < 1 || size > 200) return out;
    const float k = size / most, ox = (size - (x1 - x0) * k) / 2, oy = (size - (y1 - y0) * k) / 2; out.assign(size_t(size) * size, 0); constexpr int kFine = 8; std::vector<std::pair<float, int>> cut;
    for (int row = 0; row < size * kFine; row++) {                                             // along thin lines, 8 in a pixel
        const float y = (row + 0.5f) / kFine; cut.clear();
        for (auto& l : s) for (size_t i = 0; i < l.size(); i++) { const ArtPoint &a = l[i], &b = l[(i + 1) % l.size()]; const float ya = (a.y - y0) * k + oy, yb = (b.y - y0) * k + oy; if ((ya <= y) == (yb <= y)) continue; const float xa = (a.x - x0) * k + ox, xb = (b.x - x0) * k + ox; cut.push_back({xa + (xb - xa) * (y - ya) / (yb - ya), yb > ya ? 1 : -1}); }
        std::sort(cut.begin(), cut.end()); int wind = 0;
        for (size_t i = 0; i + 1 < cut.size(); i++) { wind += cut[i].second; if (!wind) continue; const float from = std::fmax(cut[i].first, 0), to = std::fmin(cut[i + 1].first, float(size)); for (int x = int(from); x < size && x < to; x++) out[size_t(row / kFine) * size + x] += std::fmax(0, std::fmin(to, x + 1.f) - std::fmax(from, float(x))) / kFine; }
    }
    return out;
}
