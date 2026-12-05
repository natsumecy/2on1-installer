// System sound effects from a first-generation sound archive (qlaunch.bfsar): find a wave sound by
// name, decode its first wave (DSP-ADPCM / PCM16 / PCM8) and resample it to 48 kHz stereo.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Native channel 0 of the named sound (for tests): malloc'd samples, *rate, *frames.
bool snd_decode_native(const uint8_t *d, size_t n, const char *name, int16_t **pcm, uint32_t *rate, size_t *frames);
// 48 kHz interleaved stereo s16 (mono is duplicated): malloc'd, *frames = sample pairs.
bool snd_decode48(const uint8_t *d, size_t n, const char *name, int16_t **pcm, size_t *frames);
