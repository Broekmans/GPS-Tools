// The route on the road ahead, in the colours of its line: arrows, larger arrows, dashes or a solid line, with a glow. They are all the game's own race arrows,
// stretched for the dashes, and laid sideways for the line: every frame it gets a list of the ones to show, and forgets it after that, so nothing stays behind. The lights of the glow work the same way.
// So all of it lies in the world, behind cars and hills. The route itself comes from the GPS slot, which has all its points with their height.
// Included by plugin.cpp only, everything here runs on the tick, so never while the game is paused or the map is open.
#pragma once

constexpr uint32_t kShowMarker = 0x39FF910, kGroundAt = 0x19AFE80;       // void(const RoadMarker*); bool(const float at[4], float* z, float normal[4])
constexpr uint32_t kShownMarkers = 0x9162C08, kShownCount = 0x9162C10;   // the list the last frame was drawn with: 0xD0 bytes each, they start with the RoadMarker; 16-bit number, then its room
constexpr uint32_t kArrowKind = 0x0C5B4035;                               // joaat("MARKERTYPE_ARROW")
constexpr uint32_t kRouteCount = 0x10, kRoutePoints = 0xA0, kMostRoutePoints = 2560;      // in a GPS slot; a point is x, y, z and a width
const uint8_t kShowMarkerCode[28] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0xF2, 0x14, 0x82, 0x01, 0x84, 0xC0, 0x0F, 0x84, 0x85, 1, 0, 0, 0xE8, 0xA5, 0x69, 0x58, 0x01, 0x84};
const uint8_t kGroundAtCode[24] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x28, 0x01, 0xC4, 0xE2, 0x79, 0x18, 0x0D, 0xB9, 0x70, 0x61, 0x04, 0xC4, 0xE2, 0x79, 0x18, 0x15};

struct alignas(16) RoadMarker { float at[4], facing[4], turn[4], size[4], none[4]; uint32_t kind, colour; uint64_t zero; uint64_t noPicture; uint32_t flags, zero2; };      // turn: x, y, z in radians, done y first, then x, then z
static_assert(sizeof(RoadMarker) == 0x70 && offsetof(RoadMarker, kind) == 0x50 && offsetof(RoadMarker, noPicture) == 0x60, "marker layout");

enum { kRoadNone, kRoadArrows, kRoadLarge, kRoadDashes, kRoadLine, kRoadLooks };
struct RoadLook { float every, near_, far_, farthest, wide, long_; int lit; };                // metres; far: at a standstill, further at speed; the model is 0.66 long; lit: which ones get a light
constexpr RoadLook kRoadLook[kRoadLooks] = {{}, {20, 9, 70, 160, 1.6f, 1.9f, 1}, {9, 9, 86, 86, 2.4f, 2.85f, 1}, {8, 9, 77, 77, 0.45f, 4.6f, 1}, {3, 0, 125, 160, 0, 0, 2}};      // at most 9 at a time: the game has room for 11, also for its own
constexpr float kArrowThick = 0.21f, kLineThick = 0.05f, kLineRound = 6;                                                       // also tells ours from those of others
constexpr float kGlowStrength[4] = {0, 1.5f, 5, 15}, kGlowWide = 4, kGlowFar = 55, kGlowHigh = 0.6f; constexpr int kGlowMost = 7;      // lights: how bright, how far they reach, up to where ahead, how high above the road
constexpr float kLineGlowWide = 7, kLineGlowFar = 44, kLineGlowHigh = 2.5f, kLineGlowMore = 2;                      // under the line: higher and closer together, so it is one strip of light and not a row of pools
constexpr uint32_t kOwnTurquoise = 0xFFCDE822;                                              // of the game's own route line, 0xAABBGGRR
struct RoadArrow { float x, y, z, road, line[3], up[3], from; int k; uint32_t handle; int n; bool ground; uint64_t asked; };      // from: metres from there to the end of the route
struct { bool works; uint64_t others = 0; std::vector<RoadArrow> list; float left = 0, speed = 0, pace = 0; uint64_t at = 0; unsigned looked = 0; int look = 0; } g_arrows; uint64_t g_lightNative;      // left: metres the player has to go; pace: the speed without its jumps, for how far ahead they show

