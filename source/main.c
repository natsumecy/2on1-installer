// 2on1 installer - step 1 probe: read the console's own system romfs and
// compare every file the basic build patches with its known stock SHA-1.
// Read-only: writes nothing to the SD card.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include "targets.h"

#define DATA_ARCHIVE_MIN 0x0100000000000800ULL
#define DATA_ARCHIVE_MAX 0x0100000000000FFFULL

static Result mount(u64 tid) {
    if (tid >= DATA_ARCHIVE_MIN && tid <= DATA_ARCHIVE_MAX)
        return romfsMountFromDataArchive(tid, NcmStorageId_BuiltInSystem, "sys");
    return romfsMountDataStorageFromProgram(tid, "sys");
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
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    printf("2on1 installer probe - reading system romfs (read-only)\n\n");
    consoleUpdate(NULL);

    int ok = 0, diff = 0, missing = 0, mountfail = 0;
    u64 mounted = 0;
    FILE *log = fopen("sdmc:/2on1-probe.txt", "w");   // only the report, nothing else
    for (size_t i = 0; i < TARGET_COUNT; i++) {
        const Target *t = &TARGETS[i];
        if (t->tid != mounted) {
            if (mounted) romfsUnmount("sys");
            mounted = 0;
            Result rc = mount(t->tid);
            if (R_FAILED(rc)) {
                printf("MOUNT FAIL %016llX rc=0x%x\n", t->tid, rc);
                if (log) fprintf(log, "MOUNT FAIL %016llX rc=0x%x\n", t->tid, rc);
                mountfail++;
                continue;
            }
            mounted = t->tid;
        }
        long size = 0;
        int r = check(t->path, t->sha1, &size);
        const char *tag = r == 0 ? "ok  " : r == 1 ? "DIFF" : "MISS";
        if (r == 0) ok++; else if (r == 1) diff++; else missing++;
        if (r != 0) printf("%s %016llX%s\n", tag, t->tid, t->path);
        if (log) fprintf(log, "%s %016llX%s %ld\n", tag, t->tid, t->path, size);
        consoleUpdate(NULL);
    }
    if (mounted) romfsUnmount("sys");
    if (log) {
        fprintf(log, "\nok %d  diff %d  missing %d  mountfail %d\n", ok, diff, missing, mountfail);
        fclose(log);
    }
    printf("\nok %d  diff %d  missing %d  mount fail %d  (of %d)\n", ok, diff, missing, mountfail, (int)TARGET_COUNT);
    printf("Report: sdmc:/2on1-probe.txt\n\nPress + to exit\n");

    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
    return 0;
}
