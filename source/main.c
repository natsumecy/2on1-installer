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

// Check every target with keys k; if ref is given, compare each section key with ref's.
static void check_all(NcmContentMetaDatabase *db, NcmContentStorage *cs, const Keys *k, const Keys *ref) {
    int ok = 0, diff = 0, missing = 0, unopened = 0;
    u64 done[64];
    int ndone = 0;
    for (size_t i = 0; i < TARGET_COUNT; i++) {
        u64 tid = TARGETS[i].tid;
        bool seen = false;
        for (int j = 0; j < ndone; j++) if (done[j] == tid) seen = true;
        if (seen) continue;
        done[ndone++] = tid;

        int nfiles = 0;
        for (size_t j = i; j < TARGET_COUNT; j++) if (TARGETS[j].tid == tid) nfiles++;
        Romfs r;
        const char *stage;
        Result rc = open_title(db, cs, tid, k, &r, &stage);
        if (R_FAILED(rc)) {
            out("%016llX FAIL at %s (%04d-%04d)\n", tid, stage, 2000 + R_MODULE(rc), R_DESCRIPTION(rc));
            unopened += nfiles;
            continue;
        }
        const char *same_key = "";
        if (ref) {
            Romfs r2;
            if (R_SUCCEEDED(open_title(db, cs, tid, ref, &r2, &stage))) {
                same_key = memcmp(r.key, r2.key, 0x10) ? ", key DIFFERS from prod.keys" : ", key = prod.keys";
                romfs_close(&r2);
            }
        }
        out("%016llX opened (key area %d, gen %d%s)\n", tid, r.key_index, r.key_gen, same_key);
        for (size_t j = i; j < TARGET_COUNT; j++) {
            if (TARGETS[j].tid != tid) continue;
            u8 *buf;
            u64 size;
            rc = romfs_read(&r, TARGETS[j].path, &buf, &size);
            if (R_FAILED(rc)) { missing++; out("    MISS %s\n", TARGETS[j].path); continue; }
            bool same = sha1_is(buf, size, TARGETS[j].sha1);
            free(buf);
            if (same) ok++; else diff++;
            if (g_log) fprintf(g_log, "    %s %s %llu\n", same ? "ok  " : "DIFF", TARGETS[j].path, (unsigned long long)size);
            if (!same) printf("    DIFF %s\n", TARGETS[j].path);
        }
        romfs_close(&r);
    }
    out("\nok %d  diff %d  missing %d  unopened %d  (of %d)\n", ok, diff, missing, unopened, (int)TARGET_COUNT);
}

static void dump_bfsar(NcmContentMetaDatabase *db, NcmContentStorage *cs, const Keys *k) {
    Romfs r;
    const char *stage;
    if (R_FAILED(open_title(db, cs, 0x0100000000001000ULL, k, &r, &stage))) { out("dump: open failed at %s\n", stage); return; }
    u8 *buf;
    u64 size;
    if (R_SUCCEEDED(romfs_read(&r, "/sound/qlaunch.bfsar", &buf, &size))) {
        mkdir("sdmc:/2on1-dump", 0777);
        FILE *f = fopen("sdmc:/2on1-dump/qlaunch.bfsar", "wb");
        bool ok = f && fwrite(buf, 1, size, f) == size;
        if (f) fclose(f);
        out("dump: qlaunch.bfsar %llu bytes -> sdmc:/2on1-dump/ %s\n\n", (unsigned long long)size, ok ? "ok" : "WRITE FAILED");
        free(buf);
    } else out("dump: qlaunch.bfsar not found\n\n");
    romfs_close(&r);
}

static void probe(void) {
    static Keys file_keys, derived;
    bool have_file = keys_from_file(&file_keys, "sdmc:/switch/prod.keys");

    NcmContentMetaDatabase db;
    NcmContentStorage cs;
    Result rc = ncmOpenContentMetaDatabase(&db, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) { out("ncm db %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); return; }
    rc = ncmOpenContentStorage(&cs, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) { out("ncm storage %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); ncmContentMetaDatabaseClose(&db); return; }

    if (have_file) dump_bfsar(&db, &cs, &file_keys);
    else out("no prod.keys: skipping the bfsar dump and the key comparison\n\n");

    // No SD card access while FS is being debugged: close the report first.
    out("Deriving keys on the console (reading FS memory)...\n");
    if (g_log) { fclose(g_log); g_log = NULL; }
    static char dlog[2048];
    dlog[0] = 0;
    bool derived_ok = keys_derive(&derived, dlog, sizeof dlog);
    g_log = fopen("sdmc:/2on1-probe.txt", "a");
    out("%s", dlog);
    if (derived_ok) {
        if (have_file)
            out("header key %s prod.keys\n\n", memcmp(derived.header_key, file_keys.header_key, 0x20) ? "DIFFERS from" : "=");
        check_all(&db, &cs, &derived, have_file ? &file_keys : NULL);
        splCryptoExit();
    } else {
        out("derivation FAILED\n");
    }
    ncmContentStorageClose(&cs);
    ncmContentMetaDatabaseClose(&db);
}

int main(int argc, char *argv[]) {
    consoleInit(NULL);
    ncmInitialize();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    g_log = fopen("sdmc:/2on1-probe.txt", "w");

    out("2on1 installer probe v5 - keys derived on the console\n\n");
    probe();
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