void arrowsInit() {
    g_arrows.works = !memcmp(g_base + kShowMarker, kShowMarkerCode, sizeof kShowMarkerCode) && !memcmp(g_base + kGroundAt, kGroundAtCode, sizeof kGroundAtCode);
    if (!g_arrows.works) hostLog(3, "GpsTools: the game shows its race arrows differently (or another mod changed it), no arrows on the road");
}

// What the last frame really had. Another mod may draw its own arrows on the road (GpsArrows does): then ours stay away. Seen here, so its own switch counts too.
int lastFrame() {                                 // how many of ours there were
    const uint8_t* list = at<const uint8_t*>(g_base, kShownMarkers); const uint32_t n = std::min<uint32_t>(at<uint16_t>(g_base, kShownCount), at<uint16_t>(g_base, kShownCount + 2)); int own = 0; if (!list) return 0;
    for (uint32_t i = 0; i < n; i++) {
        const RoadMarker m = at<RoadMarker>(list, size_t(i) * 0xD0); if (m.kind != kArrowKind) continue;
        if (m.size[1] == kArrowThick || m.size[1] == kLineThick) own++; else if (std::fabs(std::fabs(m.turn[0]) - 1.5708f) < 0.6f) g_arrows.others = GetTickCount64();      // only those that lie down
    }
    return own;
}

// The turn that puts an arrow flat on ground with this normal, its tip along the line.
void layDown(const float line[3], const float up[3], float turn[3]) {
    const double l = std::sqrt(double(up[0]) * up[0] + double(up[1]) * up[1] + double(up[2]) * up[2]), n[3] = {up[0] / l, up[1] / l, up[2] / l};
    double f[3]; const double along = line[0] * n[0] + line[1] * n[1] + line[2] * n[2]; double fl = 0; for (int i = 0; i < 3; i++) { f[i] = line[i] - along * n[i]; fl += f[i] * f[i]; } fl = std::sqrt(fl); for (double& v : f) v /= fl;
    const double right[3] = {f[1] * n[2] - f[2] * n[1], f[2] * n[0] - f[0] * n[2], f[0] * n[1] - f[1] * n[0]};
    const double x = std::asin(std::fmax(-1., std::fmin(1., -n[2]))), flat = std::hypot(n[0], n[1]);      // the arrow's back is its y axis, that points down
    const double z = flat > 1e-4 ? std::atan2(n[0], -n[1]) : std::atan2(right[1], right[0]);
    const double a = std::cos(z) * right[0] + std::sin(z) * right[1], b = -std::sin(z) * right[0] + std::cos(z) * right[1];      // the right side before the turns z and x
    turn[0] = float(x); turn[1] = float(std::atan2(-(-std::sin(x) * b + std::cos(x) * right[2]), a)); turn[2] = float(z);
}

bool groundAt(RoadArrow& a) {
    alignas(16) float from[4] = {a.x, a.y, a.z + 1.5f, 0}, up[8] = {}; float z = 0;
    if (!reinterpret_cast<bool (*)(const float*, float*, float*)>(g_base + kGroundAt)(from, &z, up)) return false;
    if (!(std::fabs(z - a.z) < 2) || !(up[2] > 0.6f && up[2] < 1.01f)) return false;      // something else than the road
    a.z = z; memcpy(a.up, up, 12); return true;
}

