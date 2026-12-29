// Auto drive: the game's own, which it only offers with the cinematic camera. The button in the window on the map asks for it (g_drive), and once the map is closed
// scripts/gps_tools_ui.luau switches it on: "gps_tools:drive", "1" twice a second while it is wanted ("2": and fast), "0" when it is not any more. When it ends there, or cannot
// begin, the script says so with "gps_tools:driven". Without word from here the script stops by itself. Nothing of the route is changed for it.
// Included by plugin.cpp only, runs in the tick.
#pragma once

void onPace(void*, const Str*, const Str* text) { char s[24] = {}; if (!text || !text->p || text->n < 3 || text->n >= sizeof s) return; memcpy(s, text->p + 1, text->n - 2); const float v = float(atof(s)); if (v >= 1 && v < 150) { g_carPace = v; g_carPaceAt = GetTickCount64(); } }
std::atomic<uint64_t> g_shutAt{0};      // the script saw nobody in front of the car that stands still
void onShut(void*, const Str*, const Str*) { g_shutAt = GetTickCount64(); }
void onDriven(void*, const Str*, const Str*) { if (g_drive) { g_drive = false; say("GpsTools: auto drive ended"); } }
void driveSay(const char* word) { Str name{"gps_tools:drive", 15}, text{word, strlen(word)}; g_host->emit(g_host->ctx, &name, &text, 0); }
void demoTell(const std::string& what) { const std::string t = "\"" + what + "\""; Str name{"gps_tools:demo", 14}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0); }

float lineLeft(const float me[2]);                  // triptotal.h or demo.h
// Puts the car further along its route, with word to the script. How far it went, 0: not possible. Never past a place it still has to visit. The points come from the line of the
// route, with their height; a few in a row, so the script can take one without another car on it.
float jumpAhead(const Player& me, const std::vector<Marker>& rows, float reach) {
    const uint8_t* m = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = m ? at<const uint8_t*>(m, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return 0;
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n > kMostRoutePoints) return 0;
    std::vector<float> p(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, p.size() * 4); if (at<uint32_t>(slot, kRouteCount) != n || memcmp(p.data(), slot + kRoutePoints, 16)) return 0;
    float all = 0; for (uint32_t i = 1; i < n; i++) all += std::hypot(p[i * 4] - p[i * 4 - 4], p[i * 4 + 1] - p[i * 4 - 3]); const float left = lineLeft(me.pos); if (left < 8 || !(all < 1e6f)) return 0;
    auto point = [&](float metres, float to[4]) {      // that far ahead: x, y, z and the way the road goes
        float go = all - left + metres; for (uint32_t i = 1; i < n; i++) {
            const float *a = &p[i * 4 - 4], *b = &p[i * 4], l = std::hypot(b[0] - a[0], b[1] - a[1]); if (l < 0.01f || (go > l && i + 1 < n)) { go -= l; continue; }
            const float t = std::fmin(1.f, go / l), dx = (b[0] - a[0]) / l, dy = (b[1] - a[1]) / l; to[0] = a[0] + t * (b[0] - a[0]) + dy * 2.5f; to[1] = a[1] + t * (b[1] - a[1]) - dx * 2.5f; to[2] = a[2] + t * (b[2] - a[2]); to[3] = std::atan2(-dx, dy); return true;      // the right-hand lane
        } return false; };
    float to[4], far_ = 8; auto near_ = [&](const Marker& r, const float* q) { return std::hypot(r.x - q[0], r.y - q[1]) < 35; };
    for (bool place = false; far_ < std::fmin(reach, left - 1) && !place; far_ += 6) { if (!point(far_, to)) return 0; for (const Marker& r : rows) place |= near_(r, to) && !near_(r, me.pos); }
    std::string t = "jump"; char x[80]; for (float back : {0.f, 7.f, 14.f, 21.f}) if (far_ - back >= 7 && point(far_ - back, to)) { snprintf(x, sizeof x, " %.2f %.2f %.2f %.3f", to[0], to[1], to[2], to[3]); t += x; }
    if (t.size() < 6) return 0; demoTell(t); return far_;
}

