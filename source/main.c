// 2on1 installer - probe v3: try several ways of opening each system title's
// romfs, log every result, and check the files with the first way that works.
// Read-only for the system: the only file written is the report on the SD card.
//
// Findings so far (23.5.0, Atmosphere, 2on1 v284 installed):
//   v1 fsOpenDataStorageByProgramId: only qlaunch opened, and layeredfs handed
//      back the installed theme files; others 2002-6605, overlay 2002-6400.
//   v2 ncm path + fsOpenFileSystemWithId(ContentData): the 081E data archive
//      opened and was stock (layeredfs bypassed); program NCAs 2002-6000.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include "targets.h"

#define DATA_ARCHIVE_MIN 0x0100000000000800ULL
#define DATA_ARCHIVE_MAX 0x0100000000000FFFULL
#define IS_DATA(t) ((t) >= DATA_ARCHIVE_MIN && (t) <= DATA_ARCHIVE_MAX)

static FILE *g_log;
static char g_path[FS_MAX_PATH];

static void out(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt); vprintf(fmt, a); va_end(a);
    if (g_log) { va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a); }
    consoleUpdate(NULL);
}

static Result nca_path(u64 tid) {
    NcmContentMetaDatabase db;
    NcmContentStorage cs;
    g_path[0] = 0;
    Result rc = ncmOpenContentMetaDatabase(&db, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) return rc;
    rc = ncmOpenContentStorage(&cs, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) { ncmContentMetaDatabaseClose(&db); return rc; }
    NcmContentMetaKey key;
    NcmContentId cid;
    rc = ncmContentMetaDatabaseGetLatestContentMetaKey(&db, &key, tid);
    if (R_SUCCEEDED(rc))
        rc = ncmContentMetaDatabaseGetContentIdByType(&db, &cid, &key,
                 IS_DATA(tid) ? NcmContentType_Data : NcmContentType_Program);
    if (R_SUCCEEDED(rc)) rc = ncmContentStorageGetPath(&cs, g_path, sizeof g_path, &cid);
    ncmContentStorageClose(&cs);
    ncmContentMetaDatabaseClose(&db);
    return rc;
}

static Result with_fs_type(u64 tid, int type) {
    if (!g_path[0]) return MAKERESULT(Module_Libnx, LibnxError_NotFound);
    FsFileSystem fs;
    Result rc = fsOpenFileSystemWithId(&fs, tid, (FsFileSystemType)type, g_path, FsContentAttributes_All);
    if (R_FAILED(rc)) return rc;
    if (fsdevMountDevice("sys", fs) < 0) return MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
    return 0;
}

static Result s_rom(u64 tid)     { return with_fs_type(tid, 1); }   // FileSystemProxyType Rom
static Result s_data(u64 tid)    { return with_fs_type(tid, FsFileSystemType_ContentData); }
static Result s_package(u64 tid) { return with_fs_type(tid, FsFileSystemType_ApplicationPackage); }
static Result s_by_data_id(u64 tid) {
    FsStorage st;
    Result rc = fsOpenDataStorageByDataId(&st, tid, NcmStorageId_BuiltInSystem);
    if (R_FAILED(rc)) return rc;
    return romfsMountFromStorage(st, 0, "sys");
}
static Result s_by_program(u64 tid) { return romfsMountDataStorageFromProgram(tid, "sys"); }

typedef struct { const char *name; Result (*open)(u64); bool romfs; } Strategy;
static const Strategy STRATEGIES[] = {
    {"nca-rom",     s_rom,        false},
    {"nca-data",    s_data,       false},
    {"nca-package", s_package,    false},
    {"by-data-id",  s_by_data_id, true},
    {"by-program",  s_by_program, true},
};
#define N_STRAT (sizeof(STRATEGIES) / sizeof(STRATEGIES[0]))

static void unmount(const Strategy *s) {
    if (s->romfs) romfsUnmount("sys"); else fsdevUnmountDevice("sys");
}

// 0 = match, 1 = differs, -1 = missing
static int check(const char *path, const char *want, long *size) {
    char full[256];
    snprintf(full, sizeof full, "sys:%s", path);
    FILE *f = fopen(full, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *buf = malloc(*size);
    if (!buf) { fclose(f); return -1; }
    fread(buf, 1, *size, f);
    fclose(f);
    u8 h[SHA1_HASH_SIZE];
    sha1CalculateHash(h, buf, *size);
    free(buf);
    char hex[SHA1_HASH_SIZE * 2 + 1];
    for (int i = 0; i < SHA1_HASH_SIZE; i++) sprintf(hex + i * 2, "%02x", h[i]);
    return strcmp(hex, want) ? 1 : 0;
}

int main(int argc, char *argv[]) {
    consoleInit(NULL);
    ncmInitialize();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    g_log = fopen("sdmc:/2on1-probe.txt", "w");

    out("2on1 installer probe v3 - which way opens each system title?\n\n");
    int ok = 0, diff = 0, missing = 0, unopened = 0;
    u64 done[64];
    int ndone = 0;
    for (size_t i = 0; i < TARGET_COUNT; i++) {
        u64 tid = TARGETS[i].tid;
        bool seen = false;
        for (int k = 0; k < ndone; k++) if (done[k] == tid) seen = true;
        if (seen) continue;
        done[ndone++] = tid;

        Result prc = nca_path(tid);
        out("%016llX ncm %s %s\n", tid, R_SUCCEEDED(prc) ? "ok" : "FAIL", g_path);
        const Strategy *used = NULL;
        for (size_t s = 0; s < N_STRAT; s++) {           // try each, close it again
            Result rc = STRATEGIES[s].open(tid);
            if (R_SUCCEEDED(rc)) {
                out("  %-11s ok\n", STRATEGIES[s].name);
                unmount(&STRATEGIES[s]);
                if (!used) used = &STRATEGIES[s];
            } else {
                out("  %-11s %04d-%04d\n", STRATEGIES[s].name, 2000 + R_MODULE(rc), R_DESCRIPTION(rc));
            }
        }
        if (used && R_FAILED(used->open(tid))) used = NULL;  // reopen the first that worked
        for (size_t j = i; j < TARGET_COUNT; j++) {
            if (TARGETS[j].tid != tid) continue;
            if (!used) { unopened++; continue; }
            long size = 0;
            int r = check(TARGETS[j].path, TARGETS[j].sha1, &size);
            if (r == 0) ok++; else if (r == 1) diff++; else missing++;
            out("    %s %s %ld\n", r == 0 ? "ok  " : r == 1 ? "DIFF" : "MISS", TARGETS[j].path, size);
        }
        if (used) { out("  -> checked with %s\n", used->name); unmount(used); }
    }
    out("\nok %d  diff %d  missing %d  unopened %d  (of %d)\n", ok, diff, missing, unopened, (int)TARGET_COUNT);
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
