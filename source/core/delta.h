#pragma once
#include "buf.h"
// Apply a '2D01' delta (tools/delta.py) to src.
bool delta_apply(const uint8_t *src, size_t src_n, const uint8_t *delta, size_t delta_n, Buf *out);
