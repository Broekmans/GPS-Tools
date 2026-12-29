// The kinds of places the finder in the window on the open map knows, and the pictures their icons have. No game in here: the tests use it too.
#pragma once
#include <cstdint>
#include <vector>
struct PlaceKind { const char* name; std::vector<uint32_t> pictures; };      // icon +0x100
inline const std::vector<PlaceKind> kPlaceKinds = {
    {"Gun store", {0x66DB6F9D}},
    {"Gas station", {0x6A226E4E}},
    {"Food", {0x881D1193, 0x849B1D6F, 0x944EC65D}},                          // restaurants, takeout, and the ones with a knife and fork
    {"Convenience store", {0x48B01986}},
    {"Pay 'n' Spray", {0x40523E2E}},
    {"Car workshop", {0x81D65F88, 0xC5CA9293, 0x19352B37, 0x4FDC4A20, 0xBE6BE285}},
    {"Garage", {0x79B23F08}},
    {"Car wash", {0xC3FC38E7}},
    {"Clothes and shoes", {0x3B82B0C7, 0x31E11456, 0x8FA3C7FF, 0xF33EC03A, 0xB6F0D362, 0x65FAEDAD}},
    {"Hairdresser", {0x93B89D7C}},
    {"Tattoo parlor", {0xB634C66C}},
    {"Pawn shop", {0x6A1DF6AB}},
    {"Jewelry store", {0x9AF6BE37, 0xB3BC59B5}},
    {"Electronics", {0x51B0943E}},
    {"Liquor store", {0xD78F60F5}},
    {"Bar", {0x7602FCD1}},
    {"Shooting range", {0x018AF01D, 0xE6C0D2AA, 0x759B4B45, 0xBAFB178B, 0x7A9FBA11, 0x34CA6433, 0x2264ACE3}},
    {"Home", {0x9386A142}},
    {"Hotel or motel", {0xC9A8F541}},
    {"Gym", {0x7AE756E4}},
    {"Added by mods", {}}};                                                  // any other picture, see addedByMod in find.h
inline int kindOf(uint32_t picture) { for (size_t k = 0; k < kPlaceKinds.size(); k++) for (uint32_t p : kPlaceKinds[k].pictures) if (p == picture) return int(k); return -1; }
