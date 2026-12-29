// Routes random trips over the road map the plugin saved (DumpGraph=1).
//   real_map <GpsTools.graph> [CornerMetres PreferHighways MaxDetour MaxStraight [one in so many trips]]
//   real_map <GpsTools.graph> trips1..6 | detours1..6 | stops1..6      one part, to run side by side
//   real_map <GpsTools.graph> heat1..6 <areas.txt>      trips around wanted areas: lines "area <points>", then x y
#include "../src/router.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
using namespace fc;
struct Map : World {
    std::vector<Junction> J; std::vector<Edge> E; std::vector<uint32_t> C; std::vector<Dir> D; bool useLoaded = true;
    uint8_t f0 = 0;
    bool allowed(const Junction& a, const Junction& b, const Edge& e, bool lenient) override {   // lenient: as in plugin.cpp
        if (C[&e - edges] >> 31 || (opened(b) && passable(b, e))) return true;
        if (!lenient || (f0 & 2) || !(b.edgeCount >= 3 || (b.flagsC & 0x10))) return false;
        if (!(f0 & 8) || ((f0 & 4) && ((e.flags & 1) || ((a.flags30 | b.flags30) & 0x800000)))) return true;
        return e.lanesA != 0;
    }
    bool passable(const Junction& to, const Edge& e) override { return e.lanesA && (C[&e - edges] >> 31 || (to.flagsC & 0x1000) || (to.flags30 & 2)); }      // the marks of a small road
    uint32_t cost(const Junction&, const Edge& e) override { return C[&e - edges] & 0x7FFFFFFF; }
    Dir direction(uint32_t j, uint32_t i) override {
        uint32_t id = J[j].firstEdge + i; if (useLoaded && (D[id].x || D[id].y)) return D[id];
        const Junction& t = J[E[id].target >> 16]; float x = t.x - J[j].x, y = t.y - J[j].y, l = std::hypot(x, y); return l > 0.1f ? Dir{x / l, y / l} : Dir{1, 0};
    }
};
int main(int n, char** v) {
    const char part = n == 3 || n == 4 ? v[2][0] : 0; const int seed = part ? atoi(v[2] + (part == 'd' ? 7 : part == 'h' ? 4 : 5)) : 3, share = part ? 6 : n > 6 ? atoi(v[6]) : 1;
    const float corner = getenv("CORNER") ? atof(getenv("CORNER")) : n > 5 ? atof(v[2]) : 1250, high = getenv("HIGH") ? atof(getenv("HIGH")) : n > 5 ? atof(v[3]) : 2, detour = n > 5 ? atof(v[4]) : 2.5f, straight = n > 5 ? atof(v[5]) : 1.6f;
    FILE* f = fopen(v[1], "rb"); uint32_t h[4]; uint8_t par[0xA0], fil[0x18]; Map m; size_t ok = fread(h, 4, 4, f); ok += fread(par, 1, 0xA0, f); ok += fread(fil, 1, 0x18, f);
    m.J.resize(h[1]); m.E.resize(h[2]); m.C.resize(h[2]); m.D.resize(h[2]);
    ok += fread(m.J.data(), 0x3C, h[1], f); ok += fread(m.E.data(), 0x14, h[2], f); ok += fread(m.C.data(), 4, h[2], f); ok += fread(m.D.data(), 8, h[2], f);
    m.f0 = fil[0]; m.junctions = m.J.data(); m.junctionCount = h[1]; m.edges = m.E.data(); m.edgeCount = h[2];
    printf("%u junctions, %u edges; filter", h[1], h[2]); for (uint8_t b : fil) printf(" %02x", b); puts("");
    size_t big = 0, adj = 0, bad = 0, loaded = 0, open = 0, off = 0, cmp = 0; double len = 0, chord = 0; float x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (uint32_t j = 0; j + 2 < h[1]; j++) { const Junction& a = m.J[j]; big += a.edgeCount >= 3; x0 = std::min(x0, a.x); x1 = std::max(x1, a.x); y0 = std::min(y0, a.y); y1 = std::max(y1, a.y);
        for (int i = 0; i < a.edgeCount; i++) { uint32_t id = a.firstEdge + i; if (id >= h[2] || m.E[id].target >> 16 >= h[1]) { bad++; continue; } const Junction& b = m.J[m.E[id].target >> 16];
            adj += a.edgeCount >= 3 && b.edgeCount >= 3; open += m.C[id] >> 31; len += m.E[id].length; chord += std::hypot(a.x - b.x, a.y - b.y);
            if (m.D[id].x || m.D[id].y) { loaded++; m.useLoaded = false; Dir e = m.direction(j, i); m.useLoaded = true; cmp++; off += e.x * m.D[id].x + e.y * m.D[id].y < 0.94f; } } }
    printf("real junctions %zu, joined directly %zu, bad edges %zu, usable edges %zu\nedge length %.0f km, straight-line %.0f km; map %.0f x %.0f m\ndirections known for %zu edges; the estimate is over 20 degrees off for %zu of them\n", big, adj, bad, open, len / 1000, chord / 1000, x1 - x0, y1 - y0, loaded, off);
    std::vector<uint32_t> ends; for (uint32_t j = 0; j + 2 < h[1]; j++) if (m.J[j].edgeCount == 2 && (m.C[m.J[j].firstEdge] >> 31) && (m.C[m.J[j].firstEdge + 1] >> 31)) ends.push_back(j);
    { std::vector<int> comp(h[1], -1); std::vector<uint32_t> st; std::vector<size_t> size; for (uint32_t s0 : ends) { if (comp[s0] >= 0) continue; int c = size.size(); size.push_back(0); st = {s0}; comp[s0] = c;
          while (!st.empty()) { uint32_t j = st.back(); st.pop_back(); size[c]++; for (int i = 0; i < m.J[j].edgeCount; i++) { const Edge& e = m.E[m.J[j].firstEdge + i]; uint32_t t = e.target >> 16; if (comp[t] < 0 && m.allowed(m.J[j], m.J[t], e, true)) { comp[t] = c; st.push_back(t); } } } }
      std::sort(size.rbegin(), size.rend()); printf("separate networks among usable roads: %zu, largest %zu %zu %zu junctions\n", size.size(), size[0], size.size() > 1 ? size[1] : 0, size.size() > 2 ? size[2] : 0); }
    if (part == 'o') {      // the button "Shortest route": 9 places anywhere, and where you are. Its road lengths against the search's own
        std::mt19937 rnd(seed); double ms = 0, worst = 0, before = 0, after = 0; int far_ = 0, legs = 0, off = 0; Router R;
        for (int t = 0; t < 15; t++) {
            std::vector<Dir> p; std::vector<uint32_t> at; for (int i = 0; i < 10; i++) { at.push_back(ends[rnd() % ends.size()]); p.push_back({m.J[at[i]].x, m.J[at[i]].y}); }
            const auto t0 = std::chrono::steady_clock::now(); auto d = Router::roadLengths(m, p); auto o = Router::shortestOrder(d, false); const double z = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); ms += z; worst = std::max(worst, z);
            std::vector<int> as; for (int i = 1; i < 10; i++) as.push_back(i); const float l0 = Router::orderLength(d, as), l1 = Router::orderLength(d, o); if (l0 > 9e5f) far_++; else { before += l0; after += l1; } if (l1 > l0 + 1) puts("LONGER");
            for (int i = 0; i + 1 < 10; i++) { Request q{at[i], at[i + 1]}; q.lengthCost = 100000; Route r; if (at[i] == at[i + 1] || !R.find(m, q, r)) continue; legs++; const float l = float(R.measure(m, r).length); off += d[i][i + 1] > l * 1.02f + 60; }
        }
        printf("order: 15 lists of 9 places, %.0f ms (max %.0f); %.1f km as clicked, %.1f km in the best order; %d lists with a place no road leads to; %d of %d legs longer than the search's\n", ms / 15, worst, before / 15000, after / 15000, far_, off, legs); return 0;
    }
    if (part == 'a') {      // avoid<seed>: a place to avoid halfway on random trips. A way round within the limits has to be taken
        std::mt19937 rnd(seed); auto fits = [](const Route&) { return true; }; int n = 0, can = 0, round = 0, part_ = 0; double extra = 0, ms = 0, mx = 0;
        // random trips of 0.3 to 6 km with a place to avoid somewhere halfway on the way they take now; can it go round within the limits at all (corners for nothing)?
        while (n < 400) { const uint32_t s = ends[rnd() % ends.size()], g = ends[rnd() % ends.size()]; const float line = std::hypot(m.J[s].x - m.J[g].x, m.J[s].y - m.J[g].y); if (s == g || m.J[s].component != m.J[g].component || line > 6000 || line < 300) continue;
            Router R; Request q{s, g}; q.bannedTurnsAreHard = fil[0] & 0x10; Route r0, r1, r2; m.heat.clear(); if (!R.find(m, q, r0)) { q.lenient = true; if (!R.find(m, q, r0)) continue; } Stats a = R.measure(m, r0), z{}; q.cornerCost = 1250 * 11; q.streetCost = float(q.cornerCost) * 2 / 1000;
            const float limit = std::min(a.length * 2.5f, std::max(a.length * 1.1f, line * 1.6f)) + 200; if (R.plan(m, q, a, uint32_t(limit), fits, r1, z)) r1 = r0, z = a; if (r1.steps.size() < 8) continue;
            const Junction& mid = m.J[r1.steps[r1.steps.size() / 2].junction]; if (std::hypot(mid.x - m.J[s].x, mid.y - m.J[s].y) < 130 || std::hypot(mid.x - m.J[g].x, mid.y - m.J[g].y) < 130) continue; HeatArea c{}; c.x = mid.x; c.y = mid.y; c.r = 120; c.low[0] = c.x - c.r; c.low[1] = c.y - c.r; c.high[0] = c.x + c.r; c.high[1] = c.y + c.r; n++;
            heatMetres(m, {c}); a = R.measure(m, r0); z = R.measure(m, r1); const float room = limit + a.heat * 2.5f; Request free_ = q; free_.cornerCost = 0; free_.streetCost = 0; free_.heatCost = 100000; Stats k = a; if (R.plan(m, free_, a, uint32_t(room), fits, r2, k)) k = a; if (k.heat > 1) continue; can++;
            q.heatCost = 2500; Stats y = a; const auto t = std::chrono::steady_clock::now(); if (R.plan(m, q, a, uint32_t(room), fits, r2, y)) y = a; const double d = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); ms += d; mx = std::max(mx, d); if (y.heat < 1) round++, extra += double(y.length) - z.length; else if (y.heat < z.heat - 1) part_++; }
        printf("avoid: of %d trips %d can go round; it does in %d, partly in %d, through it in %d; %.0f m more on average, %.1f ms, max %.0f\n%s\n", n, can, round, part_, can - round - part_, extra / std::max(1, round), ms / can, mx, can - round - part_ > can / 50 ? "THROUGH IT TOO OFTEN" : "all checks passed"); return 0;
    }
    if (part == 'h') {
        std::vector<HeatArea> areas; { FILE* a = fopen(v[3], "r"); int k; while (fscanf(a, " area %d", &k) == 1) { HeatArea h{}; h.low[0] = h.low[1] = 1e9f; h.high[0] = h.high[1] = -1e9f; for (; k-- > 0;) { Dir p; if (fscanf(a, "%f %f", &p.x, &p.y) != 2) return 1; h.edge.push_back(p); h.low[0] = std::min(h.low[0], p.x); h.low[1] = std::min(h.low[1], p.y); h.high[0] = std::max(h.high[0], p.x); h.high[1] = std::max(h.high[1], p.y); } areas.push_back(h); } fclose(a); }
        { HeatArea c{}; c.x = -300; c.y = 1900; c.r = 500; c.low[0] = c.x - c.r; c.low[1] = c.y - c.r; c.high[0] = c.x + c.r; c.high[1] = c.y + c.r; areas.push_back(c); }      // and a round one in town
        Router R; std::mt19937 rnd(seed); auto inside = [&](uint32_t j) { for (auto& a : areas) if (a.has(m.J[j].x, m.J[j].y)) return true; return false; };
        const char* kind[] = {"neither end inside", "one end inside", "both inside"}; struct K { int n, crossed, clean, less, over; double was, is, lw, lz, ms, mx, build; } k[3] = {}; double worst = 0; int same = 0, tried = 0;
        for (int t = 0; t < 400; t++) {
            const HeatArea& a = areas[t % areas.size()]; const float w = a.high[0] - a.low[0], h2 = a.high[1] - a.low[1]; auto pick = [&] { for (;;) { const uint32_t j = ends[rnd() % ends.size()]; if (m.J[j].x > a.low[0] - w * 0.7f && m.J[j].x < a.high[0] + w * 0.7f && m.J[j].y > a.low[1] - h2 * 0.7f && m.J[j].y < a.high[1] + h2 * 0.7f) return j; } };
            const uint32_t s = pick(), g = pick(); if (s == g || m.J[s].component != m.J[g].component) continue; Request q{s, g}; q.bannedTurnsAreHard = fil[0] & 0x10; Route r0, r1, r2; m.heat.clear(); if (!R.find(m, q, r0)) { q.lenient = true; if (!R.find(m, q, r0)) continue; }
            q.cornerCost = uint32_t(corner * 11); q.streetCost = float(q.cornerCost) * high / 1000; const float line = std::hypot(m.J[s].x - m.J[g].x, m.J[s].y - m.J[g].y); auto fits = [](const Route&) { return true; };
            const auto t0 = std::chrono::steady_clock::now(); heatMetres(m, areas); const double tb = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); Stats a0 = R.measure(m, r0), z{}, y{};
            const float limit = std::min(a0.length * detour, std::max(a0.length * 1.1f, line * straight)) + 200; if (R.plan(m, q, a0, uint32_t(limit), fits, r1, z)) { r1 = r0; z = a0; }      // without avoiding them
            const auto t1 = std::chrono::steady_clock::now(); q.heatCost = 250; const float roomy = limit + a0.heat * 2.5f; if (R.plan(m, q, a0, uint32_t(roomy), fits, r2, y)) { r2 = r0; y = a0; } const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
            if (y.length > roomy && y.length > a0.length) puts("LIMIT BROKEN"); if (y.heat > z.heat + 1 && y.heat > a0.heat + 1) puts("WORSE"); tried++; same += z.heat < 1 && a0.heat < 1 && y.length == z.length;
            K& c = k[inside(s) + inside(g)]; c.n++; c.crossed += z.heat > 50; c.clean += z.heat > 50 && y.heat < 50; c.less += z.heat > 50 && y.heat < z.heat - 50; c.was += z.heat; c.is += y.heat; c.lw += z.length; c.lz += y.length; c.ms += ms; c.build += tb; c.mx = std::max(c.mx, ms); worst = std::max(worst, double(y.length) - z.length);
        }
        for (int i = 0; i < 3; i++) if (k[i].n) printf("%-19s %3d trips, %3d crossed an area: %3d now go round it, %3d through less of it; inside %.0f -> %.0f m, length %.0f -> %.0f m, %.0f ms (max %.0f), %.1f ms to look up the roads\n", kind[i], k[i].n, k[i].crossed, k[i].clean, k[i].less, k[i].was / k[i].n, k[i].is / k[i].n, k[i].lw / k[i].n, k[i].lz / k[i].n, k[i].ms / k[i].n, k[i].mx, k[i].build / k[i].n);
        printf("%d trips, %d did not come near an area and stayed as they were; longest detour for it %.0f m\n", tried, same, worst); return 0;
    }
    int moreHigh = 0; Router R; std::mt19937 rng(seed); const char* names[] = {"under 2 km", "2 to 6 km", "over 6 km"}; struct B { int n, better; double h0, h1, c0, c1, l0, l1, ms, mx, longest, reg; } b[3] = {}; int none = 0, split = 0, loose = 0;
    for (int t = 0; t < 6000 / share && part != 'd' && part != 's'; t++) { uint32_t s = ends[rng() % ends.size()], g = ends[rng() % ends.size()]; if (t % 3 == 0) { for (int k = 0; k < 3000 && std::hypot(m.J[s].x - m.J[g].x, m.J[s].y - m.J[g].y) > 1500; k++) g = ends[rng() % ends.size()]; }
        if (s == g) continue; if (m.J[s].component != m.J[g].component) { split++; continue; } Request q{s, g}; q.bannedTurnsAreHard = fil[0] & 0x10; Route r0, r1; if (!R.find(m, q, r0)) { q.lenient = true; if (!R.find(m, q, r0)) { none++; continue; } loose++; } Stats a = R.measure(m, r0), z{};
        auto t0 = std::chrono::steady_clock::now(); q.cornerCost = uint32_t(corner * 11); q.streetCost = float(q.cornerCost) * high / 1000; float line = std::hypot(m.J[s].x - m.J[g].x, m.J[s].y - m.J[g].y), limit = std::min(a.length * detour, std::max(a.length * 1.1f, line * straight)) + 200;
        bool got = !R.plan(m, q, a, uint32_t(limit), [](const Route&) { return true; }, r1, z); if (got && z.length > limit) puts("LIMIT BROKEN");
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); if (!got) { z = a; r1 = r0; } moreHigh += z.highway > a.highway + 10;
        std::vector<uint32_t> reg; for (auto& st : r1.steps) reg.push_back(m.J[st.junction].node & 0xFFFF); std::sort(reg.begin(), reg.end()); double rc = std::unique(reg.begin(), reg.end()) - reg.begin();
        B& k = b[a.length < 2000 ? 0 : a.length < 6000 ? 1 : 2]; k.n++; k.better += got; k.h0 += a.highway; k.h1 += z.highway; k.c0 += a.corners; k.c1 += z.corners; k.l0 += a.length; k.l1 += z.length; k.ms += ms; k.mx = std::max(k.mx, ms); k.longest = std::max(k.longest, double(z.length)); k.reg = std::max(k.reg, rc); }
    if (high < 0) printf("%d trips got more highway than the game's own route\n", moreHigh);
    for (int i = 0; i < 3; i++) if (b[i].n) printf("%-11s %4d trips, %3d%% improved: corners %.1f -> %.1f, length %.0f -> %.0f m, highway %.0f%% -> %.0f%%, longest %.0f m, regions max %.0f, %.0f ms (max %.0f)\n", names[i], b[i].n, 100 * b[i].better / b[i].n, b[i].c0 / b[i].n, b[i].c1 / b[i].n, b[i].l0 / b[i].n, b[i].l1 / b[i].n, 100 * b[i].h0 / b[i].l0, 100 * b[i].h1 / b[i].l1, b[i].longest, b[i].reg, b[i].ms / b[i].n, b[i].mx);
    { int all = 0, ok = 0, none2 = 0, thrice = 0, large = 0; double extra = 0, ms = 0, mx = 0, dist = 0, reg = 0; std::vector<double> times; std::vector<uint8_t> via;     // detours past 1 to 3 random places near the trip, as detour() in plugin.cpp
      for (int t = 0; t < 720 / share && part != 't'; t++) { uint32_t s = ends[rng() % ends.size()], g = ends[rng() % ends.size()]; for (int k = 0; k < 3000 && (s == g || m.J[s].component != m.J[g].component || std::hypot(m.J[s].x - m.J[g].x, m.J[s].y - m.J[g].y) > 5000); k++) g = ends[rng() % ends.size()];
        if (s == g || m.J[s].component != m.J[g].component) continue; const bool stops = part == 's'; float x[8], y[8]; int nm = 1 + t % (stops ? 8 : 3); float line = std::hypot(m.J[s].x - m.J[g].x, m.J[s].y - m.J[g].y);
        for (int i = 0; i < nm; i++) { uint32_t p; if (stops) do p = rng() % (h[1] - 2); while (std::hypot(m.J[p].x - (i ? x[i - 1] : m.J[s].x), m.J[p].y - (i ? y[i - 1] : m.J[s].y)) > 1500); else do p = rng() % (h[1] - 2); while (std::hypot(m.J[p].x - m.J[s].x, m.J[p].y - m.J[s].y) + std::hypot(m.J[p].x - m.J[g].x, m.J[p].y - m.J[g].y) > line * 1.5f + 1000); x[i] = m.J[p].x + int(rng() % 100) - 50; y[i] = m.J[p].y + int(rng() % 100) - 50; }
        Request q{s, g}; q.bannedTurnsAreHard = fil[0] & 0x10; Route direct, r, best; if (!R.find(m, q, direct)) { q.lenient = true; if (!R.find(m, q, direct)) continue; } all++;
        if (getenv("TURN")) R.turnRound = atof(getenv("TURN")); auto t0 = std::chrono::steady_clock::now(); q.ordered = stops; q.viaAll = stops ? nm : (1 << nm) - 1; bool got = false, tw = false; Stats z{};
        std::vector<uint8_t> on; Router::connect(m, s, g, q.lenient, on); for (float margin : {20.f, 150.f}) { via.assign(m.edgeCount, 0); for (int i = 0; i < nm; i++) dist = std::max(dist, double(Router::mark(m, x[i], y[i], margin, q.lenient, 1 << i, on, via))); q.via = via.data();
            for (int turns : {255, 0}) { q.turns = uint8_t(turns); if (!R.find(m, q, r)) continue; Stats a = R.measure(m, r); Request c = q; c.cornerCost = uint32_t(corner * 11); c.streetCost = float(c.cornerCost) * high / 1000;
                if (!R.plan(m, c, a, uint32_t(a.length * (getenv("LIMIT") ? atof(getenv("LIMIT")) : 1.5f) + 200), [](const Route& v) { return Router::writable(v); }, best, z)) got = true; else if (Router::writable(r)) { best = r; z = a; got = true; } else tw = true; if (got) break; } if (got) break; }
        double d = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); times.push_back(d); ms += d; if (stops) printf("  %d stops: %s, %.0f ms, %u m\n", nm, got ? "ok" : tw ? "a junction three times" : "no road", d, got ? z.length : 0); mx = std::max(mx, d); if (!got) { (tw ? thrice : none2)++; continue; }
        { static int rounds, trips_; static double metres, corners_, drive_, one; const float was = R.turnRound; R.turnRound = 1.5f; Stats y1 = R.measure(m, best); R.turnRound = was; rounds += R.rounds(m, best);
          Request c = q; c.cornerCost = uint32_t(corner * 11); c.streetCost = float(c.cornerCost) * high / 1000; Route r2; auto t1 = std::chrono::steady_clock::now(); R.find(m, c, r2); one += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
          trips_++; metres += z.length; corners_ += y1.corners; drive_ += y1.drive / 150; if (t % 60 >= 50 || t > 720 / share - 8) printf("ABOUT %.0f s, SUM %d trips: %.2f times round each, %.0f m, %.1f corners, %.0f s by the game; one search alone %.0f ms\n", (drive_ + 8 * corners_ + 12 * rounds) / trips_, trips_, double(rounds) / trips_, metres / trips_, corners_ / trips_, drive_ / trips_, one / trips_); }
        if (stops && best.steps.size() > 40) {      // the car a bit further on, at a junction of the line: back to it
          static int asked_, did; static double t2, worst2, more; const size_t k = 5 + rng() % 12; const uint32_t at = best.steps[k].junction; Request c = q; c.start = at; c.cornerCost = uint32_t(corner * 11); c.streetCost = float(c.cornerCost) * high / 1000; std::vector<uint8_t> v1(m.edgeCount, 0), on1; Router::connect(m, s, g, q.lenient, on1); Router::mark(m, x[0], y[0], 40, q.lenient, 1, on1, v1); c.via = v1.data();
          Route o2; auto t1 = std::chrono::steady_clock::now(); const bool yes = R.rejoin(m, c, best, m.J[at].x + 5, m.J[at].y, 40, 700, o2); const double d2 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count(); asked_++; t2 += d2; worst2 = std::max(worst2, d2);
          if (yes) { did++; Route rest = best; rest.steps.erase(rest.steps.begin(), rest.steps.begin() + long(k)); more += double(R.measure(m, o2).length) - R.measure(m, rest).length; uint32_t j = at; for (auto& st : o2.steps) { if (st.junction != j) { puts("BROKEN CHAIN"); break; } j = m.E[m.J[j].firstEdge + st.edge].target >> 16; } if (j != o2.goal || j != g) puts("WRONG END"); }
          if (t > 720 / share - 30) printf("REJOIN %d of %d, %.1f ms (max %.1f), %.0f m longer\n", did, asked_, t2 / asked_, worst2, more / std::max(1, did)); }
        ok++; extra += z.length - double(R.measure(m, direct).length); std::vector<uint32_t> v; for (auto& st : best.steps) v.push_back(m.J[st.junction].node & 0xFFFF); std::sort(v.begin(), v.end()); double n2 = std::unique(v.begin(), v.end()) - v.begin(); reg = std::max(reg, n2); large += n2 > 60; }
      std::sort(times.begin(), times.end()); if (all) printf("detour times: half within %.0f ms, 95%% within %.0f ms\n", times[all / 2], times[all * 95 / 100]);
      if (all) printf("detours: %d trips past 1 to 3 markers, %d worked, %d no road past it, %d a junction three times; %.0f m extra on average, %.0f ms (max %.0f), farthest marker from a road %.0f m, regions max %.0f\n", all, ok, none2, thrice, extra / ok, ms / all, mx, dist, reg); (void)large; }
    printf("skipped, on road networks that do not connect: %d; no route: %d; needed the looser rules: %d\n", split, none, loose);
}
