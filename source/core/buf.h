#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct { uint8_t *p; size_t n, cap; } Buf;

bool buf_reserve(Buf *b, size_t cap);
bool buf_put(Buf *b, const void *src, size_t n);
bool buf_byte(Buf *b, uint8_t v);
bool buf_zero(Buf *b, size_t n);
void buf_free(Buf *b);

static inline uint16_t rd16le(const uint8_t *p) { return p[0] | p[1] << 8; }
static inline uint32_t rd32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint32_t rd32be(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static inline void wr32le(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static inline void wr32be(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