// Fast auto drive that does not get any further: first a bit back to have room, twice, and only when the car is really stuck a short way along the route.
constexpr uint64_t kStuckBack = 9000, kStuckAgain = 16000, kStuckJump = 25000, kStuckLoop = 40000; constexpr float kLoopRoom = 20;      // loop: to and fro within so many metres for that long is stuck as well
void driveStuck(bool fast) {
    static float at_[2], room[2]; static uint64_t since, roomSince; static int tried; static bool went; const uint64_t now = GetTickCount64(), map = g_mapSeen;
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock);
    if (!fast) { since = roomSince = 0; went = false; AcquireSRWLockExclusive(&g_heatLock); g_shut.clear(); ReleaseSRWLockExclusive(&g_heatLock); return; }
    if (!me.n || !me.vehicle || now - me.at > 1000 || (map && now - map < 1000)) { since = roomSince = 0; return; }      // the time on the map does not count
    if (!roomSince || std::hypot(me.pos[0] - room[0], me.pos[1] - room[1]) > kLoopRoom) { memcpy(room, me.pos, 8); roomSince = now; }
    if (went && now - roomSince > kStuckLoop) {
        const float far_ = jumpAhead(me, stopsNow(), 30); since = roomSince = 0; say("GpsTools: auto drive went to and fro at %.0f, %.0f: %.0f m further along the route", me.pos[0], me.pos[1], far_); return;
    }
    if (!since || std::hypot(me.pos[0] - at_[0], me.pos[1] - at_[1]) > 8) { if (since) went = true; memcpy(at_, me.pos, 8); since = now; tried = 0; return; }
    if (!went) return;                             // it has not begun yet: the game often waits for the car to move
    const uint64_t stood = now - since; const int next = stood > kStuckJump ? 4 : stood > kStuckAgain ? 3 : stood > kStuckBack ? 2 : 0; if (next <= tried) return; tried = next;
    if (next < 4) { demoTell("back"); say("GpsTools: auto drive stands still at %.0f, %.0f: a bit back", me.pos[0], me.pos[1]);
        if (next == 3 && g_shutAt >= since) { AcquireSRWLockExclusive(&g_heatLock); if (g_shut.size() < 16) g_shut.push_back({me.pos[0], me.pos[1]}); ReleaseSRWLockExclusive(&g_heatLock); say("GpsTools: no way through there, the route is drawn around it"); avoidRedraw(); }
        return; }
    const float far_ = jumpAhead(me, stopsNow(), 30); since = roomSince = 0; say("GpsTools: auto drive was stuck at %.0f, %.0f: %.0f m further along the route", me.pos[0], me.pos[1], far_);
}
// Minimap on foot: the script shows it as long as this says so twice a second.
void footMapTick() {
    static bool told; static uint64_t next; const uint64_t now = GetTickCount64(); if (now < next || g_host->size < sizeof(Host) || !g_host->emit) return; next = now + 500;
    AcquireSRWLockShared(&g_cfgLock); const int how = g_cfg.enabled ? g_cfg.footMap : 0; ReleaseSRWLockShared(&g_cfgLock); AcquireSRWLockShared(&g_playerLock); const bool foot = g_player.n && !g_player.vehicle && now - g_player.at < 1000; ReleaseSRWLockShared(&g_playerLock); float end[3];
    const bool want = how && foot && !missionOff() && (how == 2 || waypointAt(end)); if (!want && !told) return; told = want;
    Str name{"gps_tools:minimap", 17}, text{want ? "\"1\"" : "\"0\"", 3}; g_host->emit(g_host->ctx, &name, &text, 0);
}
bool demoBusy();                                   // demo.h: it has its own way of driving
// The game takes away the part of its line that was driven, going by the nearest point of it. A route past several places often comes back near its beginning, and whoever gets on that
// last part then loses everything before it, with the stops. So when the next stop was on the line and is not any more, the route is drawn again.
// The next 300 m of the route line as far as it runs on highway, a point every 20 m, the first one beside the car: "x,y;x,y;...". The script drives that itself. "": not on one.
std::string wayAhead(const float me[3]) {
    const World& w = g_world; if (!w.junctions || !w.junctionCount || !w.edges) return "";
    const uint8_t* g = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = g ? at<const uint8_t*>(g, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return "";
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n >= kMostRoutePoints) return ""; std::vector<float> p(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, p.size() * 4); if (at<uint32_t>(slot, kRouteCount) != n) return "";
    struct Bit { float x, y, dx, dy, l; }; std::vector<Bit> high;
    for (uint32_t j = 0; j + 2 < w.junctionCount; j++) { const Junction& a = w.junctions[j]; if (std::fabs(a.x - me[0]) > 700 || std::fabs(a.y - me[1]) > 700 || !fast(a)) continue;
        for (uint32_t i = 0; i < a.edgeCount; i++) { const uint32_t id = a.firstEdge + i; if (id >= w.edgeCount) break; const uint32_t b = w.edges[id].target >> 16; if (b >= w.junctionCount || !fast(w.junctions[b])) continue;
            const uint8_t one = w.edges[id].lanesA, other = w.edges[id].lanesB; if (one && other && (one == 1 || other == 1)) continue;      // one lane each way, a long bridge say: driven as a street, that knows who comes towards us
            const float dx = w.junctions[b].x - a.x, dy = w.junctions[b].y - a.y, l = std::hypot(dx, dy); if (l > 0.5f && l < 900) high.push_back({a.x, a.y, dx / l, dy / l, l}); } }
    if (high.empty()) return "";
    float best = 1e9f, t0 = 0; uint32_t on = 0;
    for (uint32_t i = 0; i + 1 < n; i++) { const float *a = &p[i * 4], dx = a[4] - a[0], dy = a[5] - a[1], l = dx * dx + dy * dy; if (l < 0.01f) continue; float t = ((me[0] - a[0]) * dx + (me[1] - a[1]) * dy) / l; t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float d = std::hypot(a[0] + dx * t - me[0], a[1] + dy * t - me[1]); if (d < best - 0.5f) { best = d; on = i; t0 = t; } }      // twice past the same place: the first time counts
    if (best > 16) return "";
    std::string out; size_t keep = 0; float bare = 0; float x = p[on * 4] + (p[on * 4 + 4] - p[on * 4]) * t0, y = p[on * 4 + 1] + (p[on * 4 + 5] - p[on * 4 + 1]) * t0, all = 0; uint32_t i = on + 1;
    for (;;) {
        bool is = false; for (const Bit& b : high) { const float f = (x - b.x) * b.dx + (y - b.y) * b.dy; if (f > -5 && f < b.l + 5 && std::fabs((y - b.y) * b.dx - (x - b.x) * b.dy) < 9 + std::fmin(35.f, b.l * 0.1f)) { is = true; break; } }      // the map has straight lines, the road itself bends away from them
        if (is) bare = 0; else if (out.empty() || (bare += 20) > 80) break;      // a short piece in between, at a crossing, does not count
        char s[40]; snprintf(s, sizeof s, "%s%.1f,%.1f", out.empty() ? "" : ";", x, y); out += s; if (is) keep = out.size(); if (all >= 300) break;
        float go = 20; while (i < n) { const float dx = p[i * 4] - x, dy = p[i * 4 + 1] - y, l = std::hypot(dx, dy); if (l > go) { x += dx / l * go; y += dy / l * go; go = 0; break; } x = p[i * 4]; y = p[i * 4 + 1]; go -= l; i++; }
        if (go > 0) break; all += 20;
    }
    out.resize(keep); return out;
}
float offLine(const Marker& m) {                    // how far that place is from the line, -1: not known
    const uint8_t* g = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = g ? at<const uint8_t*>(g, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return -1;
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n >= kMostRoutePoints) return -1; std::vector<float> p(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, p.size() * 4); if (at<uint32_t>(slot, kRouteCount) != n) return -1;
    float best = 1e9f; for (uint32_t i = 0; i + 1 < n; i++) { const float *a = &p[i * 4], dx = a[4] - a[0], dy = a[5] - a[1], l = dx * dx + dy * dy; float t = l > 0 ? ((m.x - a[0]) * dx + (m.y - a[1]) * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; best = std::fmin(best, std::hypot(a[0] + t * dx - m.x, a[1] + t * dy - m.y)); }
    return best;
}
// The route line itself from just behind the car, at most 150 m on, or "reach" while it goes straight on, point by point with the height: to drive through a crossing. "" when the car is not at it.
std::string lineAhead(const float me[3], float reach = 150) {
    const uint8_t* g = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = g ? at<const uint8_t*>(g, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return "";
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n >= kMostRoutePoints) return ""; std::vector<float> p(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, p.size() * 4); if (at<uint32_t>(slot, kRouteCount) != n) return "";
    float best = 1e9f; uint32_t on = 0;
    for (uint32_t i = 0; i + 1 < n; i++) {
        const float *a = &p[i * 4], dx = a[4] - a[0], dy = a[5] - a[1], l = dx * dx + dy * dy; if (l < 0.01f) continue;
        float t = ((me[0] - a[0]) * dx + (me[1] - a[1]) * dy) / l; t = t < 0 ? 0 : t > 1 ? 1 : t; const float d = std::hypot(a[0] + dx * t - me[0], a[1] + dy * t - me[1]); if (d < best - 0.5f) { best = d; on = i; }
    }
    if (best > 12) return ""; std::string out; float all = 0, hx = 1, hy = 0;
    for (uint32_t i = on; i < n && all < reach && out.size() < 3600; i++) {
        const float* a = &p[i * 4]; if (!std::isfinite(a[0]) || !std::isfinite(a[1]) || !std::isfinite(a[2])) break;
        if (i > on + 1) {
            const float dx = a[0] - a[-4], dy = a[1] - a[-3], l = std::hypot(dx, dy); if (l < 0.01f) continue;
            if (all < 150) { hx = dx / l; hy = dy / l; } else if (dx / l * hx + dy / l * hy < 0.87f) break;      // further than that only up to the next turn (30 degrees)
            all += l;
        }
        char s[48]; snprintf(s, sizeof s, "%s%.1f,%.1f,%.1f", out.empty() ? "" : ";", a[0], a[1], a[2]); out += s;
    }
    return out;
}
// How far on it needs the line: at speed further, to overtake and not to brake for where it ends. Yeet mode only
float reachAt(const float me[3], uint64_t now) {      // now: when that place came in
    static float x, y, v; static uint64_t at; const float dt = (now - at) * 0.001f;
    if (dt > 3) { v = 0; x = me[0]; y = me[1]; at = now; } else if (dt >= 0.2f) { const float d = std::hypot(me[0] - x, me[1] - y) / dt; if (d < 120) v = d; x = me[0]; y = me[1]; at = now; }
    return !g_rough || v < 18 ? 150 : std::fmin(400, 150 + (v - 18) * 15);
}
// How many metres the line goes on straight from where the car is: there it may overtake. 0: a turn, or not known.
int straightOn(const float me[3], int* turn = nullptr) {      // turn: where it goes after that, 1 to the left, -1 to the right, 0 not known
    if (turn) *turn = 0;
    const uint8_t* g = at<const uint8_t*>(g_base, kGpsManager); const uint8_t* slot = g ? at<const uint8_t*>(g, 0x30) : nullptr; if (!slot || slot[kSlotType] != 4) return 0;
    const uint32_t n = at<uint32_t>(slot, kRouteCount); if (n < 2 || n >= kMostRoutePoints) return 0; std::vector<float> p(size_t(n) * 4); memcpy(p.data(), slot + kRoutePoints, p.size() * 4); if (at<uint32_t>(slot, kRouteCount) != n) return 0;
    float best = 1e9f, x = 0, y = 0, fx = 0, fy = 0; uint32_t on = 0;
    for (uint32_t i = 0; i + 1 < n; i++) {
        const float *a = &p[i * 4], dx = a[4] - a[0], dy = a[5] - a[1], l = std::hypot(dx, dy); if (l < 0.5f) continue;
        float t = ((me[0] - a[0]) * dx + (me[1] - a[1]) * dy) / (l * l); t = t < 0 ? 0 : t > 1 ? 1 : t; const float d = std::hypot(a[0] + dx * t - me[0], a[1] + dy * t - me[1]);
        if (d < best) { best = d; on = i; x = a[0] + dx * t; y = a[1] + dy * t; fx = dx / l; fy = dy / l; }
    }
    if (best > 25) return 0; float reach = 0;
    for (uint32_t i = on + 1; i < n && reach < 200; i++) { const float dx = p[i * 4] - x, dy = p[i * 4 + 1] - y, along = dx * fx + dy * fy, over = dy * fx - dx * fy, side = std::fabs(over); if (side > 2.5f + along * 0.05f || along < reach - 1) { if (turn) *turn = over > 0 ? 1 : -1; break; } reach = std::fmax(reach, along); }
    return int(reach);
}
void keepStops() {
    static uint64_t next, wait; static Marker stop; static float was = -1; static int gone, again; static float from[2]; const uint64_t now = GetTickCount64(), map = g_mapSeen; if (now < next) return; next = now + 500;
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); const std::vector<Marker> rows = stopsNow(); float end[3];
    if (rows.empty() || !me.n || !stopsShown() || !waypointAt(end) || (map && now - map < 1500) || now < wait) { was = -1; gone = 0; return; }
    if (was < 0 || std::hypot(stop.x - rows[0].x, stop.y - rows[0].y) > 1) {
        const bool same = std::hypot(stop.x - rows[0].x, stop.y - rows[0].y) <= 1; if (!same) again = 0; stop = rows[0]; was = offLine(stop); gone = 0; if (was <= 100) return;
        // still not on the line after drawing it again: the car was at that crossing yet. Once more when it is well past it
        if (same && again && again < 4 && std::hypot(me.pos[0] - from[0], me.pos[1] - from[1]) > 40) { again++; from[0] = me.pos[0]; from[1] = me.pos[1]; wait = now + 8000; say("GpsTools: the next stop is still not on the line, %.0f m from it: once more", was); avoidRedraw(); }
        was = -1; return;
    }
    const float off = offLine(stop); if (off < 0) return; if (off < was + 100) { gone = 0; was = std::fmin(was, off); return; }
    if (++gone < 3) return; gone = 0; was = -1; wait = now + 4000; if (!again) again = 1; from[0] = me.pos[0]; from[1] = me.pos[1]; say("GpsTools: the line has lost the next stop, %.0f m from it now: the route is drawn again", off); avoidRedraw();
}
void driveTick() {
    keepStops();
    static bool told; static uint64_t next, gone; const uint64_t now = GetTickCount64(), map = g_mapSeen; footMapTick();
    if (g_host->size < sizeof(Host) || !g_host->emit) { g_drive = false; return; }
    { static uint64_t law; if (kTestBuild && g_dev && now >= law && !inMission()) { law = now + 1000; Str name{"gps_tools:law", 13}, text{"\"0\"", 3}; g_host->emit(g_host->ctx, &name, &text, 0); } }      // Dev mode, outside missions: no police while testing
    AcquireSRWLockShared(&g_cfgLock); const bool fast = g_cfg.driveHow >= 1 && !demoBusy(); ReleaseSRWLockShared(&g_cfgLock); driveStuck(g_drive && fast); fastTick(g_drive && fast);
    if (g_drive) {
        AcquireSRWLockShared(&g_cfgLock); const bool on = g_cfg.enabled; ReleaseSRWLockShared(&g_cfgLock); float end[3];
        if (waypointAt(end) || (g_endGone && now - g_endGone < 1000)) gone = 0; else if (!gone) gone = now;      // it is away for a moment when the route changes
        const char* why = !on ? "GPS Tools is switched off" : inMission() ? "a mission is active" : scripted(); if (!why && gone && now - gone > 1500) why = "there is no route any more";
        if (why) { g_drive = false; gone = 0; say("GpsTools: auto drive off, %s", why); }
    } else gone = 0;
    if (!g_drive) { if (told) driveSay("\"0\""); told = false; next = 0; return; }
    if ((map && now - map < 250) || now < next) return;
    if (!told) { say("GpsTools: auto drive asked for"); if (fast) { say("GpsTools: the route turns round %d times: once more, now the quickest one", g_rounds.load()); avoidRedraw(); } } told = true; next = now + 500; { Str name{"gps_tools:dev", 13}, text{g_rough ? g_dev ? "\"2\"" : "\"3\"" : g_dev ? "\"1\"" : "\"0\"", 3}; g_host->emit(g_host->ctx, &name, &text, 0); } if (fast && g_dev && currentConfig().live) { Str name{"gps_tools:live", 14}, text{"\"1\"", 3}; g_host->emit(g_host->ctx, &name, &text, 0); } if (!fast) { driveSay("\"1\""); return; }
    AcquireSRWLockShared(&g_playerLock); const Player me = g_player; ReleaseSRWLockShared(&g_playerLock); char say_[32]; int turn = 0; const int on_ = me.n ? straightOn(me.pos, &turn) : 0; snprintf(say_, sizeof say_, turn ? "\"2 %d %d\"" : "\"2 %d\"", on_, turn); driveSay(say_);
    // No line where the car is, for 2.5 seconds: drawn again from here, instead of only after 16 seconds of standing still. Not near the end, and at most once in 8 seconds
    static uint64_t lost, drew; float end_[3]; const std::string ahead_ = me.n ? lineAhead(me.pos, reachAt(me.pos, me.at)) : std::string();
    if (!fast || !me.n || !me.vehicle || !ahead_.empty() || now - me.at > 1000) lost = 0; else if (!lost) lost = now;
    else if (now - lost > 2500 && now - drew > 8000 && waypointAt(end_) && std::hypot(end_[0] - me.pos[0], end_[1] - me.pos[1]) > 80) {
        drew = now; lost = 0; say("GpsTools: no route line at %.0f, %.0f for 2.5 s: the route is drawn again from here", me.pos[0], me.pos[1]); avoidRedraw();
    }
    { const std::string t = "\"" + ahead_ + "\""; Str name{"gps_tools:line", 14}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0); }
    static bool was; const std::string way = me.n ? wayAhead(me.pos) : ""; if (!way.empty() || was) { const std::string t = "\"" + way + "\""; Str name{"gps_tools:way", 13}, text{t.c_str(), t.size()}; g_host->emit(g_host->ctx, &name, &text, 0); } was = !way.empty();
}
