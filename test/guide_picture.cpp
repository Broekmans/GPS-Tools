// Draws the steps of the tutorial into a picture: guide_picture.exe <out.bmp>. Above with the mouse and the keyboard, below with controllers.
#include "../src/guide.h"
#include <cstdio>
int main(int, char** v) {
    const float s = 1.15f; const int w = int(kGuideWide * s), h = int(kGuideHigh * s), W = 5 * (w + 16) + 16, H = 3 * (h + 16) + 16; std::vector<uint32_t> out(W * H, 0x7D93A8); int bad = 0;
    for (int k = 0; k < 15; k++) {
        GuidePicture p; p.scale = s; GuideInfo& i = p.is; i.step = k % 5; i.style = k < 5 ? 2 : k < 10 ? 1 : 0; i.pad = k >= 5; i.ps = k >= 10; i.stop = "T"; i.drive = k == 2 ? "B" : "Num Enter"; if (k < 2) i.drive = "B"; i.hold = k >= 10; i.first = i.ps ? "L3" : "LS"; i.second = i.ps ? "Cross" : "A"; i.window = i.ps ? "L3" : "LS"; if (k == 7) i.first = ""; if (k == 12) i.drive = "";
        if (k == 1) { p.next = 1; p.px = int(330 * s); p.py = int(285 * s); } if (k == 2) p.prev = 1; if (k == 3) p.next = 2;
        BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* bits; HDC dc = CreateCompatibleDC(nullptr); SelectObject(dc, CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0)); auto* q = static_cast<uint32_t*>(bits); paintGuide(dc, q, w, h, p);
        const int x0 = 16 + k % 5 * (w + 16), y0 = 16 + k / 5 * (h + 16); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint32_t a = q[y * w + x], &d = out[(y + y0) * W + x + x0], r = 0; for (int c = 0; c < 24; c += 8) r |= std::min<uint32_t>(255, (a >> c & 0xFF) + (d >> c & 0xFF) * (255 - (a >> 24)) / 255) << c; d = r; }
    }
    // Every text has to fit: two lines in 368 wide.
    HDC dc = CreateCompatibleDC(nullptr); HFONT f = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); SelectObject(dc, f);
    for (int m = 0; m < 640; m++) { GuideInfo i; i.step = m / 128; i.pad = m & 4; i.ps = m & 8; i.hold = m & 16; if (m & 64) i.window = "View"; if (m & 32) { i.stop = "Num Enter"; i.drive = "B"; i.first = "LS"; i.second = "A"; } const std::string t = guideText(i).body; RECT r{0, 0, kGuideWide - 2 * kGuideEdge, 0}; DrawTextA(dc, t.c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK); if (r.bottom > 46 || r.right > kGuideWide - 2 * kGuideEdge) { bad++; printf("too long: %s\n", t.c_str()); } }
    for (int y = 0; y < kGuideHigh; y++) for (int x = 0; x < kGuideWide; x++) { const int g = guideSpot(float(x), float(y)); if (g != kOnNothing && g != kOnNext && g != kOnPrev) bad++; }
    printf("%d wrong\n", bad);
    FILE* o = fopen(v[1], "wb"); BITMAPFILEHEADER fh{0x4D42, DWORD(54 + W * H * 4), 0, 0, 54}; BITMAPINFOHEADER ih{40, W, -H, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; fwrite(&fh, 14, 1, o); fwrite(&ih, 40, 1, o); fwrite(out.data(), 4, W * H, o); fclose(o); return bad;
}
