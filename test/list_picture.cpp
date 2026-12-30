// Draws the list of the open map into a picture: list_picture.exe <out.bmp>. At rest, on an X, while dragging, and on the button on a larger screen.
#include "../src/listpaint.h"
#include "../src/listgroups.h"
#include <cstdio>
int main(int, char** v) {
    const int W = 1720, H = 1700; std::vector<uint32_t> out(W * H, 0x1F4141); int x0 = 20, y0 = 20;
    for (int k = 0; k < 11; k++) {
        ListPicture p; p.scale = k == 3 ? 1440 / 1080.f : 1; p.rows = {{"1. Sycamore Ave", "420 m", 0x2ED2FF, false}, {"2. Pay 'n' Spray - Ambrosia", "1.3 km", 0x1A82FF, true}, {"Stop 3", "2.1 km", 0x3C3CF0, false}, {"Lombardi's Caf\xC3\xA9teria & Bakery of the North", "12.8 km", 0xCDE822, false}};
        const uint32_t pink = 0xD5DAFF, ink = 0x111111; if (k == 0) { p.rows[0].look = {0x66DB6F9D, ink, pink}; p.rows[1].look = {0xB634C66C, ink, pink}; p.rows[2].look = {0x65FAEDAD, ink, pink}; p.rows[3].look = {0x6A1DF6AB, ink, 0x77D777}; }
        if (k == 1) { p.rows[0].look = {0x79B23F08, 0xF9F9F9, ink}; p.rows[1].look = {0x40523E2E, ink, pink}; p.rows[3].look = {0x9386A142, ink, 0xA674FF}; }
        if (k == 2) { p.rows[0].look = {0x48B01986, ink, 0xF9E6D9}; p.rows[1].look = {0x6A226E4E, ink, 0xF9E6D9}; p.rows[2].look = {0x93B89D7C, ink, pink}; p.rows[3].look = {0x849B1D6F, ink, 0xF9E6D9}; }
        if (k == 3) { p.rows[0].look = {0x66DB6F9D, ink, pink}; p.rows[1].look = {0x9AF6BE37, ink, 0x77D777}; p.rows[2].look = {0x65AC0C8E, ink, 0xF4B69E}; p.rows[3].look = {0x51B0943E, ink, pink}; }
        if (k == 1) { p.marked = 1; p.cross = true; p.px = kListWidth - 14; p.py = kListHead + 50; }
        if (k == 0) p.grip = 1, p.px = kListWidth - 6, p.py = listHeight(4) - 6;
        if (k == 2) { p.marked = 2; p.dragging = true; p.px = 90; p.py = kListHead + 80; }
        if (k == 3) { p.button = 1; p.px = int(60 * p.scale); p.py = int((listHeight(4) - 24) * p.scale); }
        if (k == 4) x0 = 20, y0 = 390; if (k == 8) x0 = 20, y0 = 700;
        if (k == 4) p.saved = "Saved (3)", p.tab = 1, p.px = 180, p.py = listHeight(4) - 24;
        if (k == 5 || k == 6) { p.view = kViewSaved; p.saved = "Saved (3)"; p.say = k == 5 ? "Save this route" : "Already saved"; p.rows = {{"US-183 - Guardia Brothers Compound", "7 stops", 0, false}, {"Bayside Apartment", "no stops", 0, false}, {k == 6 ? "Delete? Click the X again" : "Pawn Shop - The Unknown Stuntman", "3 stops", 0, false}}; p.marked = k == 5 ? 0 : 2; p.cross = k == 6; p.px = k == 5 ? 120 : kListWidth - 18; p.py = kListHead + (k == 5 ? 16 : 80); }
        if (k < 5 || k == 7) p.back = "Round trip"; if (k == 2) p.backing = 1; if (k < 5) p.clear = k == 1 ? "Sure? Click again" : "Clear route"; if (k == 1) p.clearing = 1, p.cross = false, p.marked = -1, p.px = 270, p.py = listHeight(4) - kListTabs - 15;
        if (k == 7) { p.rows = {p.rows[3]}; p.say.clear(); p.clear = "Clear route"; }
        if (k >= 8) { p.view = kViewSettings; p.say = k == 9 ? "Sure? Click again" : "Restore defaults"; p.button = k == 9; p.rows.clear();
            struct { const char* name; const char* is; char kind; bool on; } all[kSettings] = {{"Use GPS Tools", "", 't', true}, {"Route style", "Balanced", 'c'}, {"Extra metres per corner", "1250 m", 'n'}, {"Prefer highways", "2", 'n'}, {"Longest detour", "2.5 x", 'n'}, {"Longest vs straight line", "1.6 x", 'n'}, {"Hold a key to add a stop", "", 't', false}, {"Stop key", "T", 'k'}, {"Switch key", "F11", 'k'}, {"Stop list on screen", "After the map", 'c'}, {"All stops on the minimap", "", 't', true}, {"Shortest route keeps the end", "", 't', false}, {"Route line in stop colours", "", 't', true}, {"Line in colours of the icons", "", 't', true}, {"Route on the road", "Solid line", 'c'}, {"Glow on the road", "Slight", 'c'}, {"Detour via map markers", "", 't', false}, {"Remove markers after use", "", 't', true}, {"Avoid red wanted areas", "", 't', true}, {"Stop markers while you play", "", 't', true}, {"Stop marker size", "Small", 'c'}, {"Thickness on the map", "Thicker", 'c'}, {"Dev mode", "", 't', false}, {"Outline on the map", "Thick", 'c'}, {"Demo run", "Off", 'c'}, {"Use during missions", "", 't', false}, {"Change the mission's route", "", 't', false}, {"Driving style", "Fast", 'c'}, {"Minimap on foot", "", 't', true}, {"Yeet mode", "", 't', true}};
            const unsigned open = k == 8 ? 0 : k == 9 ? 8 : ~0u; for (int i : settingRows(open)) if (i >= kGroupRow) p.rows.push_back({kSettingGroups[i - kGroupRow].name, "", 0, false, 'h', (open >> (i - kGroupRow) & 1) != 0}); else p.rows.push_back({all[i].name, all[i].is, 0, false, all[i].kind, all[i].on});
            p.button = 0; p.say = "Restore defaults"; p.marked = k == 8 ? 2 : k == 9 ? 8 : -1; if (k == 8) { p.help = kSettingGroups[0].help; p.px = 90; p.py = kListHead + 2 * kSettingRow + 14; } if (k == 9) { p.help = "How big those pins and the distance are."; p.arrow = 1; p.px = kListWidth - 20; p.py = kListHead + 8 * kSettingRow + 14; } }
        if (k == 4) p.line = "Press in and hold the left stick to use this window"; if (k == 7) { p.focus = true; p.marked = 0; p.line = "A: show     LB RB: tabs"; p.sign = "Controller is in this window     B: back to the map"; }
        const int w = int(kListWidth * p.scale), h = int((listHeight(p.rows.size(), !p.say.empty() || !p.clear.empty(), p.view) + (p.line.empty() ? 0 : kPadLine) + (p.sign.empty() ? 0 : kPadSign)) * p.scale); BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* bits; HDC dc = CreateCompatibleDC(nullptr); SelectObject(dc, CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0));
        uint32_t* q = static_cast<uint32_t*>(bits); paintList(dc, q, w, h, p);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint32_t s = q[y * w + x], &d = out[(y + y0) * W + x + x0], r = 0; for (int c = 0; c < 24; c += 8) r |= std::min<uint32_t>(255, (s >> c & 0xFF) + (d >> c & 0xFF) * (255 - (s >> 24)) / 255) << c; d = r; }
        x0 += w + 30;
    }
    { HDC dc = CreateCompatibleDC(nullptr); int n = 0; for (const IconArt& a : kIconArt) { const int size = 26, x = 20 + n % 24 * 40, y = 1600 + n / 24 * 34; n++; const auto c = artCover(dc, a.art, size); if (c.empty()) { printf("no drawing for %08X\n", a.sprite); continue; } for (int k = 0; k < size * size; k++) { const int v = int(255 * (1 - c[k])); out[(y + k / size) * W + x + k % size] = v << 16 | v << 8 | v; } } }
    FILE* f = fopen(v[1], "wb"); BITMAPFILEHEADER fh{0x4D42, DWORD(54 + W * H * 4), 0, 0, 54}; BITMAPINFOHEADER ih{40, W, -H, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; fwrite(&fh, 14, 1, f); fwrite(&ih, 40, 1, f); fwrite(out.data(), 4, W * H, f); fclose(f);
}
