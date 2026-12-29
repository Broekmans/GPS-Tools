// Tests on made-up road maps with the game's data layout. The game's cost and permission rules are
// replaced by simple ones: cost = length * 150 / speed, and lanesA == 0 closes a direction.
#include "../src/routefile.h"
#include "../src/router.h"
using fc::Dir;
#include "../src/along.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <map>
#include <random>
using namespace fc;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

struct Map : World {
    std::vector<Junction> J; std::vector<std::vector<Edge>> L; std::vector<Edge> E;
    uint32_t add(float x, float y, int type = 0) { Junction j{}; j.type = uint8_t(type); j.x = x; j.y = y; j.id = uint32_t(J.size()) << 16; J.push_back(j); L.push_back({}); return J.size() - 1; }
    void road(uint32_t a, uint32_t b, int oneWay = 0, int len = 0) {   // oneWay 1: only a to b
        if (!len) len = int(std::hypot(J[a].x - J[b].x, J[a].y - J[b].y));
        Edge e{}; e.length = len; e.turnMask = 0xFFFF;
        // lanesA on an edge x->y is what the backwards search needs: can you drive y -> x?
        e.target = J[b].id; e.lanesA = oneWay == 1 ? 0 : 1; L[a].push_back(e);
        e.target = J[a].id; e.lanesA = 1; L[b].push_back(e);
    }
    std::vector<std::pair<std::pair<uint32_t, uint32_t>, std::vector<Dir>>> bends;   // real courses, one way each: the map only has the length
    bool shape(uint32_t j, uint32_t i, std::vector<Dir>& p) override { for (auto& b : bends) if (b.first.first == j && b.first.second == E[J[j].firstEdge + i].target >> 16) { p = b.second; return true; } return false; }
    void finish() {
        E.clear();
        for (size_t i = 0; i < J.size(); i++) { J[i].firstEdge = E.size(); J[i].edgeCount = L[i].size(); E.insert(E.end(), L[i].begin(), L[i].end()); }
        junctions = J.data(); junctionCount = J.size(); edges = E.data(); edgeCount = E.size();
    }
    bool allowed(const Junction& a, const Junction& b, const Edge& e, bool) override { return e.lanesA && (b.type < 5 || a.type >= 5 || opened(b)); }      // small roads: 5 and up
    bool passable(const Junction&, const Edge& e) override { return e.lanesA != 0; }
    uint32_t cost(const Junction&, const Edge& e) override { return e.length * 3; }
    Dir direction(uint32_t j, uint32_t i) override {
        const Junction& a = J[j]; const Junction& b = J[E[a.firstEdge + i].target >> 16];
        float dx = b.x - a.x, dy = b.y - a.y, d = std::hypot(dx, dy); return d > 0 ? Dir{dx / d, dy / d} : Dir{1, 0};
    }
};
static bool connected(Map& m, const Route& r, uint32_t s, uint32_t g) {
    if (r.steps.empty() || r.steps[0].junction != s) return false;
    for (size_t n = 0; n < r.steps.size(); n++) {
        const Junction& j = m.J[r.steps[n].junction]; if (r.steps[n].edge >= j.edgeCount) return false;
        uint32_t t = m.E[j.firstEdge + r.steps[n].edge].target >> 16;
        if (t != (n + 1 < r.steps.size() ? r.steps[n + 1].junction : g)) return false;
    }
    return true;
}
// A staircase of short streets from (0,0) to (n,n), and one long way round with a single corner.
static void staircase(Map& m, int n, uint32_t& s, uint32_t& g) {
    std::vector<std::vector<uint32_t>> id(n + 1, std::vector<uint32_t>(n + 1));
    for (int y = 0; y <= n; y++) for (int x = 0; x <= n; x++) id[y][x] = m.add(x * 100, y * 100);
    for (int y = 0; y <= n; y++) for (int x = 0; x <= n; x++) { if (x < n) m.road(id[y][x], id[y][x + 1]); if (y < n) m.road(id[y][x], id[y + 1][x]); }
    s = id[0][0]; g = id[n][n]; m.finish();
}
int main() {
    Router R;
    { puts("grid: one corner is enough");
      Map m; uint32_t s, g; staircase(m, 8, s, g); Request q{s, g}; Route r;
      q.cornerCost = 15000; CHECK(R.find(m, q, r)); CHECK(connected(m, r, s, g));
      Stats t = R.measure(m, r); CHECK(t.sharp <= 1); CHECK(t.length == 1600); }
    { puts("a longer way with fewer corners wins, unless corners are cheap");
      Map m; // zigzag 0-1-2-3-4-5 in 100 m steps with side streets, versus a 1-corner road of 3 km
      uint32_t p[6]; for (int i = 0; i < 6; i++) p[i] = m.add(((i + 1) / 2) * 100, (i / 2) * 100);
      for (int i = 0; i < 5; i++) m.road(p[i], p[i + 1]);
      for (int i = 1; i < 5; i++) m.road(p[i], m.add(m.J[p[i]].x + 30, m.J[p[i]].y - 40));
      uint32_t a = m.add(0, 1200); m.road(p[0], a); uint32_t b = m.add(300, 1200); m.road(a, b); m.road(b, p[5]); m.road(a, m.add(-50, 1200)); m.road(b, m.add(350, 1200));
      m.finish(); Request q{p[0], p[5]}; Route r;
      q.cornerCost = 0; CHECK(R.find(m, q, r)); Stats t0 = R.measure(m, r); CHECK(t0.length == 500); CHECK(t0.sharp == 4);
      q.cornerCost = 15000; CHECK(R.find(m, q, r)); Stats t1 = R.measure(m, r); CHECK(t1.sharp == 2); CHECK(t1.length > 2000);
      printf("  shortest: %u m, %d corners. fewest corners: %u m, %d corners\n", t0.length, t0.sharp, t1.length, t1.sharp); }
    { puts("one-way streets are respected in both directions");
      Map m; uint32_t a = m.add(0, 0), b = m.add(100, 0), c = m.add(100, 100), d = m.add(0, 100);
      m.road(a, b, 1); m.road(b, c, 1); m.road(c, d, 1); m.road(d, a, 1); m.finish(); Route r; Request q{a, b};
      CHECK(R.find(m, q, r) && r.steps.size() == 1); q = {b, a}; CHECK(R.find(m, q, r) && r.steps.size() == 3); }
    { puts("banned turns: priced or forbidden");
      Map m; uint32_t a = m.add(0, 0), x = m.add(100, 0), g = m.add(100, 100), y = m.add(200, 0), z = m.add(200, 100);
      m.road(a, x); m.road(x, g); m.road(x, y); m.road(y, z); m.road(z, g); m.finish();
      m.E[m.J[a].firstEdge].turnMask = 1 << 2;   // from a, at x: only on to y (edge 2 of x)
      Request q{a, g}; Route r; q.bannedTurnsAreHard = true; CHECK(R.find(m, q, r)); CHECK(r.steps.size() == 4);
      q.bannedTurnsAreHard = false; q.bannedTurnCost = 10; CHECK(R.find(m, q, r)); CHECK(r.steps.size() == 2); }
    { puts("first and last edge rules");
      Map m; uint32_t s, g; staircase(m, 3, s, g); Request q{s, g}; Route r; q.cornerCost = 5000;
      for (uint8_t e = 0; e < 2; e++) { q.firstEdge = e; CHECK(R.find(m, q, r)); CHECK(r.steps[0].edge == e); }
      q.firstEdge = 0xFF;
      for (uint8_t e = 0; e < 2; e++) { q.lastEdges = &e; q.lastEdgeCount = 1; CHECK(R.find(m, q, r)); CHECK(r.steps.back().junction == (m.E[m.J[g].firstEdge + e].target >> 16)); } }
    { puts("no route, bad ids");
      Map m; uint32_t a = m.add(0, 0), b = m.add(1, 0), c = m.add(500, 0), d = m.add(501, 0); m.road(a, b); m.road(c, d); m.finish(); Route r;
      CHECK(!R.find(m, Request{a, c}, r)); CHECK(!R.find(m, Request{a, 999}, r)); CHECK(!R.find(m, Request{a, a}, r)); }
    { puts("labels: written and read back, also when a junction is passed twice");
      Map m; uint32_t s, g; staircase(m, 6, s, g); Request q{s, g}; q.cornerCost = 9000; Route r, r2; R.find(m, q, r);
      std::vector<Label> A(m.J.size()), B(m.J.size()); auto wipe = [&] { memset(A.data(), 0xFF, A.size() * 12); memset(B.data(), 0xFF, B.size() * 12); };
      auto same = [&](const Route& x, const Route& y) { return x.steps.size() == y.steps.size() && std::equal(x.steps.begin(), x.steps.end(), y.steps.begin(), [](Step a, Step b) { return a.junction == b.junction && a.edge == b.edge; }); };
      wipe(); CHECK(R.toLabels(r, A.data(), B.data())); CHECK(R.fromLabels(m, A.data(), B.data(), s, g, r2)); CHECK(same(r, r2));
      Map l; uint32_t a = l.add(0, 0), x = l.add(100, 0), p = l.add(200, 0), o = l.add(200, 100), n = l.add(100, 100), e = l.add(100, -100);
      l.road(a, x); l.road(x, p); l.road(p, o); l.road(o, n); l.road(n, x); l.road(x, e); l.finish();   // loop: a x p o n x e
      Route loop; loop.goal = e; loop.cost = 1; loop.steps = {{a, 0}, {x, 1}, {p, 1}, {o, 1}, {n, 1}, {x, 3}};
      A.resize(9); B.resize(9); wipe(); CHECK(connected(l, loop, a, e)); CHECK(R.toLabels(loop, A.data(), B.data())); CHECK(R.fromLabels(l, A.data(), B.data(), a, e, r2)); CHECK(same(loop, r2)); }
    { puts("labels: a road used three times");
      for (int len = 2; len < 40; len++) for (int shape = 0; shape < 4; shape++) {      // a road of junctions; up and down it between random places
        Map m; for (int i = 0; i < len + 6; i++) { m.add(i * 50, 0); if (i) m.road(i - 1, i); } m.finish();
        auto e = [&](uint32_t j, uint32_t z) { for (uint8_t i = 0; i < m.J[j].edgeCount; i++) if (m.E[m.J[j].firstEdge + i].target >> 16 == z) return i; return uint8_t(0xFF); };
        std::vector<uint32_t> turn = shape == 0 ? std::vector<uint32_t>{3, 0, uint32_t(len + 5), 2} : shape == 1 ? std::vector<uint32_t>{0, uint32_t(len + 3), 2, uint32_t(len + 5)} : shape == 2 ? std::vector<uint32_t>{2, uint32_t(len + 3), 0, uint32_t(len + 5), 1} : std::vector<uint32_t>{uint32_t(len / 2 + 2), 0, uint32_t(len + 5), uint32_t(len / 2 + 2)};
        Route r, r2; r.cost = 5; for (size_t k = 0; k + 1 < turn.size(); k++) for (uint32_t j = turn[k]; j != turn[k + 1];) { uint32_t z = turn[k + 1] > j ? j + 1 : j - 1; r.steps.push_back({j, e(j, z)}); j = z; } r.goal = turn.back();
        Router R2; std::vector<Label> A(m.J.size()), B(m.J.size()); memset(A.data(), 0xFF, A.size() * 12); memset(B.data(), 0xFF, B.size() * 12); const bool w = Router::writable(r); CHECK(R2.toLabels(r, A.data(), B.data()) == w); if (shape < 2 || shape == 3) CHECK(w); if (!w) continue;
        CHECK(R2.fromLabels(m, A.data(), B.data(), turn[0], r.goal, r2) && r2.steps.size() == r.steps.size() && std::equal(r.steps.begin(), r.steps.end(), r2.steps.begin(), [](Step x, Step y) { return x.junction == y.junction && x.edge == y.edge; })); if (shape == 2 && len == 20) puts("  also four times"); } }
    { puts("highways: zigzags and smooth ramps are free, turning round is not, and they are preferred");
      auto quick = [](Map& m, uint32_t j) { m.J[j].speedHalf = 0x4EB3; };   // 60 mph
      Map m; std::vector<uint32_t> up, down;                                 // two carriageways of short, zigzagging pieces
      for (int i = 0; i <= 100; i++) { up.push_back(m.add(i * 20, i % 2 ? 12 : 0)); down.push_back(m.add(2000 - i * 20, 40)); quick(m, up[i]); quick(m, down[i]); }
      for (int i = 0; i < 100; i++) { m.road(up[i], up[i + 1], 1); m.road(down[i], down[i + 1], 1); if (i % 5 == 2) { uint32_t x = m.add(i * 20, -30); m.road(x, up[i]); } }
      m.road(up[50], down[50], 1);                                          // gap in the median
      uint32_t a = m.add(-20, 0), b = m.add(2020, 0), c = m.add(-20, 40); quick(m, a); quick(m, b); quick(m, c); m.road(a, up[0], 1); m.road(up[100], b, 1); m.road(down[100], c, 1); m.add(0, 0); m.add(0, 0); m.finish();
      Request q{a, b}; q.cornerCost = 15000; Route r; CHECK(R.find(m, q, r)); Stats s = R.measure(m, r); CHECK(s.corners == 0); CHECK(s.highway == s.length && s.length > 2000);
      Request u{a, c}; u.cornerCost = 15000; CHECK(R.find(m, u, r)); s = R.measure(m, r); CHECK(s.corners >= 1.5f); printf("  2 km of zigzag highway: 0 corners, turning round: %.1f\n", s.corners);
      Map n; uint32_t A = n.add(0, 0), B = n.add(4000, 0), j1 = n.add(200, 0), j2 = n.add(3800, 0), h1 = n.add(200, 300), h2 = n.add(3800, 300), k1 = n.add(200, 400), k2 = n.add(3800, 400);
      quick(n, h1); quick(n, h2); n.road(A, j1); n.road(j1, j2); n.road(j2, B); n.road(j1, h1); n.road(h1, h2); n.road(h2, j2); n.road(h1, k1); n.road(h2, k2); n.add(0, 0); n.add(0, 0); n.finish();
      Request w{A, B}; w.cornerCost = 13750; CHECK(R.find(n, w, r)); CHECK(R.measure(n, r).highway == 0);
      w.streetCost = 13750 * 2 / 1000.f; CHECK(R.find(n, w, r)); s = R.measure(n, r); CHECK(s.highway == 3600 && s.corners == 4); puts("  4 corners to take 3.6 km of highway: only when highways are preferred"); }
    { Map n; uint32_t A = n.add(0, 0), B = n.add(4000, 0), j1 = n.add(200, 0), j2 = n.add(3800, 0), k1 = n.add(200, 300), k2 = n.add(3800, 300), x1 = n.add(200, -100), x2 = n.add(3800, -100);      // the straight road is the highway now
      auto quick = [](Map& m, uint32_t j) { m.J[j].speedHalf = 0x4EB3; }; quick(n, j1); quick(n, j2); n.road(A, j1); n.road(j1, j2); n.road(j2, B); n.road(j1, k1); n.road(k1, k2); n.road(k2, j2); n.road(j1, x1); n.road(j2, x2); n.finish(); Router R; Route r;
      Request w{A, B}; w.cornerCost = 13750; CHECK(R.find(n, w, r)); CHECK(R.measure(n, r).highway == 3600); w.streetCost = -13750 * 2 / 1000.f; CHECK(R.find(n, w, r)); CHECK(R.measure(n, r).highway == 0);
      Map o; uint32_t a = o.add(0, 0), b = o.add(1000, 0); quick(o, a); quick(o, b); o.road(a, b); o.finish(); Request only{a, b}; only.streetCost = w.streetCost; only.cornerCost = 13750; CHECK(R.find(o, only, r)); puts("  avoiding highways: the street beside it, but the highway when there is nothing else"); }
    { puts("a length limit is kept, with the fewest corners that fit");
      Map m; uint32_t s, g; staircase(m, 8, s, g); m.finish(); uint32_t corner = m.add(-2000, 800), far = m.add(-2000, 0); m.road(s, far); m.road(far, corner); m.road(corner, g); m.finish();
      Request q{s, g}; q.cornerCost = 15000; Route r;
      Stats old; old.corners = 15; old.length = 1600; old.drive = 4800; Stats z{}; auto all = [](const Route&) { return true; };
      for (uint32_t limit : {1500u, 1600u, 1700u, 9000u}) { const char* why = R.plan(m, q, old, limit, all, r, z); if (limit < 1600) { CHECK(why && !strcmp(why, "detour too long")); continue; } CHECK(!why && z.length <= limit && z.corners <= 1); CHECK(connected(m, r, s, g)); }
      CHECK(!strcmp(R.plan(m, q, old, 9000, [](const Route&) { return false; }, r, z), "route too long to load")); CHECK(!strcmp(R.plan(m, q, z, 9000, all, r, z), "already the best")); }
    { puts("against brute force on 400 random maps");
      std::mt19937 rng(7); int solved = 0;
      for (int t = 0; t < 400; t++) {
        Map m; int n = 7; for (int i = 0; i < n; i++) { m.add(rng() % 1000, rng() % 1000); if (t % 4 >= 2 && i % 3) m.J[i].speedHalf = 0x4EB3; }
        for (int i = 1; i < n; i++) m.road(i, rng() % i, rng() % 4 == 0);
        for (int i = 0; i < 5; i++) { uint32_t a = rng() % n, b = rng() % n; if (a != b) m.road(a, b, rng() % 4 == 0, 50 + rng() % 1500); }
        m.finish(); Request q{0, 1}; q.cornerCost = 4000; q.streetCost = t % 3 == 1 ? 7 : t % 3 == 2 ? -7 : 0; uint64_t best = ~0ull;
        std::function<void(uint32_t, uint32_t, uint64_t, std::vector<char>&)> go = [&](uint32_t j, uint32_t out, uint64_t c, std::vector<char>& used) {
            if (c >= best) return; if (j == q.start && out != ~0u) { best = c; }
            for (uint32_t i = 0; i < m.J[j].edgeCount; i++) { if (i == out) continue; const Edge& e = m.E[m.J[j].firstEdge + i]; uint32_t z = e.target >> 16;
                if (!e.lanesA || z == q.goal) continue; int k = Router::reverseEdge(m, j, e, z); if (k < 0) continue; uint32_t id = m.J[z].firstEdge + k; if (used[id]) continue;
                used[id] = 1; go(z, k, c + e.length * 3 + (q.streetCost > 0 && !(fast(m.J[j]) && fast(m.J[z])) ? uint32_t(q.streetCost * e.length) : q.streetCost < 0 && fast(m.J[j]) && fast(m.J[z]) ? uint32_t(-q.streetCost * e.length) : 0) + (out == ~0u ? 0 : uint32_t(q.cornerCost * R.corner(m, j, i, out))), used); used[id] = 0; } };
        std::vector<char> used(m.E.size()); go(q.goal, ~0u, 0, used); Route r; bool ok = R.find(m, q, r);
        CHECK(ok == (best != ~0ull)); if (ok) { solved++; CHECK(r.cost == best); CHECK(connected(m, r, 0, 1)); } }
      printf("  %d maps had a route\n", solved); }
    for (bool ordered : {false, true}) { puts(ordered ? "stops: two or three places in order, against brute force on 600 random maps" : "detours: past one or two places, against brute force on 600 random maps");
      std::mt19937 rng(11); int solved = 0, turned = 0, twice = 0, round = 0, past = 0, three = 0, cannot = 0;
      for (int t = 0; t < 600; t++) {
        Map m; int n = 6; for (int i = 0; i < n; i++) m.add(rng() % 1000, rng() % 1000);
        for (int i = 1; i < n; i++) m.road(i, rng() % i, rng() % 6 == 0);
        for (int i = 0; i < 2; i++) { uint32_t a = rng() % n, b = rng() % n; if (a != b) m.road(a, b, rng() % 4 == 0, 50 + rng() % 900); }
        m.finish(); Request q{0, 1}; q.cornerCost = 900; std::vector<uint8_t> via(m.E.size()); int marks = 1 + t % 2 + ordered; q.turns = t % 3 ? 0 : uint8_t(1 + rng() % 7); q.ordered = ordered; q.passGoal = t % 5 < 2; q.viaAll = ordered ? marks : (1 << marks) - 1; q.via = via.data();
        for (int b = 0; b < marks; b++) { uint32_t j = rng() % n, i = m.J[j].firstEdge + rng() % m.J[j].edgeCount; via[i] |= 1 << b; via[m.J[m.E[i].target >> 16].firstEdge + Router::reverseEdge(m, j, m.E[i], m.E[i].target >> 16)] |= 1 << b; }
        uint64_t best = ~0ull; std::vector<uint64_t> least(m.E.size() * 4, ~0ull);
        std::function<void(uint32_t, uint32_t, uint64_t, uint32_t)> go = [&](uint32_t j, uint32_t out, uint64_t c, uint32_t got) {
            if (c >= best) return; if (j == q.start && out != ~0u && got == q.viaAll) best = c;
            for (uint32_t i = 0; i < m.J[j].edgeCount; i++) { bool back = i == out; if (back && m.J[j].edgeCount != 1 && !((q.turns & via[m.J[j].firstEdge + i]) && !fast(m.J[j]))) continue; const Edge& e = m.E[m.J[j].firstEdge + i]; uint32_t z = e.target >> 16;
                if (!e.lanesA || (z == q.goal && !q.passGoal)) continue; int k = Router::reverseEdge(m, j, e, z); if (k < 0) continue; uint32_t id = m.J[z].firstEdge + k, g = ordered ? got : got | via[id]; while (ordered && int(g) < marks && (via[id] >> (marks - 1 - g) & 1)) g++;
                uint64_t d = c + e.length * 3 + (out == ~0u ? 0 : uint32_t(q.cornerCost * R.corner(m, j, i, out))); if (d >= least[g * m.E.size() + id]) continue; least[g * m.E.size() + id] = d; go(z, k, d, g); } };
        go(q.goal, ~0u, 0, 0); Route r; bool ok = R.find(m, q, r); CHECK(ok == (best != ~0ull)); if (!ok) continue;
        solved++; CHECK(r.cost == best); CHECK(connected(m, r, 0, 1)); uint8_t got = 0; for (size_t i = 0; i < r.steps.size(); i++) { uint8_t v = via[m.J[r.steps[i].junction].firstEdge + r.steps[i].edge]; if (!ordered) got |= v; while (ordered && got < marks && (v >> got & 1)) got++; turned += i && m.J[r.steps[i].junction].edgeCount == 1; round += i && m.J[r.steps[i].junction].edgeCount > 1 && m.E[m.J[r.steps[i].junction].firstEdge + r.steps[i].edge].target >> 16 == r.steps[i - 1].junction; } CHECK(got == q.viaAll);
        std::vector<Label> A(9), B(9); memset(A.data(), 0xFF, 108); memset(B.data(), 0xFF, 108); bool w = Router::writable(r); CHECK(R.toLabels(r, A.data(), B.data()) == w); { std::vector<int> c(9); int top = 0; for (Step x : r.steps) top = std::max(top, ++c[x.junction]); top = std::max(top, ++c[1]); three += w && top > 2; cannot += !w; CHECK(w || top > 2); } if (!w) continue;
        Route r2; CHECK(R.fromLabels(m, A.data(), B.data(), 0, 1, r2) && r2.steps.size() == r.steps.size() && std::equal(r.steps.begin(), r.steps.end(), r2.steps.begin(), [](Step x, Step y) { return x.junction == y.junction && x.edge == y.edge; })); std::vector<int> seen(9); for (Step s : r2.steps) { twice += seen[s.junction]++ == 1; past += s.junction == 1; } }
      CHECK(solved > (ordered ? 120 : 250) && turned > 20 && twice > 20 && round > 10); printf("  %d maps had a route, %d turns in a dead end, %d on the road, %d junctions passed twice, %d routes past their end\n", solved, turned, round, twice, past); CHECK(past > 5); printf("  %d with a junction three times or more, %d cannot be written\n", three, cannot); }
    { puts("two stops on one long road piece: in their order, not both at once");
      Map m; uint32_t a = m.add(0, 0), b = m.add(100, 0), c = m.add(500, 0), d = m.add(600, 0); m.road(a, b); m.road(b, c); m.road(c, d); m.finish(); Router R; std::vector<uint8_t> on, via(m.E.size());
      for (int back : {0, 1}) { float places[2][2] = {{back ? 400.f : 200.f, 3}, {back ? 200.f : 400.f, 3}}; Router::connect(m, a, d, false, on); std::fill(via.begin(), via.end(), 0); for (int i = 0; i < 2; i++) CHECK(Router::mark(m, places[i][0], places[i][1], 20, false, 1 << i, on, via) >= 0);
        Request q{a, d}; q.via = via.data(); q.viaAll = 2; q.ordered = q.passGoal = true; q.turns = 3; q.places = places; Route r; CHECK(R.find(m, q, r)); CHECK(R.measure(m, r).length == (back ? 1400u : 600u)); CHECK(Router::writable(r)); } }
    { puts("a stop in the end's own park, the next one outside it");
      Map m; uint32_t a = m.add(0, 0), b = m.add(300, 0), c = m.add(600, 0), d = m.add(900, 0), p = m.add(300, 100, 7), e = m.add(450, 100, 7), q0 = m.add(600, 100, 7), k = m.add(900, 100, 7); m.road(a, b); m.road(b, c); m.road(c, d); m.road(b, p); m.road(p, e); m.road(e, q0); m.road(q0, c); m.road(d, k); m.finish();
      Router R; std::vector<uint8_t> on, main, via(m.E.size()); Router::connect(m, a, e, false, on); CHECK(on[p] == 3 && on[q0] == 3); Router::mainRoads(m, a, false, main); CHECK(main[b] == 3 && main[d] == 3 && main[p] != 3 && main[e] != 3 && main[k] != 3);
      for (int fixed : {0, 1}) { m.open.clear(); if (fixed) Router::openUp(m, main, p); Router::connect(m, a, e, false, on); std::fill(via.begin(), via.end(), 0); CHECK(Router::mark(m, 375, 100, 20, false, 1, on, via) < 1); CHECK(Router::mark(m, 750, 0, 20, false, 2, on, via) < 1);
        Request q{a, e}; q.via = via.data(); q.viaAll = 2; q.ordered = q.passGoal = true; q.turns = 3; Route r; CHECK(R.find(m, q, r) == bool(fixed)); if (fixed) CHECK(Router::writable(r) && !m.open[k] && m.open[q0]); } m.open.clear(); }
    { puts("a route that comes close to its end before it gets there");
      Map m; uint32_t a = m.add(0, 0), b = m.add(500, 0), c = m.add(1000, 0), e = m.add(500, 30), f = m.add(500, 200); m.road(a, b); m.road(b, c); m.road(b, e); m.road(e, f); m.finish(); Router R; std::vector<uint8_t> on, via(m.E.size()); Router::connect(m, a, e, false, on); CHECK(Router::mark(m, 900, 0, 20, false, 1, on, via) < 1);
      Request q{a, e}; Route r; CHECK(R.find(m, q, r) && !Router::passes(m, r, 500, 30, 45, 150, {900, 0})); q.via = via.data(); q.viaAll = 1; q.ordered = q.passGoal = true; q.turns = 1; CHECK(R.find(m, q, r) && Router::passes(m, r, 500, 30, 45, 150, {900, 0}) && !Router::passes(m, r, 500, 100, 45, 150, {900, 0}) && !Router::passes(m, r, 500, 30, 45, 150, {200, 0})); }
    { puts("a stop on a bend: the road's real course counts, not the straight line between its ends");
      for (int loaded : {0, 1, 2}) { Map m; uint32_t a = m.add(0, 0), b = m.add(400, 0), c = m.add(800, 0), p = m.add(0, 200), q0 = m.add(400, 200), up = m.add(0, 120), up2 = m.add(400, 120);
        m.road(a, b); m.road(b, c); m.road(a, p); m.road(p, q0, 0, 620); m.road(q0, b); m.road(up, up2); m.road(a, up); m.road(up2, b); if (loaded) m.bends.push_back({{loaded == 1 ? p : q0, loaded == 1 ? q0 : p}, {}});
        std::vector<Dir> course{{0, 200}, {50, 50}, {200, 60}, {350, 50}, {400, 200}}; if (loaded == 2) std::reverse(course.begin(), course.end()); if (loaded) m.bends[0].second = course; m.finish(); Router R; std::vector<uint8_t> on, via(m.E.size());
        float al = 0; uint32_t e = 0; while (m.E[m.J[p].firstEdge + e].target >> 16 != q0) e++; const float d = Router::roadDistance(m, p, e, 200, 62, 1e9f, &al); CHECK(loaded ? d < 3 : d > 15 && d < 30); if (loaded) CHECK(std::fabs(al - 308) < 3);
        Router::connect(m, a, c, false, on); CHECK(Router::mark(m, 200, 62, 20, false, 1, on, via) < 45); for (uint32_t i = 0; i < m.E.size(); i++) CHECK(bool(via[i]) == (i == m.J[p].firstEdge + e || (m.E[i].target >> 16 == p && m.E[i].length == 620)));
        Request q{a, c}; q.via = via.data(); q.viaAll = 1; q.ordered = true; Route r; CHECK(R.find(m, q, r)); bool in = false; for (auto& s : r.steps) in |= s.junction == q0; CHECK(in);
        std::fill(via.begin(), via.end(), 0); CHECK(Router::mark(m, 200, 3, 20, false, 1, on, via) < 4); CHECK(!via[m.J[p].firstEdge + e]); } }        // a pin on the main road stays there
    { puts("a stop in a park: small roads can be left there, and only there");
      Map m; uint32_t a = m.add(0, 0), b = m.add(300, 0), c = m.add(600, 0), p = m.add(300, 200, 7), q0 = m.add(400, 300, 7), z = m.add(600, 200, 7), y = m.add(900, 0), far = m.add(300, -100, 7);
      m.road(a, b); m.road(b, c); m.road(c, y); m.road(b, p); m.road(p, q0); m.road(q0, z); m.road(z, c); m.road(b, far); m.finish(); Router R; std::vector<uint8_t> on, via; Route r;
      Router::connect(m, a, y, false, on); CHECK(on[b] == 3 && on[p] != 3 && on[z] != 3); uint32_t e[2] = {}; CHECK(Router::mark(m, 400, 290, 20, false, 1, on, via) > 200); CHECK(Router::nearestRoad(m, 400, 290, e) < 10);
      Router::openUp(m, on, e[0]); Router::openUp(m, on, e[1]); CHECK(m.open[p] && m.open[q0] && m.open[z] && !m.open[b] && !m.open[far]); Router::connect(m, a, y, false, on); CHECK(on[p] == 3 && on[z] == 3 && on[far] != 3);
      std::fill(via.begin(), via.end(), 0); CHECK(Router::mark(m, 400, 290, 20, false, 1, on, via) < 10); Request q{a, y}; q.via = via.data(); q.viaAll = 1; q.ordered = true; CHECK(R.find(m, q, r)); bool in = false; for (auto& s : r.steps) in |= s.junction == q0; CHECK(in);
      m.open.clear(); Request park{a, q0}; CHECK(R.find(m, park, r)); Request out{q0, a}; CHECK(!R.find(m, out, r)); }
    { puts("detours: the roads near a marker");
      Map m; uint32_t a = m.add(0, 0), b = m.add(500, 0), c = m.add(0, 30), d = m.add(500, 30); m.road(a, b, 1); m.road(c, d); m.road(a, c); uint32_t p1 = m.add(200, -12), p2 = m.add(300, -12); m.road(p1, p2); m.add(250, 5); m.add(250, 6); std::vector<uint8_t> via, on;
      m.finish(); Router::connect(m, a, d, false, on); CHECK(on[a] == 3 && on[c] == 3 && on[d] == 3 && on[b] == 1);
      CHECK(std::fabs(Router::mark(m, 250, -10, 5, false, 1, on, via) - 40) < 0.1f); CHECK(!via[m.J[a].firstEdge] && via[m.J[c].firstEdge] == 1 && !via[m.J[p1].firstEdge]);     // the one-way road does not lead on, the car park is not connected
      Router::connect(m, a, b, false, on); CHECK(std::fabs(Router::mark(m, 250, -10, 50, false, 2, on, via) - 10) < 0.1f); CHECK(via[m.J[a].firstEdge] == 2 && via[m.J[c].firstEdge] == 3); }
    { puts("the shortest order of the stops, by road");
      Map m; uint32_t id[6]; for (int i = 0; i < 6; i++) id[i] = m.add(i * 200.f, 0); for (int i = 0; i < 5; i++) m.road(id[i], id[i + 1]);
      const uint32_t u = m.add(400, 60, 7), v = m.add(500, 60, 7), w1 = m.add(1000, 400), x = m.add(400, 400); m.road(id[5], w1); m.road(w1, x); m.road(x, u); m.road(u, v); m.road(x, id[0], 1); m.finish();      // u and v lie beside the main road, but one has to go all the way round
      const std::vector<Dir> at{{50, 0}, {450, 62}, {300, 0}, {900, 0}, {700, 0}}; auto d = Router::roadLengths(m, at);
      CHECK(std::fabs(d[0][2] - 250) < 2 && std::fabs(d[2][0] - 250) < 2 && std::fabs(d[2][4] - 400) < 2 && d[4][1] > 1500 && d[1][4] > 1200 && d[1][1] == 0); printf("  to the park %.0f m, back %.0f m\n", d[0][1], d[1][0]); CHECK(d[1][0] < d[0][1] - 300);      // one way on the way back
      CHECK((Router::shortestOrder(d, false) == std::vector<int>{2, 4, 3, 1})); CHECK((Router::shortestOrder(d, true) == std::vector<int>{2, 3, 1, 4}));
      std::mt19937 rnd(5); for (int n = 1; n <= 7; n++) for (int go = 0; go < 20; go++) {      // against trying them all
          std::vector<std::vector<float>> r(n + 1, std::vector<float>(n + 1)); for (auto& a : r) for (float& f : a) f = float(rnd() % 1000);
          for (int keep = 0; keep < 2; keep++) { std::vector<int> o; for (int i = 1; i <= n; i++) o.push_back(i); float best = 1e9f; do if (!keep || o.back() == n) best = std::fmin(best, Router::orderLength(r, o)); while (std::next_permutation(o.begin(), o.end()));
            auto got = Router::shortestOrder(r, keep); auto s = got; std::sort(s.begin(), s.end()); CHECK(int(s.size()) == n && s[0] == 1 && s[n - 1] == n && (!keep || got.back() == n)); CHECK(std::fabs(Router::orderLength(r, got) - best) < 0.5f); } } }
    { puts("search along the route");
      std::vector<Dir> p; for (int i = 0; i <= 200; i++) p.push_back({i * 10.f, 0}); for (int i = 1; i <= 100; i++) p.push_back({2000, i * 10.f}); for (int i = 1; i <= 200; i++) p.push_back({2000 - i * 10.f, 1000});      // out, up and back
      const RouteLine l(p); CHECK(std::fabs(l.length() - 5000) < 1); Beside b = l.beside(505, -40); CHECK(std::fabs(b.off - 40) < 0.1f && std::fabs(b.along - 505) < 1); b = l.beside(1000, 900); CHECK(std::fabs(b.off - 100) < 0.1f && std::fabs(b.along - 4000) < 1);
      b = l.beside(1000, 495); CHECK(std::fabs(b.along - 1000) < 1); b = l.beside(1000, 505); CHECK(std::fabs(b.along - 1000) < 1);      // as near on the way back: the first time past it counts
      b = l.beside(500, 0, 600); CHECK(std::fabs(b.off - 100) < 0.1f && std::fabs(b.along - 600) < 1);
      const std::vector<Dir> r{{1000, 5}, {2000, 500}, {900, 1000}, {0, 1000}}; CHECK(l.turnOf(200, r) == 0 && l.turnOf(1500, r) == 1 && l.turnOf(3000, r) == 2 && l.turnOf(4500, r) == 3);
      CHECK(l.turnOf(4500, {{1000, 5}, {5000, 5000}, {0, 1000}}) == 1 && RouteLine({}).beside(1, 1).off > 1e8f && RouteLine({}).turnOf(5, {{1, 1}}) == 0);      // a stop that is not on the line yet
      std::mt19937 rnd(3); std::vector<Dir> q; Dir at{0, 0}; for (int i = 0; i < 2560; i++) { q.push_back(at); at.x += float(int(rnd() % 41) - 18); at.y += float(int(rnd() % 41) - 20); } const RouteLine z(q); auto t0 = std::chrono::steady_clock::now(); float sum = 0; for (int i = 0; i < 400; i++) sum += z.beside(float(rnd() % 6000), float(int(rnd() % 4000) - 2000)).off;
      printf("  400 places beside a line of 2560 points: %.2f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
      for (int i = 0; i < 300; i++) { const float x = float(rnd() % 6000), y = float(int(rnd() % 4000) - 2000); float least = 1e9f; for (size_t k = 0; k + 1 < q.size(); k++) { const float vx = q[k + 1].x - q[k].x, vy = q[k + 1].y - q[k].y, n = vx * vx + vy * vy; float t = n > 0 ? ((x - q[k].x) * vx + (y - q[k].y) * vy) / n : 0; t = std::fmax(0.f, std::fmin(1.f, t)); least = std::fmin(least, std::hypot(q[k].x + t * vx - x, q[k].y + t * vy - y)); } const float got = z.beside(x, y).off; CHECK(got >= least - 0.01f && got < least + 21); }      // against looking at all of it
      std::vector<std::vector<float>> d(5, std::vector<float>(5, 0.f)); auto set = [&](int a, int c, float m) { d[a][c] = m; }; set(0, 1, 1000); set(1, 2, 1000); set(0, 3, 900); set(3, 1, 900); set(1, 3, 500); set(3, 2, 600); set(0, 4, 700); set(4, 1, 700); set(1, 4, 800); set(4, 2, 800);      // the player, a stop, the end; two to choose from
      { const std::vector<float> e = extraOf(d, 2); CHECK(e.size() == 2 && std::fabs(e[0] - 100) < 0.1f && e[1] >= 0); } Detour o = leastDetour(d, 2); CHECK(o.which == 0 && o.before == 1 && std::fabs(o.extra - 100) < 0.1f); d[1][3] = d[3][2] = 1e6f; o = leastDetour(d, 2); CHECK(o.which == 1 && o.before == 0 && std::fabs(o.extra - 400) < 0.1f); for (auto& a : d) for (float& f : a) f = 1e6f; CHECK(leastDetour({{0, 9, 12}, {9, 0, 4}, {12, 4, 0}}, 1).before == 0); CHECK(leastDetour(d, 2).which == 0 || leastDetour(d, 2).which == -1); }
    { puts("fewer road points for the same line");
      typedef Router::RoadPoint P; std::vector<P> p; auto kept = [&](size_t room, float* off = nullptr) { return Router::thin(p, room, off); };
      for (int i = 0; i < 100; i++) p.push_back({i * 10.f, 0, 0, i > 0 && i < 99, true}); float off = -1; auto k = kept(100, &off); CHECK(k.size() == 100 && off == 0);
      k = kept(40, &off); CHECK(k.size() <= 40 && k.front() == 0 && k.back() == 99 && off <= 0.5f && k[1] == 1 && std::is_sorted(k.begin(), k.end())); for (size_t i = 0; i + 1 < k.size(); i++) CHECK(k[i + 1] - k[i] <= 8);      // near the player all stay
      CHECK(kept(5).size() == 100); p[50].free = false; k = kept(20); CHECK(k.size() <= 20 && std::count(k.begin(), k.end(), 50u) == 1); for (auto& q : p) q.plain = false; CHECK(kept(40).size() == 100);
      p.clear(); for (int i = 0; i < 60; i++) p.push_back({i * 10.f, 0, 0, true, true}); for (int i = 0; i < 60; i++) p.push_back({590 - i * 10.f, 0, 0, true, true}); k = kept(40); CHECK(k.size() <= 40 && (std::count(k.begin(), k.end(), 59u) || std::count(k.begin(), k.end(), 60u)));      // there and back: the far end stays
      p.clear(); for (int i = 0; i < 200; i++) p.push_back({300 * std::cos(i / 30.f), 300 * std::sin(i / 30.f), 0, true, true}); k = kept(80, &off); CHECK(k.size() <= 80 && off <= 4); printf("  a round road: 200 points to %zu, %.1f m off\n", k.size(), off);
      p.clear(); for (int i = 0; i < 20; i++) p.push_back({i * 10.f, 0, i == 10 ? 30.f : 0, true, true}); k = kept(6); CHECK(std::count(k.begin(), k.end(), 10u) == 1); }      // up counts too
    { puts("saved routes as text");
    CHECK(cleanName("  My \"round\"\\ | 2\r\n ", 40) == "My round  2"); CHECK(cleanName("\n \"", 40).empty()); CHECK(cleanName("Caf\xC3\xA9", 4) == "Caf" && cleanName("Caf\xC3\xA9", 5) == "Caf\xC3\xA9" && cleanName("abcdef", 3) == "abc");
      std::vector<SavedRoute> v{{"US-183 - Caf\xC3\xA9", {{-5961.25f, 3799, 12.5f, false}, {1574, -357, 5, true}}}, {"One", {{1, 2, 3, true}}}}; auto w = parseRoutes(routesText(v), 9); CHECK(w.size() == 2 && w[0].name == v[0].name && sameRoute(w[0], v[0]) && w[0].places[0].z == 12.5f && !w[0].places[0].icon && w[0].places[1].icon && w[1].places.size() == 1);
      w = parseRoutes("\xEF\xBB\xBF# note\n1, 2, 3\nroute:   Mine  \n 5,6 , 7 ,  icon\nrubbish\n1, 2\nnan, 1, 1\n1e9, 0, 0\n8, 9, 10\nroute: Empty\nroute:\n1,1,1", 9); CHECK(w.size() == 2 && w[0].name == "Mine" && w[0].places.size() == 2 && w[0].places[0].icon && w[0].places[1].y == 9 && w[1].name == "Route");
      std::string t = "route: long\n"; for (int i = 0; i < 20; i++) t += std::to_string(i) + ", 0, 0\n"; CHECK(parseRoutes(t, 9)[0].places.size() == 9 && parseRoutes("", 9).empty());
      CHECK(!sameRoute(v[0], v[1])); SavedRoute b = v[0]; b.places[1].x += 1; CHECK(sameRoute(v[0], b)); b.places[1].x += 5; CHECK(!sameRoute(v[0], b)); CHECK(routeName("A", "B", 1) == "A - B" && routeName("", "B", 1) == "B" && routeName("A", "", 1) == "A" && routeName("A", "A", 1) == "A" && routeName("", "", 3) == "Route 3"); }
    { puts("speed: 62,500 junctions, corner to corner");
      Map m; uint32_t s, g; staircase(m, 249, s, g); Request q{s, g}; q.cornerCost = 15000; Route r;
      R.find(m, q, r);
      auto t = std::chrono::steady_clock::now(); CHECK(R.find(m, q, r)); 
      printf("  %.1f ms, %zu edges in the map\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(), m.E.size()); }
    printf(fails ? "%d checks FAILED\n" : "all checks passed\n", fails); return fails != 0;
}
