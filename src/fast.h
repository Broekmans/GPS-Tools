// Fast auto drive. The game's auto drive is a chain of tasks in the car of the player: the one that is asked to drive (224) and under it the ones that steer (1DA, 1CE, 204, 203).
// How they drive is a number of switches. The steering ones always begin with 44100897, whatever the first one is told, and the rules of the road are in there. While fast is on
// the switches of these few tasks are changed here, in memory only and only for the player's own car; the speed goes to the first one, which hands it down. Calm again: both go back.
// Included by plugin.cpp only, runs in the tick.
#pragma once

constexpr uint32_t kPedById = 0x4DD7540, kDriverById = 0x4FE39F0, kSteerMade = 0x49FF4E7, kSteerStyle = 0x44100897;
constexpr uint32_t kTaskChild = 0x20, kTaskHasChild = 0x68, kTaskType = 0xD0, kTaskStyle = 0x140, kTaskSpeed = 0x1D4, kThingId = 0x9C, kPedCar = 0x898;
constexpr uint32_t kFastOff = 0x104081, kFastOn = 0x080228; constexpr float kFastSpeed = 60;      // off: wait for the car in front, the rules of the road; on: go round things, over the other side too, change lanes
const uint8_t kPedByIdCode[15] = {0x89, 0xC8, 0x25, 0, 0, 0x3E, 0, 0x3D, 0, 0, 6, 0, 0x75, 0x3A, 0x81}, kDriverByIdCode[15] = {0x89, 0xC8, 0x25, 0, 0, 0x3E, 0, 0x3D, 0, 0, 4, 0, 0x75, 0x3A, 0x81}, kSteerMadeCode[8] = {0xC7, 0x44, 0x24, 0x60, 0x97, 8, 0x10, 0x44};
// The driver: how able, how aggressive and how much of a racer, 0 to 1 each. Without this it waits behind whoever is in front, as somebody with patience.
constexpr uint32_t kDriverIs[3] = {0xB10, 0xB14, 0xB1C}, kDriverSets[3] = {0x4BE3465, 0x4BE3415, 0x4BE33C5};
constexpr float kDriverFast[3] = {1, 0.5f, 1};      // more aggressive than that and it bumps into people
std::atomic<float> g_carPace{0}; std::atomic<uint64_t> g_carPaceAt{0};      // how fast the car may go because of the one in front, says the script; it counts for a second
bool g_fastWorks, g_fastDriver;
void fastInit() {
    g_fastWorks = !memcmp(g_base + kPedById, kPedByIdCode, sizeof kPedByIdCode) && !memcmp(g_base + kDriverById, kDriverByIdCode, sizeof kDriverByIdCode) && !memcmp(g_base + kSteerMade, kSteerMadeCode, sizeof kSteerMadeCode);
    g_fastDriver = g_fastWorks; for (int i = 0; i < 3; i++) { const uint8_t set[8] = {0xC5, 0xFA, 0x11, 0xB0, uint8_t(kDriverIs[i]), uint8_t(kDriverIs[i] >> 8), 0, 0}; g_fastDriver &= !memcmp(g_base + kDriverSets[i], set, 8); }
    if (!g_fastWorks) hostLog(3, "GpsTools: the game steers its cars differently, auto drive stays calm");
}
template <class T> bool peek(const uint8_t* p, T& v) { SIZE_T n = 0; return p && ReadProcessMemory(GetCurrentProcess(), p, &v, sizeof v, &n) && n == sizeof v; }      // a task may end at any moment
template <class T> void put(uint8_t* p, T v) { SIZE_T n; WriteProcessMemory(GetCurrentProcess(), p, &v, sizeof v, &n); }
// The tasks that drive the player's car, the first one in front; none when it is not auto drive.
int driveTasks(uint8_t* out[8]) {
    using ById = uint8_t* (*)(uint32_t); uint8_t *ped = at<uint8_t*>(g_base, kPlayerPed), *car = nullptr, *tree = nullptr, *task = nullptr; uint32_t id; int top;
    if (!ped || !peek(ped + kThingId, id)) return 0;
    uint8_t* p = reinterpret_cast<ById>(g_base + kPedById)(id); if (!p || !peek(p + kPedCar, car) || !peek(car ? car + kThingId : nullptr, id)) return 0;
    p = reinterpret_cast<ById>(g_base + kDriverById)(id); if (!p || !peek(p + 0x78, tree) || !tree || !peek(tree + 0x10, top) || top < 0 || top > 7 || !peek(tree + 0x20 + top * 8, task)) return 0;
    int n = 0; for (uint32_t type, has; task && n < 8; n++) {
        if (!peek(task + kTaskType, type)) break; type &= 0x7FF; if (n ? type != 0x1DA && type != 0x1CE && type != 0x204 && type != 0x203 : type != 0x224) break;
        out[n] = task; if (!peek(task + kTaskHasChild, has) || !has || !peek(task + kTaskChild, task)) { n++; break; }
    }
    return n;
}
void fastDriver(bool fast) {
    static uint8_t* who; static float own[3]; if (!g_fastDriver || (!fast && !who)) return; uint8_t* ped = at<uint8_t*>(g_base, kPlayerPed); uint32_t id;
    uint8_t* p = ped && peek(ped + kThingId, id) ? reinterpret_cast<uint8_t* (*)(uint32_t)>(g_base + kPedById)(id) : nullptr; if (p != who && who) who = nullptr;      // somebody else now: that one was never changed
    if (!p || (!fast && !who)) return;
    if (fast && !who) { for (int i = 0; i < 3; i++) if (!peek(p + kDriverIs[i], own[i])) return; who = p; say("GpsTools: the driver was %.2f %.2f %.2f", own[0], own[1], own[2]); }
    int push = 0; { AcquireSRWLockShared(&g_cfgLock); if (g_cfg.dev) push = g_cfg.tryPush; ReleaseSRWLockShared(&g_cfgLock); }
    for (int i = 0; i < 3; i++) { float is; const float want = !fast ? own[i] : i == 1 && push ? push / 100.f : kDriverFast[i]; if (peek(p + kDriverIs[i], is) && is != want) put(p + kDriverIs[i], want); }
    if (!fast) who = nullptr;
}
void fastTick(bool fast) {
    fastDriver(fast);
    static uint8_t* first; static float calm; static uint32_t on = kFastOn, off = kFastOff, lastOn, lastOff; if (!g_fastWorks || (!fast && !first)) return;
    bool tried = false; float speed = kFastSpeed; const uint32_t wasOn = on, wasOff = off; on = kFastOn; off = kFastOff;
    { AcquireSRWLockShared(&g_cfgLock); if (g_cfg.dev && g_cfg.trySpeed) { tried = true; on = g_cfg.tryOn; off = g_cfg.tryOff; speed = float(g_cfg.trySpeed); } ReleaseSRWLockShared(&g_cfgLock); }
    uint8_t* t[8]; const int n = driveTasks(t); if (!n) { first = nullptr; return; }
    float is; if (!peek(t[0] + kTaskSpeed, is)) return; if (fast && first != t[0]) { first = t[0]; calm = is; lastOn = lastOff = 0; }
    
    if (!tried) speed = std::fmax(speed, calm);      // never slower than it was
    if (GetTickCount64() - g_carPaceAt < 1000) speed = std::fmin(speed, g_carPace.load());      // but not into the one in front
    if (fast ? is != speed && is > 0 : first == t[0]) put(t[0] + kTaskSpeed, fast ? speed : calm);
    if (fast && (on != lastOn || off != lastOff)) { say("GpsTools: fast auto drive, %d tasks, %08X on, %08X off, %.0f m/s, was %.0f", n, on, off, speed, calm); lastOn = on; lastOff = off; }
    for (int i = 1; i < n; i++) {
        uint32_t v; if (!peek(t[i] + kTaskStyle, v) || !(v & 0x40000000)) continue;      // that switch is always on while it follows the route
        uint32_t w = (v & ~(wasOn & ~kSteerStyle)) | (wasOff & kSteerStyle); if (fast) w = (w & ~off) | on;      // what the game had, then ours
        if (w != v) put(t[i] + kTaskStyle, w);
    }
    if (!fast) first = nullptr;
}
