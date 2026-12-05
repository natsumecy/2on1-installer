#pragma once
#include "buf.h"

typedef struct {
    uint32_t brti, fmt, comp, w, h, layout, size, mips;
    uint64_t data;           // offset of the texture data in the BNTX
    uint32_t bh;             // block height in GOBs (1 << (layout & 7))
} Tex;

bool tex_find(const uint8_t *b, size_t n, const char *name, Tex *t);

// NS1 block-linear <-> linear (wb, hb in blocks; bpe bytes per block; bh in GOBs).
size_t gob_addr(uint32_t xb, uint32_t y, uint32_t gw, uint32_t bh);
void deswizzle(const uint8_t *src, size_t src_n, uint8_t *dst, uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh);
size_t swizzled_size(uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh);
void swizzle(const uint8_t *lin, uint8_t *dst, uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh);

// Block codecs, matching twoonone.formats.texcodec. px: 16 values in row order.
void bc4_encode(const uint8_t px[16], uint8_t out[8]);
void bc4_decode_block(const uint8_t in[8], uint8_t px[16]);
void bc1_encode(const uint8_t rgb[16][3], uint8_t out[8]);
void bc1_decode_block(const uint8_t in[8], uint8_t rgb[16][3]);

// Whole images (w, h multiples of 4), linear layout.
void bc4_decode_image(const uint8_t *lin, uint32_t w, uint32_t h, uint8_t *out);
void bc5_decode_image(const uint8_t *lin, uint32_t w, uint32_t h, uint8_t *r, uint8_t *g);