// Four times a second: where the player is on the route, and which arrows lie ahead. Each one has a fixed place, counted from the end of the
// route, so it stays put while the game takes away what has been passed.
bool placeArrows(const Player& me) {
    static std::vector<float> p; const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr;
    if (!slot || slot[kSlotType] != 4) return false;
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n > kMostRoutePoints) return false;
    p.resize(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, size_t(n) * 16);
    if (at<uint32_t>(slot, kRouteCount) != n || memcmp(p.data(), slot + kRoutePoints, 16)) return false;      // just being replaced
    std::vector<float> left(n); left[n - 1] = 0;
    for (uint32_t i = n - 1; i-- > 0;) { const float d = std::hypot(p[i * 4 + 4] - p[i * 4], p[i * 4 + 5] - p[i * 4 + 1]); if (!(d < 5000)) return false; left[i] = left[i + 1] + d; }

    float best = 30, now = -1;                    // further than that from the line: no arrows
    for (uint32_t i = 0; i + 1 < n && left[0] - left[i] < 400; i++) {
        const float *a = &p[i * 4], dx = a[4] - a[0], dy = a[5] - a[1], l = dx * dx + dy * dy; float t = l > 0 ? ((me.pos[0] - a[0]) * dx + (me.pos[1] - a[1]) * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float d = std::hypot(a[0] + t * dx - me.pos[0], a[1] + t * dy - me.pos[1]) + (left[0] - left[i]) * 0.02f; if (d < best) { best = d; now = left[i] - t * (left[i] - left[i + 1]); }
    }
    if (now < 0) return false;
    const double dt = double(me.at - g_arrows.at) / 1000; const float gone = g_arrows.left - now;
    if (dt > 0.05) g_arrows.speed = dt < 2 && gone > 0 && gone < 100 * dt ? float(gone / dt) : 0;
    g_arrows.pace += (g_arrows.speed - g_arrows.pace) * 0.3f;
    g_arrows.left = now; g_arrows.at = me.at;

    LineParts parts; AcquireSRWLockShared(&g_cfgLock); const bool colours = g_cfg.lineColours; ReleaseSRWLockShared(&g_cfgLock);
    if (colours) { std::vector<Dir> way(n); for (uint32_t i = 0; i < n; i++) way[i] = {p[i * 4], p[i * 4 + 1]}; splitLine(way, passedStops(), parts); }
    auto spot = [&](float from, float out[3]) {   // the place so many metres before the end
        uint32_t i = uint32_t(std::lower_bound(left.begin(), left.end(), from, std::greater<float>()) - left.begin()); i = i < 1 ? 1 : i > n - 1 ? n - 1 : i;      // the first point at or past it
        const float l = left[i - 1] - left[i]; float t = l > 0 ? (left[i - 1] - from) / l : 1; t = t < 0 ? 0 : t > 1 ? 1 : t;
        for (int k = 0; k < 3; k++) out[k] = p[i * 4 - 4 + k] + t * (p[i * 4 + k] - p[i * 4 - 4 + k]); return i - 1;
    };
    std::vector<RoadArrow> list; const RoadLook& look = kRoadLook[g_arrows.look]; const float reach = std::fmin(look.farthest, look.far_ + 2 * g_arrows.pace) + 25;      // 25: what is driven until the next look
    const bool solid = g_arrows.look == kRoadLine; const float back = solid ? std::fmin(left[0], now + 27) : now;      // the line goes on under the car, in the same pieces
    for (int k = int(std::ceil((now - reach) / look.every)); float(k) * look.every < back; k++) {
        const float from = float(k) * look.every; if (from < (solid ? 5 : 15)) continue;
        RoadArrow a{}; float before[3], after[3], here[3]; const uint32_t i = spot(from, here); spot(from + 3, before); spot(from - 3, after); a.from = from; a.k = k; a.x = here[0]; a.y = here[1]; a.z = a.road = here[2];
        if (solid) {                              // round corners: the middle of the route from kLineRound before to as far after
            const float wide = std::fmax(0.f, std::fmin(kLineRound, std::fmin(from, left[0] - from))); a.x = a.y = 0; for (int s = -4; s <= 4; s++) { float q[3]; spot(from + wide * s / 4, q); a.x += q[0] / 9; a.y += q[1] / 9; }
            a.z = a.road = (before[2] + 2 * here[2] + after[2]) / 4;
            if (left[0] - from < kLineRound) for (const RoadArrow& o : g_arrows.list) if (o.k == k && std::hypot(o.x - a.x, o.y - a.y) < 2.6f) { a.x = o.x; a.y = o.y; break; }      // the game took the route before it away: it stays where it was
        }
        for (int c = 0; c < 3; c++) a.line[c] = after[c] - before[c]; if (!(std::hypot(a.line[0], a.line[1]) > 1)) continue;      // it turns back here
        const float len = std::hypot(a.line[0], a.line[1]); a.up[0] = -a.line[0] * a.line[2] / len / len; a.up[1] = -a.line[1] * a.line[2] / len / len; a.up[2] = 1;      // the slope of the line, until the ground is known
        for (int c = 0; c < parts.n; c++) if (i >= parts.part[c].first) { a.handle = parts.part[c].handle; a.n = parts.part[c].n; }
        for (const RoadArrow& o : g_arrows.list) if (std::hypot(o.x - a.x, o.y - a.y) < 0.3f && std::fabs(o.z - a.z) < 3) { a.asked = o.asked; if (o.ground) { a.ground = true; a.z = o.z; memcpy(a.up, o.up, 12); } break; }
        list.push_back(a);
    }
    if (solid && !list.empty()) for (const RoadArrow& o : g_arrows.list) {          // what the game has taken off its route behind the player
        const RoadArrow& l = list.back(); if (o.k == l.k + 1 && o.from < now + 27 && std::hypot(o.x - l.x, o.y - l.y) < 4.5f) { const RoadArrow keep = o; list.push_back(keep); }
    }
    g_arrows.list = std::move(list); return true;
}

