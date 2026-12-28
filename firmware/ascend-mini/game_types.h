// Ascend Mini shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Zone { const char *name; uint16_t sky; uint16_t sky2; float hue; };
struct Plat { float x, y, w, vx; uint8_t type; bool live; bool coin; bool gem; bool rocket; bool glitch; };
struct HRect { uint8_t hero; uint16_t col; int8_t x, y, w, h; };
struct Part { float x, y, vx, vy; int16_t life; uint16_t col; };
struct Star { float x, y; uint8_t z; };
struct Btn { int x, y, w, h; };
