// A route that comes past the same road twice, the same way. The game looks through the whole line for the bit nearest to the car and drops everything before it:
// one lane to the side and the second time is nearer, and the stops in between are gone. The car is at the beginning of the line, as that is moved up each time.
// So when the game would skip a long part while the car still drives beside the beginning, it only gets to see the beginning. Included by plugin.cpp only.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

constexpr uint32_t kNearest = 0x2A7A110;      // void(where, slot). where: +0x14 the end of the line to the destination, +0x1C which bit, +0x50 the car, +0x60 its direction
const uint8_t kNearestCode[17] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x28, 1, 0, 0, 0xC5, 0x78};
constexpr uint32_t kWhereSize = 0x80, kWhereBit = 0x1C, kWhereEnd = 0x14, kWhereCar = 0x50, kWhereAhead = 0x60, kSlotCopy = 0x2FB90, kSlotCount = 0x10, kSlotPoints = 0xA0, kSlotMost = 2560;
constexpr float kTwiceSkips = 400, kTwiceBeside = 25;      // metres of line skipped at once, metres beside its beginning
using Nearest = void (*)(uint8_t* where, uint8_t* slot);

// How many points of the line the game may look at: 0 all of them.
inline uint32_t twiceUpTo(const uint8_t* slot, const uint8_t* where) {
    uint32_t n, bit; memcpy(&n, slot + kSlotCount, 4); memcpy(&bit, where + kWhereBit, 4); if (n < 3 || n > kSlotMost || bit < 2 || bit >= n) return 0;
    const float *p = reinterpret_cast<const float*>(slot + kSlotPoints), *car = reinterpret_cast<const float*>(where + kWhereCar), *way = reinterpret_cast<const float*>(where + kWhereAhead);
    float along = 0, best = 1e9f; uint32_t upTo = 0;
    for (uint32_t i = 0; i < bit; i++) {
        const float *a = p + i * 4, dx = a[4] - a[0], dy = a[5] - a[1], l = dx * dx + dy * dy;
        if (along <= kTwiceSkips) {
            upTo = i + 2; if (l > 0.01f && dx * way[0] + dy * way[1] > 0.5f * std::sqrt(l)) {
                float t = ((car[0] - a[0]) * dx + (car[1] - a[1]) * dy) / l; t = t < 0 ? 0 : t > 1 ? 1 : t;
                const float off = std::hypot(a[0] + t * dx - car[0], a[1] + t * dy - car[1]); if (off < best && std::fabs(a[2] + t * (a[6] - a[2]) - car[2]) < 5) best = off;
            }
        }
        along += std::sqrt(l); if (along > kTwiceSkips && best > kTwiceBeside) return 0;
    }
    return along > kTwiceSkips && best <= kTwiceBeside ? upTo : 0;
}
// The game's own function on the whole line first, into a place of our own: others read the real one meanwhile.
inline bool nearestOnce(Nearest game, uint8_t* where, uint8_t* slot, uint8_t* copy) {
    alignas(32) uint8_t is[kWhereSize]; memcpy(is, where, kWhereSize); game(is, slot);
    const uint32_t upTo = twiceUpTo(slot, is); if (!upTo) { memcpy(where, is, kWhereSize); return false; }
    float end; memcpy(&end, is + kWhereEnd, 4);
    memcpy(copy, slot, kSlotCopy); memcpy(copy + kSlotCount, &upTo, 4); memcpy(is, where, kWhereSize); game(is, copy);
    memcpy(is + kWhereEnd, &end, 4); memcpy(where, is, kWhereSize); return true;
}
