// NCA3 header decryption and RomFS reading for built-in system contents.
// Written from the public format description on switchbrew.org (NCA, RomFS).
#include <stdlib.h>
#include <string.h>
#include "nca.h"

#define HDR_SIZE 0xC00
#define SECTOR 0x200
#define CHUNK 0x100000

static u64 rd64(const u8 *p) { u64 v; memcpy(&v, p, 8); return v; }
static u32 rd32(const u8 *p) { u32 v; memcpy(&v, p, 4); return v; }

static Result fail(const char **stage, const char *what, Result rc) { *stage = what; return rc; }
#define BAD MAKERESULT(Module_Libnx, LibnxError_BadInput)

// Read and decrypt [off, off+size) of the RomFS (offsets relative to r->base).
static Result section_read(Romfs *r, u64 off, void *dst, u64 size) {
    u8 *buf = malloc(CHUNK);
    if (!buf) return MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
    Result rc = 0;
    u64 done = 0;
    while (done < size) {
        u64 cur = r->base + off + done;
        u64 start = cur & ~0xFULL, skip = cur - start;
        u64 want = skip + (size - done);
        if (want > CHUNK) want = CHUNK;
        u64 aligned = (want + 0xF) & ~0xFULL;
        rc = ncmContentStorageReadContentIdFile(r->cs, buf, aligned, &r->cid, start);
        if (R_FAILED(rc)) break;
        u8 ctr[0x10];
        memcpy(ctr, r->ctr_hi, 8);
        u64 blk = start >> 4;
        for (int i = 0; i < 8; i++) ctr[15 - i] = (u8)(blk >> (8 * i));
        Aes128CtrContext c;
        aes128CtrContextCreate(&c, r->key, ctr);
        aes128CtrCrypt(&c, buf, buf, aligned);
        memcpy((u8 *)dst + done, buf + skip, want - skip);
        done += want - skip;
    }
    free(buf);
    return rc;
}

