// Stand-in for SDL3.dll, for the harness: one controller with the buttons the test sets.
#include <cstdint>
#include <cstdlib>
#define OUT extern "C" __declspec(dllexport)
OUT int padButtons = 0; OUT int padVirtual = 0; static int pad;
OUT uint32_t* SDL_GetGamepads(int* n) { uint32_t* p = static_cast<uint32_t*>(malloc(8)); p[0] = 7; p[1] = 0; *n = 1; return p; }
OUT void SDL_free(void* p) { free(p); }
OUT void* SDL_GetGamepadFromID(uint32_t id) { return id == 7 ? &pad : nullptr; }
// These go through a table, as in the real one.
OUT int padX = 0; OUT int padY = 0;
extern "C" { bool isDown(void* p, int b) { return p == &pad && (padButtons >> b & 1); } int16_t isAt(void* p, int a) { return p == &pad ? int16_t(a == 0 ? padX : a == 1 ? padY : 0) : int16_t(0); }
__attribute__((used)) void* tableButton = reinterpret_cast<void*>(&isDown); __attribute__((used)) void* tableAxis = reinterpret_cast<void*>(&isAt); }
OUT __attribute__((naked)) bool SDL_GetGamepadButton(void*, int) { asm("jmpq *tableButton(%rip)"); }
OUT __attribute__((naked)) int16_t SDL_GetGamepadAxis(void*, int) { asm("jmpq *tableAxis(%rip)"); }
OUT bool SDL_IsJoystickVirtual(uint32_t) { return padVirtual != 0; }
