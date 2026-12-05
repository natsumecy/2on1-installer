// Textures of the successor's BNTX (the user's own layout archive): find by name, de-swizzle (the
// successor's GOB bit order), decode BC4 / BC5 / ASTC 4x4 and apply the channel mapping, as
// 2on1-ui twoonone/ns2inputs.py decode() does (same pixels).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// RGBA8 image (malloc'd, w * h * 4) of texture `name`.
bool ns2tex_rgba(const uint8_t *bntx, size_t n, const char *name, uint8_t **rgba, uint32_t *w, uint32_t *h);
