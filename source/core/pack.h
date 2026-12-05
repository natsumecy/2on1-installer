#pragma once
#include "buf.h"

enum { KIND_SZS = 0, KIND_RAW = 1, KIND_ZCMP = 2 };
enum { OP_DELTA = 0, OP_TEXTURES = 1 };

typedef struct { uint8_t type; char name[128]; const uint8_t *data; uint32_t size; } PackOp;
typedef struct {
    char path[160];           // "<tid>/romfs/..."
    uint64_t tid;
    uint8_t kind;
    uint8_t stock_sha1[20], expect_sha1[20];
    uint32_t nops;
    PackOp *ops;
} PackTarget;
typedef struct { uint32_t count; PackTarget *t; uint32_t nmanaged; char (*managed)[160]; } Pack;

bool pack_parse(Pack *p, const uint8_t *d, size_t n);
void pack_free(Pack *p);

// Build one output file from its stock file. Returns false with *why set on failure.
// sha1 is a function computing SHA-1 (libnx sha1CalculateHash on console, a host one in tests).
typedef void (*Sha1Fn)(void *dst, const void *src, size_t n);
bool pack_build(const PackTarget *t, const uint8_t *stock, size_t stock_n, Sha1Fn sha1, Buf *out, const char **why);
