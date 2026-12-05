#pragma once
#include "buf.h"
// Decompress a Yaz0 file (input that is not Yaz0 is copied unchanged).
bool yaz0_decompress(const uint8_t *in, size_t n, Buf *out);
// Same algorithm and output as twoonone.formats.yaz0.compress; header = the original 16 bytes.
bool yaz0_compress(const uint8_t *data, size_t n, const uint8_t header[16], Buf *out);
