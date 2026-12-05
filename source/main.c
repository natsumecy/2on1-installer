// 2on1 installer - probe v4: decrypt each system title's NCA ourselves and
// check every file the basic build patches against its stock SHA-1.
// Read-only for the system: the only file written is the report on the SD card.
//
// Why: no public fs API opens a system program's RomFS (probes v1-v3:
// fsOpenDataStorageByProgramId only works for running qlaunch and returns
// layeredfs theme files; fsOpenFileSystemWithId fails 2002-6000/6001).
// Keys: v4 reads Lockpick_RCM's prod.keys; on-console derivation comes next.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include "keys.h"
#include "nca.h"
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

static void probe(void) {
    static Keys keys;
    if (!keys_from_file(&keys, "sdmc:/switch/prod.keys")) {
        out("No usable sdmc:/switch/prod.keys (header_key missing)\n");
        return;
    }
    int n[3] = {0};
    for (int k = 0; k < 3; k++) for (int i = 0; i < 0x20; i++) if (keys.have_kak[k] & (1u << i)) n[k]++;
    out("prod.keys: header key ok, key area keys app %d / ocean %d / system %d\n\n", n[0], n[1], n[2]);

    NcmContentMetaDatabase db;
    NcmContentStorage cs;
    Result rc = ncmOpenContentMetaDatabase(&db, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) { out("ncm db %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); return; }
    rc = ncmOpenContentStorage(&cs, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) { out("ncm storage %04d-%04d\n", 2000 + R_MODULE(rc), R_DESCRIPTION(rc)); ncmContentMetaDatabaseClose(&db); return; }

    int ok = 0, diff = 0, missing = 0, unopened = 0;
    u64 done[64];
    int ndone = 0;
    for (size_t i = 0; i < TARGET_COUNT; i++) {
        u64 tid = TARGETS[i].tid;
        bool seen = false;
        for (int k = 0; k < ndone; k++) if (done[k] == tid) seen = true;
        if (seen) continue;
        done[ndone++] = tid;

        int nfiles = 0;
        for (size_t j = i; j < TARGET_COUNT; j++) if (TARGETS[j].tid == tid) nfiles++;
        NcmContentId cid;
        Romfs r;
        const char *stage = "ncm lookup";
        rc = content_id(&db, tid, &cid);
        if (R_SUCCEEDED(rc)) rc = romfs_open(&r, &cs, &cid, &keys, &stage);
        if (R_FAILED(rc)) {
            out("%016llX FAIL at %s (%04d-%04d)\n", tid, stage, 2000 + R_MODULE(rc), R_DESCRIPTION(rc));
            unopened += nfiles;
            continue;
        }
        out("%016llX opened (key area %d, gen %d)\n", tid, r.key_index, r.key_gen);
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
    ncmContentStorageClose(&cs);
    ncmContentMetaDatabaseClose(&db);
    out("\nok %d  diff %d  missing %d  unopened %d  (of %d)\n", ok, diff, missing, unopened, (int)TARGET_COUNT);
}

int main(int argc, char *argv[]) {
    consoleInit(NULL);
    ncmInitialize();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    g_log = fopen("sdmc:/2on1-probe.txt", "w");

    out("2on1 installer probe v4b - decrypting system NCAs (prod.keys)\n\n");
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
