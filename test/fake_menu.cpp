// Stand-in for vise-menu.asi: keeps the rows it is given, so the harness can press them.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
struct Row { char label[80]; char kind; float v, lo, hi, step; void* cb; void* user; bool used; };
extern "C" { __declspec(dllexport) Row fake_rows[40]; __declspec(dllexport) int fake_pages, fake_headings, fake_long; __declspec(dllexport) char fake_text[8][130]; }
static int add(const char* l, char k, float v, float lo, float hi, float st, void* cb, void* u, uint64_t* h) { for (int i = 0; i < 40; i++) if (!fake_rows[i].used) { Row& r = fake_rows[i]; strncpy(r.label, l, 79); r.kind = k; r.v = v; r.lo = lo; r.hi = hi; r.step = st; r.cb = cb; r.user = u; r.used = true; *h = i + 1; return 0; } return 5; }
static bool fits(const char* title, const char* about) { bool ok = title && strlen(title) < 80 && (!about || strlen(about) < 240); if (!ok) fake_long++; return ok; }
static int heading(const char*, const char* text, uint64_t* h) { if (!fits(text, nullptr)) return 1; printf("  heading: %s\n", text); fflush(stdout); fake_headings++; static int n = 200; *h = n++; return 0; }
static int text(const char*, const char* l, const char* t, uint64_t* h) { static int n; if (!fits(l, nullptr) || n > 7) return 1; strncpy(fake_text[n], t, 129); *h = 60 + n++; return 0; }
static int sett(uint64_t h, const char* t) { if (h < 60 || h > 67) return 6; if (strlen(t) >= 120) fake_long++; strncpy(fake_text[h - 60], t, 129); return 0; }
static int page(const char*, const char* t, const char* d, uint64_t* h) { fits(t, d); printf("  page: %s\n    %s\n", t, d); fflush(stdout); fake_pages++; *h = 99; return 0; }
static int unpage(uint64_t h) { if (h != 99) return 6; fake_pages--; memset(fake_rows, 0, sizeof fake_rows); return 0; }
static int action(const char*, const char* l, const char* d, void (*c)(void*), void* u, uint64_t* h) { fits(l, d); return add(l, 'a', 0, 0, 0, 0, (void*)c, u, h); }
static int toggle(const char*, const char* l, const char* d, int v, void (*c)(void*, int), void* u, uint64_t* h) { fits(l, d); return add(l, 't', v, 0, 1, 1, (void*)c, u, h); }
static int integer(const char*, const char* l, const char* d, int v, int a, int b, int s, void (*c)(void*, int), void* u, uint64_t* h) { fits(l, d); return add(l, 'i', v, a, b, s, (void*)c, u, h); }
static int real(const char*, const char* l, const char* d, float v, float a, float b, float s, void (*c)(void*, float), void* u, uint64_t* h) { fits(l, d); return add(l, 'f', v, a, b, s, (void*)c, u, h); }
static int list(const char*, const char* l, const char* d, const char* const* o, uint32_t n, int v, void (*c)(void*, int), void* u, uint64_t* h) { fits(l, d); if (!n || n > 64 || v < 0 || v >= int(n)) return 1; for (uint32_t i = 0; i < n; i++) printf("  style: %s\n", o[i]); fflush(stdout); return add(l, 'l', v, 0, n - 1, 1, (void*)c, u, h); }
static int seti(uint64_t h, int v) { fake_rows[h - 1].v = v; return 0; }
static int setf(uint64_t h, float v) { fake_rows[h - 1].v = v; return 0; }
static int unrow(uint64_t h) { if (h >= 200) fake_headings--; else if (h && h <= 40) memset(&fake_rows[h - 1], 0, sizeof(Row)); else return 6; return 0; }
static int none() { return 0; }
static struct { uint32_t size = 0x88; uint16_t ma = 1, mi = 0; void* f[16] = {(void*)page, (void*)unpage, (void*)action, (void*)toggle, (void*)unrow, (void*)seti, (void*)none, (void*)integer, (void*)real, (void*)list, (void*)heading, (void*)seti, (void*)setf, (void*)seti, (void*)text, (void*)sett}; } table;
extern "C" __declspec(dllexport) void* vise_menu_get_ext_v1() { return &table; }