Result romfs_open(Romfs *r, NcmContentStorage *cs, const NcmContentId *cid, const Keys *k, const char **stage) {
    memset(r, 0, sizeof *r);
    r->cs = cs;
    r->cid = *cid;
    static u8 hdr[HDR_SIZE];
    Result rc = ncmContentStorageReadContentIdFile(cs, hdr, HDR_SIZE, cid, 0);
    if (R_FAILED(rc)) return fail(stage, "read header", rc);
    Aes128XtsContext x;
    aes128XtsContextCreate(&x, k->header_key, k->header_key + 0x10, false);
    for (int s = 0; s < HDR_SIZE / SECTOR; s++) {
        aes128XtsContextResetSector(&x, s, true);
        aes128XtsDecrypt(&x, hdr + s * SECTOR, hdr + s * SECTOR, SECTOR);
    }
    if (memcmp(hdr + 0x200, "NCA3", 4)) return fail(stage, "header magic (header key?)", BAD);

    u8 gen = hdr[0x206] > hdr[0x220] ? hdr[0x206] : hdr[0x220];
    if (gen) gen--;
    u8 kidx = hdr[0x207];
    r->key_index = kidx; r->key_gen = hdr[0x206] > hdr[0x220] ? hdr[0x206] : hdr[0x220];
    if (kidx > 2) return fail(stage, "unknown key area index", BAD);
    if (!(k->have_kak[kidx] & (1u << gen))) return fail(stage, "missing key area key", BAD);
    for (int i = 0; i < 0x10; i++) if (hdr[0x230 + i]) return fail(stage, "has rights id", BAD);

    // find the RomFS section
    int sec = -1;
    for (int i = 0; i < 4; i++) {
        const u8 *fs = hdr + 0x400 + i * 0x200;
        if (!rd32(hdr + 0x240 + i * 0x10)) continue;
        if (fs[2] == 0 && fs[3] == 3) { sec = i; break; }   // RomFS, IVFC hashes
    }
    if (sec < 0) return fail(stage, "no RomFS section", BAD);
    const u8 *fs = hdr + 0x400 + sec * 0x200;
    if (fs[4] != 3) return fail(stage, "section is not AES-CTR", BAD);
    if (rd64(fs + 0x178 + 8)) return fail(stage, "compressed section", BAD);    // compression table size
    if (rd64(fs + 0x148 + 8)) return fail(stage, "sparse section", BAD);        // sparse table size

    Aes128Context ecb;
    aes128ContextCreate(&ecb, k->key_area_key[kidx][gen], false);
    aes128DecryptBlock(&ecb, r->key, hdr + 0x300 + 2 * 0x10);              // key area entry 2: CTR key
    for (int i = 0; i < 8; i++) r->ctr_hi[i] = fs[0x140 + 7 - i];
    r->base = (u64)rd32(hdr + 0x240 + sec * 0x10) * 0x200 + rd64(fs + 0x90);  // IVFC level 6

    u8 rh[0x50];
    rc = section_read(r, 0, rh, sizeof rh);
    if (R_FAILED(rc)) return fail(stage, "read RomFS header", rc);
    if (rd64(rh) != 0x50) return fail(stage, "RomFS header (key area key?)", BAD);
    r->dir_meta = rd64(rh + 0x18);  r->dirs_size = rd64(rh + 0x20);
    r->file_meta = rd64(rh + 0x38); r->files_size = rd64(rh + 0x40);
    r->data = rd64(rh + 0x48);
    r->dirs = malloc(r->dirs_size);
    r->files = malloc(r->files_size);
    if (!r->dirs || !r->files) { romfs_close(r); return fail(stage, "out of memory", MAKERESULT(Module_Libnx, LibnxError_OutOfMemory)); }
    if (R_FAILED(rc = section_read(r, r->dir_meta, r->dirs, r->dirs_size)) ||
        R_FAILED(rc = section_read(r, r->file_meta, r->files, r->files_size))) {
        romfs_close(r);
        return fail(stage, "read RomFS tables", rc);
    }
    return 0;
}

void romfs_close(Romfs *r) {
    free(r->dirs); free(r->files);
    r->dirs = r->files = NULL;
}

#define NONE 0xFFFFFFFFu

static bool name_is(const u8 *e, u32 name_off, const char *s, size_t n) {
    return rd32(e + name_off - 4) == n && !memcmp(e + name_off, s, n);
}

Result romfs_read(Romfs *r, const char *path, u8 **out, u64 *size) {
    u32 dir = 0;                                   // root
    const char *p = path + (path[0] == '/');
    for (;;) {
        const char *slash = strchr(p, '/');
        size_t n = slash ? (size_t)(slash - p) : strlen(p);
        if (slash) {                               // descend into a directory
            u32 c = rd32(r->dirs + dir + 8);
            while (c != NONE && c + 0x18 <= r->dirs_size && !name_is(r->dirs + c, 0x18, p, n))
                c = rd32(r->dirs + c + 4);
            if (c == NONE || c + 0x18 > r->dirs_size) return MAKERESULT(Module_Libnx, LibnxError_NotFound);
            dir = c;
            p = slash + 1;
            continue;
        }
        u32 f = rd32(r->dirs + dir + 12);
        while (f != NONE && f + 0x20 <= r->files_size && !name_is(r->files + f, 0x20, p, n))
            f = rd32(r->files + f + 4);
        if (f == NONE || f + 0x20 > r->files_size) return MAKERESULT(Module_Libnx, LibnxError_NotFound);
        u64 off = rd64(r->files + f + 8), sz = rd64(r->files + f + 16);
        u8 *buf = malloc(sz ? sz : 1);
        if (!buf) return MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
        Result rc = section_read(r, r->data + off, buf, sz);
        if (R_FAILED(rc)) { free(buf); return rc; }
        *out = buf; *size = sz;
        return 0;
    }
}
