#pragma once

#include <cstdint>

extern "C" {
void vavra_render_float(void* inst, float* out, int frames);
bool vavra_begin_bounce(void* inst);
void vavra_end_bounce(void* inst, bool prepareLive);
void vavra_bounce_block(void* inst, double offset, double frames, double ppq, double bpm, bool playing);
void vavra_bounce_midi(void* inst, const uint8_t* midi, int size, double offset);
bool vavra_render_bounce(void* inst, float* out, int frames);
}
