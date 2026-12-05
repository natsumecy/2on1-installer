#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "derive.h"

#define FS_PROGRAM_ID 0x0100000000000000ULL

typedef struct { const char *name; size_t size; u8 sha256[32]; u8 *dst; bool found; } Source;

static void hex32(const char *s, u8 *out) {
    for (int i = 0; i < 32; i++) sscanf(s + 2 * i, "%2hhx", &out[i]);
}

#define LOG(...) do { size_t _l = strlen(log); snprintf(log + _l, log_size - _l, __VA_ARGS__); } while (0)

static void scan(const u8 *seg, size_t len, Source *src, int n) {
    u8 h[32];
    for (int s = 0; s < n; s++) {
        if (src[s].found || len < src[s].size) continue;
        for (size_t off = 0; off + src[s].size <= len; off++) {
            sha256CalculateHash(h, seg + off, src[s].size);
            if (!memcmp(h, src[s].sha256, 32)) {
                memcpy(src[s].dst, seg + off, src[s].size);
                src[s].found = true;
                break;
            }
        }
    }
}

// Copy FS's .rodata and .data into RAM. Nothing here may touch the SD card.
static bool read_fs(u8 **ro, size_t *ro_len, u8 **rw, size_t *rw_len, char *log, size_t log_size) {
    static const unsigned SVCS[] = {0x60, 0x63, 0x65, 0x69, 0x6A};
    for (int i = 0; i < 5; i++)
        if (!envIsSyscallHinted(SVCS[i])) { LOG("svc 0x%X not allowed\n", SVCS[i]); return false; }

    u64 pids[300];
    s32 n = 0;
    Result rc = svcGetProcessList(&n, pids, 300);
    if (R_FAILED(rc)) { LOG("process list %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); return false; }
    Handle h = INVALID_HANDLE;
    for (s32 i = 0; i < n && h == INVALID_HANDLE; i++) {
        if (pids[i] >= 0x50) continue;               // FS is one of the first kernel processes
        Handle d;
        if (R_FAILED(svcDebugActiveProcess(&d, pids[i]))) continue;
        DebugEventInfo ev;
        if (R_SUCCEEDED(svcGetDebugEvent(&ev, d)) && ev.type == DebugEventType_CreateProcess &&
            ev.info.create_process.program_id == FS_PROGRAM_ID)
            h = d;
        else
            svcCloseHandle(d);
    }
    if (h == INVALID_HANDLE) { LOG("could not attach to FS\n"); return false; }

    // last executable code region = FS .text; the next two code regions are .rodata, .data
    MemoryInfo mi;
    u32 pi;
    u64 addr = 0, text_end = 0;
    for (;;) {
        if (R_FAILED(svcQueryDebugProcessMemory(&mi, &pi, h, addr))) break;
        if ((mi.type == MemType_CodeStatic || mi.type == MemType_CodeMutable) && (mi.perm & Perm_X))
            text_end = mi.addr + mi.size;
        u64 next = mi.addr + mi.size;
        if (next <= addr) break;
        addr = next;
    }
    bool ok = false;
    MemoryInfo seg[2];
    if (text_end &&
        R_SUCCEEDED(svcQueryDebugProcessMemory(&seg[0], &pi, h, text_end)) &&
        R_SUCCEEDED(svcQueryDebugProcessMemory(&seg[1], &pi, h, seg[0].addr + seg[0].size))) {
        *ro_len = seg[0].size; *rw_len = seg[1].size;
        *ro = malloc(*ro_len); *rw = malloc(*rw_len);
        ok = *ro && *rw &&
             R_SUCCEEDED(svcReadDebugProcessMemory(*ro, h, seg[0].addr, *ro_len)) &&
             R_SUCCEEDED(svcReadDebugProcessMemory(*rw, h, seg[1].addr, *rw_len));
    }
    svcCloseHandle(h);                                // FS runs again from here
    if (ok) LOG("FS segments: %zu + %zu bytes\n", *ro_len, *rw_len);
    else LOG("could not read FS segments\n");
    return ok;
}

bool keys_derive(Keys *k, char *log, size_t log_size) {
    memset(k, 0, sizeof *k);
    u8 header_kek_src[0x10], header_key_src[0x20];
    Source src[] = {
        {"header kek source", 0x10, {0}, header_kek_src, false},
        {"header key source", 0x20, {0}, header_key_src, false},
        {"application kaek source", 0x10, {0}, k->kaek_source[0], false},
        {"ocean kaek source", 0x10, {0}, k->kaek_source[1], false},
        {"system kaek source", 0x10, {0}, k->kaek_source[2], false},
    };
    // SHA-256 of each source, so they can be found without shipping them
    hex32("1888caed5551b3ede01499e87ce0d86827f80820efb275921055aa4e2abdffc2", src[0].sha256);
    hex32("8f783e46852df6be0ba4e19273c4adbaee16380043e1b8c418c4089a8bd64aa6", src[1].sha256);
    hex32("04ad66143c726b2a139fb6b21128b46f56c553b2b3887110304298d8d0092d9e", src[2].sha256);
    hex32("fd434000c8ff2b26f8e9a9d2d2c12f6be5773cbb9dc86300e1bd99f8ea33a417", src[3].sha256);
    hex32("1f17b1fd51ad1c2379b58f152ca4912ec2106441e51722f38700d5937a1162f7", src[4].sha256);

    u8 *ro = NULL, *rw = NULL;
    size_t ro_len = 0, rw_len = 0;
    bool ok = read_fs(&ro, &ro_len, &rw, &rw_len, log, log_size);
    if (ok) {
        scan(ro, ro_len, src, 5);
        scan(rw, rw_len, src, 5);
    }
    free(ro); free(rw);
    if (!ok) return false;
    for (int i = 0; i < 5; i++) LOG("  %-24s %s\n", src[i].name, src[i].found ? "found" : "NOT FOUND");
    if (!src[0].found || !src[1].found) return false;
    for (int i = 0; i < 3; i++) k->have_source[i] = src[2 + i].found;

    Result rc = splCryptoInitialize();
    if (R_FAILED(rc)) { LOG("spl %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); return false; }
    u8 kek[0x10];
    rc = splCryptoGenerateAesKek(header_kek_src, 0, 0, kek);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, header_key_src, k->header_key);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, header_key_src + 0x10, k->header_key + 0x10);
    if (R_FAILED(rc)) { LOG("header key %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); splCryptoExit(); return false; }
    k->have_header = true;
    k->spl = true;                                    // spl stays open for key area entries
    return true;
}
