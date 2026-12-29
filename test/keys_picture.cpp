// The settings window with the keys and buttons, as in the game.
#include "../src/plugin.cpp"
int main(int, char** v) {
    const int W = 760, H = 900; std::vector<uint32_t> out(W * H, 0x1F4141); Config c; int x0 = 20;
    for (int k = 0; k < 2; k++) {
        g_padPs = k == 1; ListPicture p; p.scale = 1; p.view = kViewSettings; p.say = "Restore defaults"; p.section = true; p.grip = 0; p.px = p.py = -1; if (k) c.driveKey = 'Y', c.padDrive = 7, c.padMap = 3;
        const std::vector<int> ids = settingRows(1); for (int i : ids) if (i >= kGroupRow) p.rows.push_back({kSettingGroups[i - kGroupRow].name, "", 0, false, 'h', i == kGroupRow}); else p.rows.push_back({kSettingRows[i].name, settingText(i, c).c_str(), 0, false, kSettingRows[i].kind, settingOn(i, c)});
        p.marked = k ? 5 : 3; p.help = kSettingRows[ids[p.marked]].help; if (k) p.line = "Left, right: change     Circle: map     L1 R1: tabs", p.focus = true;
        const int w = kListWidth, h = int(kPadLine + listHeight(p.rows.size(), true, p.view)); BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* bits; HDC dc = CreateCompatibleDC(nullptr); HBITMAP m = CreateDIBSection(dc, &b, 0, &bits, nullptr, 0); SelectObject(dc, m);
        uint32_t* q = static_cast<uint32_t*>(bits); paintList(dc, q, w, h, p);
        for (int y = 0; y < h && y + 20 < H; y++) for (int x = 0; x < w; x++) { uint32_t s = q[y * w + x], &d = out[(y + 20) * W + x + x0], r = 0; for (int e = 0; e < 24; e += 8) r |= std::min<uint32_t>(255, (s >> e & 0xFF) + (d >> e & 0xFF) * (255 - (s >> 24)) / 255) << e; d = r; }
        printf("%d high\n", h); x0 += w + 24;
    }
    FILE* f = fopen(v[1], "wb"); BITMAPFILEHEADER fh{0x4D42, DWORD(54 + W * H * 4), 0, 0, 54}; BITMAPINFOHEADER ih{40, W, -H, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; fwrite(&fh, 14, 1, f); fwrite(&ih, 40, 1, f); fwrite(out.data(), 4, W * H, f); fclose(f);
}
