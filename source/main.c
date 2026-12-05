// 2on1 installer - probe v5: derive the keys on the console (no prod.keys),
// decrypt each system title's NCA and check every file the basic build patches
// against its stock SHA-1. Also dumps the stock qlaunch.bfsar for comparison.
// Read-only for the system: it writes only the report and the dump on the SD card.
//
// Why: no public fs API opens a system program's RomFS (probes v1-v3:
// fsOpenDataStorageByProgramId only works for running qlaunch and returns
// layeredfs theme files; fsOpenFileSystemWithId fails 2002-6000/6001).
// v4b: with prod.keys, 72 of 73 match (qlaunch.bfsar differs from the reference).
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <switch.h>
#include "keys.h"
#include "nca.h"
#include "derive.h"
#include "core/pack.h"
#include "targets.h"

#define DATA_ARCHIVE_MIN 0x0100000000000800ULL
#define DATA_ARCHIVE_MAX 0x0100000000000FFFULL
#define IS_DATA(t) ((t) >= DATA_ARCHIVE_MIN && (t) <= DATA_ARCHIVE_MAX)

static FILE *g_log;

static void out(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt); vprintf(fmt, a); va_end(a);
    if (g_log) { va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a); }
    consoleUpdate(NULL);
}

static Result content_id(NcmContentMetaDatabase *db, u64 tid, NcmContentId *cid) {
    NcmContentMetaKey key;
    Result rc = ncmContentMetaDatabaseGetLatestContentMetaKey(db, &key, tid);
    if (R_FAILED(rc)) return rc;
    return ncmContentMetaDatabaseGetContentIdByType(db, cid, &key,
               IS_DATA(tid) ? NcmContentType_Data : NcmContentType_Program);
}

static bool sha1_is(const u8 *buf, u64 size, const char *want) {
    u8 h[SHA1_HASH_SIZE];
    sha1CalculateHash(h, buf, size);
    char hex[SHA1_HASH_SIZE * 2 + 1];
    for (int i = 0; i < SHA1_HASH_SIZE; i++) sprintf(hex + i * 2, "%02x", h[i]);
    return !strcmp(hex, want);
}

static Result open_title(NcmContentMetaDatabase *db, NcmContentStorage *cs, u64 tid, const Keys *k,
                         Romfs *r, const char **stage) {
    NcmContentId cid;
    *stage = "ncm lookup";
    Result rc = content_id(db, tid, &cid);
    return R_SUCCEEDED(rc) ? romfs_open(r, cs, &cid, k, stage) : rc;
}

static bool mkdirs(const char *path) {               // parent directories of path
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 6; *p; p++)
        if (*p == '/') { *p = 0; mkdir(tmp, 0777); *p = '/'; }
    return true;
}

static bool write_file(const char *path, const void *d, size_t n) {
    mkdirs(path);
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

static void sha1_fn(void *dst, const void *src, size_t n) { sha1CalculateHash(dst, src, n); }

// Dry run: build every target from the console's own files into sdmc:/2on1-test/ (nothing is
// installed).
static void dry_run(void) {
    static Keys keys;
    out("Deriving keys on the console...\n");
    if (g_log) { fclose(g_log); g_log = NULL; }        // no SD access while FS is debugged
    static char dlog[2048];
    dlog[0] = 0;
    bool derived = keys_derive(&keys, dlog, sizeof dlog);
    g_log = fopen("sdmc:/2on1-probe.txt", "a");
    if (!derived) { out("%sderivation failed\n", dlog); return; }
    out("keys ok\n");

    FILE *pf = fopen("romfs:/basic.pack", "rb");
    if (!pf) { out("no pack in romfs\n"); splCryptoExit(); return; }
    fseek(pf, 0, SEEK_END); size_t pn = ftell(pf); fseek(pf, 0, SEEK_SET);
    uint8_t *pd = malloc(pn);
    bool rd = pd && fread(pd, 1, pn, pf) == pn;
    fclose(pf);
    Pack pack;
    if (!rd || !pack_parse(&pack, pd, pn)) { out("bad pack\n"); free(pd); splCryptoExit(); return; }
    out("pack: %u targets\n\n", pack.count);

    NcmContentMetaDatabase db;
    NcmContentStorage cs;
    if (R_FAILED(ncmOpenContentMetaDatabase(&db, NcmStorageId_BuiltInSystem)) ||
        R_FAILED(ncmOpenContentStorage(&cs, NcmStorageId_BuiltInSystem))) { out("ncm failed\n"); return; }
    u64 t0 = armGetSystemTick();
    int ok = 0, bad = 0;
    Romfs r;
    u64 open_tid = 0;
    for (u32 i = 0; i < pack.count; i++) {
        const PackTarget *t = &pack.t[i];
        const char *stage;
        if (t->tid != open_tid) {
            if (open_tid) romfs_close(&r);
            open_tid = 0;
            if (R_FAILED(open_title(&db, &cs, t->tid, &keys, &r, &stage))) { out("FAIL %s: open (%s)\n", t->path, stage); bad++; continue; }
            open_tid = t->tid;
        }
        const char *inner = strstr(t->path, "/romfs/") + 6;
        u8 *stock;
        u64 sn;
        if (R_FAILED(romfs_read(&r, inner, &stock, &sn))) { out("FAIL %s: read\n", t->path); bad++; continue; }
        Buf o = {0};
        const char *why = "";
        u64 t1 = armGetSystemTick();
        bool built = pack_build(t, stock, sn, sha1_fn, &o, &why);
        free(stock);
        char dst[512];
        snprintf(dst, sizeof dst, "sdmc:/2on1-test/atmosphere/contents/%s", t->path);
        if (built && write_file(dst, o.p, o.n)) {
            ok++;
            out("ok   %s (%llu ms)\n", t->path, armTicksToNs(armGetSystemTick() - t1) / 1000000);
        } else { bad++; out("FAIL %s: %s\n", t->path, built ? "write" : why); }
        buf_free(&o);
    }
    if (open_tid) romfs_close(&r);
    ncmContentStorageClose(&cs);
    ncmContentMetaDatabaseClose(&db);
    splCryptoExit();
    out("\nbuilt %d, failed %d, %llu s\n", ok, bad, armTicksToNs(armGetSystemTick() - t0) / 1000000000);
    pack_free(&pack);
    free(pd);
}

int main(int argc, char *argv[]) {
    consoleInit(NULL);
    ncmInitialize();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    g_log = fopen("sdmc:/2on1-probe.txt", "w");

    out("2on1 installer dry run v6 - building the basic version into sdmc:/2on1-test/\n\n");
    romfsInit();
    dry_run();
    romfsExit();
    out("Report: sdmc:/2on1-probe.txt\n\nPress + to exit\n");
    if (g_log) fclose(g_log);

    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
    ncmExit();
    consoleExit(NULL);
    return 0;
}
