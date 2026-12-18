// Ascend Mini shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Zone { const char *name; uint16_t sky; uint16_t sky2; float hue; };
struct Plat { float x, y, w, vx; uint8_t type; bool live; bool coin; bool gem; bool rocket; };
struct Part { float x, y, vx, vy; int16_t life; uint16_t col; };
struct Star { float x, y; uint8_t z; };
struct Btn { int x, y, w, h; };