// A light for this frame only, as the game's scripts make them.
void glow(const RoadArrow& a, uint32_t tint, float strength, float high, float wide) {
    NativeCall c{}; c.size = sizeof c; c.argCount = 7; const float place[4] = {a.x, a.y, a.z + high, 0}; memcpy(c.args, place, 16);
    c.args[2] = tint & 0xFF; c.args[3] = tint >> 8 & 0xFF; c.args[4] = tint >> 16 & 0xFF; memcpy(&c.args[5], &wide, 4); memcpy(&c.args[6], &strength, 4);
    if (g_host->callNative(g_host->ctx, g_lightNative, &c)) { g_lightNative = 0; fault("GpsTools: the game refuses the lights, no glow on the road"); }
}
// The solid line: the arrow on its side, its two arms along the road. Its outline, seen from above with the tip up: (0, 0.336) (0.4985, 0.064) (0.4985, -0.325)
// (0, -0.054) and the mirror image, so it is a strip with straight ends and a small bend in the middle, and strips of any length join. The bend goes with the curve.
constexpr float kStripWide = 0.3f, kStripScale = kStripWide / 0.39f, kStripBend = 0.271f * kStripScale, kStripEnds = 0.1305f * kStripScale, kStripLong = 0.997f; constexpr int kStripMost = 9, kStripSteps = 8;
struct Strip { const RoadArrow *far_, *near_; float ends[2][3], up[3], side, lift; };      // side: 1 the bend goes to the left of who drives along
struct StripMaker {
    const std::vector<RoadArrow>& list; float left, offset; Strip out[kStripMost]; int n = 0;
    const RoadArrow* point(int k) const { const int i = k - list.front().k; return i >= 0 && i < int(list.size()) && list[i].k == k ? &list[i] : nullptr; }
    float height(const RoadArrow& a) const { return a.ground ? a.z : a.road + offset; }
    void add(int from, int steps) {               // from the near end, steps of 3 m; in halves when it does not fit the road
        if (n >= kStripMost) return;
        const RoadArrow *a = point(from), *b = point(from - steps); bool all = a && b; const float len = float(steps);
        if (b && b->from > left) return;          // behind the player
        if (!all && steps == 1) return;
        float to[3] = {}, side = 0, off = 0, sharp = 0, high = 0, low = 0; if (all) {
            for (int k = 0; k < 3; k++) to[k] = k < 2 ? (k ? b->y - a->y : b->x - a->x) : height(*b) - height(*a); const float l = std::hypot(to[0], to[1]); if (!(l > 0.5f * 3 * len)) all = steps > 1 ? false : l > 0.5f;
            float across[kStripSteps] = {}; if (l > 0.5f) for (int i = 1; i < steps; i++) { const RoadArrow* q = point(from - i); if (!q || q->handle != a->handle || q->n != a->n) { all = false; break; } const float dx = q->x - a->x, dy = q->y - a->y, u = (dx * to[0] + dy * to[1]) / l / l; across[i] = (dy * to[0] - dx * to[1]) / l; side += across[i]; const float dz = height(*q) - height(*a) - u * to[2]; high = std::fmax(high, dz); low = std::fmin(low, dz); }
            side = side >= 0 ? 1.f : -1.f; if (steps == 1) { const RoadArrow *c = point(from + 1), *d = point(from - 2); if (c && d) side = (d->x - c->x) * (a->y - c->y) - (d->y - c->y) * (a->x - c->x) < 0 ? -1.f : 1.f; }
            for (int i = 1; i < steps; i++) { const float more = across[i] * side - kStripBend * (1 - std::fabs(2.f * i / steps - 1)); off = std::fmax(off, std::fabs(more)); sharp = std::fmax(sharp, more); }
        }
        if (steps > 1 && (!all || off > 0.25f || (steps <= 2 && sharp > 0.1f) || high > 0.08f || low < -0.15f)) { add(from, steps / 2); add(from - steps / 2, steps - steps / 2); return; }
        if (!all) return;
        for (int i = 0; i <= steps; i++) if (const RoadArrow* q = point(from - i)) if (!q->asked) return;      // its turn comes in a frame or two
        Strip t{}; t.far_ = b; t.near_ = a; t.side = side; t.lift = high; const float ends[2][3] = {{a->x, a->y, height(*a)}, {b->x, b->y, height(*b)}}; memcpy(t.ends, ends, sizeof ends);
        if (a->from > left) {                     // it begins under the car
            int k = from; while (k - 1 > from - steps && point(k - 1)->from > left) k--; const RoadArrow *p = point(k), *q = point(k - 1); const float u = (p->from - left) / (p->from - q->from);
            t.ends[0][0] = p->x + u * (q->x - p->x); t.ends[0][1] = p->y + u * (q->y - p->y); t.ends[0][2] = height(*p) + u * (height(*q) - height(*p));
            if (left - b->from < 0.7f) return;
        }
        for (int k = 0; k < 3; k++) t.up[k] = a->up[k] + b->up[k]; out[n++] = t;
    }
};
int layStrips(float left, float reach) {
    const std::vector<RoadArrow>& list = g_arrows.list; if (list.size() < 2) return 0; float offset = 0; int known = 0; for (const RoadArrow& a : list) if (a.ground) { offset += a.z - a.road; known++; }
    StripMaker m{list, left, known ? offset / known : 0.f}; const int top = list.back().k, low = list.front().k;
    for (int c = int(std::floor(float(top - 1) / kStripSteps)); c >= 0 && (c + 1) * kStripSteps > low && m.n < kStripMost; c--) { const int from = std::min(top, (c + 1) * kStripSteps), to = std::max(low, c * kStripSteps); if (from > to) m.add(from, from - to); }      // always cut at the same places, so nothing moves
    const auto show = reinterpret_cast<void (*)(const RoadMarker*)>(g_base + kShowMarker); int shown = 0;
    for (int i = 0; i < m.n; i++) {
        const Strip& t = m.out[i]; const float dx = t.ends[1][0] - t.ends[0][0], dy = t.ends[1][1] - t.ends[0][1], dz = t.ends[1][2] - t.ends[0][2], flat = std::hypot(dx, dy); if (!(flat > 0.3f)) continue;
        const float ahead = left - (t.far_->from + std::fmin(t.near_->from, left)) / 2, seen = std::fmin(1.f, (reach - ahead) / 25); if (!(seen > 0.02f)) continue;
        const float ul = std::sqrt(t.up[0] * t.up[0] + t.up[1] * t.up[1] + t.up[2] * t.up[2]); float up[3] = {t.up[0] / ul, t.up[1] / ul, t.up[2] / ul};      // the road's normal, square to the strip
        const float l = std::sqrt(flat * flat + dz * dz), f[3] = {dx / l, dy / l, dz / l}, along = up[0] * f[0] + up[1] * f[1] + up[2] * f[2]; float nl = 0; for (int k = 0; k < 3; k++) { up[k] -= along * f[k]; nl += up[k] * up[k]; } nl = std::sqrt(nl); for (float& v : up) v /= nl;
        const float tip[3] = {(up[1] * f[2] - up[2] * f[1]) * t.side, (up[2] * f[0] - up[0] * f[2]) * t.side, (up[0] * f[1] - up[1] * f[0]) * t.side};
        RoadMarker r{}; layDown(tip, up, r.turn); for (int k = 0; k < 3; k++) r.at[k] = (t.ends[0][k] + t.ends[1][k]) / 2 + tip[k] * kStripEnds + up[k] * (0.05f + t.lift);
        r.size[0] = r.size[3] = l / kStripLong; r.size[1] = kLineThick; r.size[2] = kStripScale; r.kind = kArrowKind; const uint32_t c = tintOf(t.near_->handle, t.near_->n); r.colour = ((c ? c : kOwnTurquoise) & 0xFFFFFF) | uint32_t(seen * 255) << 24; r.noPicture = 0xFFFFFFFF003FFFFF;
        show(&r); shown++;
    }
    return shown;
}

