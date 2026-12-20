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
// 2on1 UI Pro: archive members built another way when Pro features are chosen (pack version 3).
enum { PRO_ICONS = 1, PRO_HUD = 2 };
typedef struct {
    char path[160];
    uint8_t mask;             // the Pro features this entry gives (PRO_*)
    uint8_t expect_sha1[20];  // output with a reference set of successor files
    uint32_t nops;
    PackOp *ops;              // replace the target's ops of the same members
} PackPro;
typedef struct {
    uint32_t count; PackTarget *t; uint32_t nmanaged; char (*managed)[160];
    uint32_t npro; PackPro *pro;
} Pack;

bool pack_parse(Pack *p, const uint8_t *d, size_t n);
void pack_free(Pack *p);
// Adds a path ("<tid>/romfs/...") to the managed files, once.
bool pack_add_managed(Pack *p, const char *path);

// Build one output file from its stock file. Returns false with *why set on failure.
// sha1 is a function computing SHA-1 (libnx sha1CalculateHash on console, a host one in tests).
typedef void (*Sha1Fn)(void *dst, const void *src, size_t n);
bool pack_build(const PackTarget *t, const uint8_t *stock, size_t stock_n, Sha1Fn sha1, Buf *out, const char **why);
// The Pro entry of target t for the chosen Pro features (PRO_* mask), or NULL.
const PackPro *pack_pro(const Pack *p, const PackTarget *t, uint32_t mask);
// pack_build with a Pro entry (may be NULL). The output is checked against pro->expect_sha1 only
// when pro_strict (other successor files may draw slightly different icons); *ref_same tells.
bool pack_build_pro(const PackTarget *t, const PackPro *pro, bool pro_strict, const uint8_t *stock, size_t stock_n,
                    Sha1Fn sha1, Buf *out, bool *ref_same, const char **why);