void arrowsTick() {
    if (!g_arrows.works) return;
    AcquireSRWLockShared(&g_cfgLock); const int chosen = g_cfg.arrows, glowing = g_cfg.glow; const bool on = chosen && g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock);
    if (chosen != g_arrows.look) { g_arrows.look = chosen; g_arrows.list.clear(); g_arrows.looked = 0; }      // another look: at once
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    static int told = 0; static uint64_t since; const uint64_t now = GetTickCount64(); const int seenOwn = lastFrame(); const bool others = g_arrows.others && now - g_arrows.others < 2000;
    if (!on || !me.n || !me.vehicle || now - me.at > 1500 || others || scripted()) {
        since = 0; g_arrows.list.clear(); g_arrows.looked = me.n; g_arrows.speed = g_arrows.pace = 0; if (on && others && told != 2) { told = 2; say("GpsTools: another mod draws arrows on the road, ours stay away"); } return;
    }
    if (me.n != g_arrows.looked) { g_arrows.looked = me.n; if (!placeArrows(me)) g_arrows.list.clear(); }
    if (g_arrows.list.empty()) { since = 0; return; }
    const RoadLook& look = kRoadLook[g_arrows.look]; const bool line = g_arrows.look == kRoadLine;
    const float left = g_arrows.left - g_arrows.speed * std::fmin(float(now - g_arrows.at) / 1000, 0.5f), reach = std::fmin(look.farthest, look.far_ + 2 * g_arrows.pace);
    int asks = 0, lights = 0; const auto show = reinterpret_cast<void (*)(const RoadMarker*)>(g_base + kShowMarker);
    for (size_t i = g_arrows.list.size(); i-- > 0;) {                               // the nearest first
        RoadArrow& a = g_arrows.list[i]; const float ahead = left - a.from; if (ahead < (line ? -30 : look.near_) || ahead > (line ? reach + 25 : reach)) continue;
        if (!a.ground && asks < (line ? 6 : 3) && now - a.asked > 400) { asks++; a.asked = now; a.ground = groundAt(a); }      // the road there may not be loaded yet
        if (!a.asked) continue;                   // its turn comes next frame, better than one frame at the wrong height
        const float seen = std::fmin(1.f, std::fmin((ahead - look.near_) / 6, (reach - ahead) / 20)); if (!line && !(seen > 0.02f)) continue;
        const uint32_t own = tintOf(a.handle, a.n), tint = own ? own : kOwnTurquoise;
        const float first = line ? 2 : 5, last = line ? kLineGlowFar : kGlowFar;
        if (glowing && g_lightNative && ahead > first && ahead < last && a.k % look.lit == 0 && lights < kGlowMost) { lights++; glow(a, tint, kGlowStrength[glowing] * (line ? kLineGlowMore : 1) * std::fmin(1.f, std::fmin((ahead - first) / 6, (last - ahead) / 10)), line ? kLineGlowHigh : kGlowHigh, line ? kLineGlowWide : kGlowWide); }
        if (line) continue;
        RoadMarker m{}; m.at[0] = a.x; m.at[1] = a.y; m.at[2] = a.z + (a.ground ? 0.03f : 0.08f); layDown(a.line, a.up, m.turn);
        m.size[0] = m.size[3] = look.wide; m.size[1] = kArrowThick; m.size[2] = look.long_; m.kind = kArrowKind; m.colour = (tint & 0xFFFFFF) | uint32_t(seen * 255) << 24; m.noPicture = 0xFFFFFFFF003FFFFF;
        show(&m);
    }
    const int strips = line ? layStrips(left, reach) : 0; static int toldLook = -1; if (toldLook != g_arrows.look) { toldLook = g_arrows.look; say("GpsTools: look on the road %d, glow %d, %d lights, %d strips", g_arrows.look, glowing, lights, strips); }
    if (seenOwn) since = 0; else if (!since) since = now;
    if (seenOwn && told != 1) { told = 1; const RoadArrow& a = g_arrows.list.front(); int ground = 0; for (const RoadArrow& o : g_arrows.list) ground += o.ground; say("GpsTools: %d arrows on the road, %.0f m to go, %d of %zu on known ground, one at %.1f %.1f %.2f", seenOwn, left, ground, g_arrows.list.size(), a.x, a.y, a.z); }
    else if (since && told != 3 && now - since > 8000) { told = 3; say("GpsTools: the game does not show the arrows on the road"); }
}
