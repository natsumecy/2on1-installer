#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "install.h"

#define PATHMAX 512
static bool fail(const char **why, const char *w) { *why = w; return false; }

static void mkparents(const char *path) {
    char t[PATHMAX];
    snprintf(t, sizeof t, "%s", path);
    for (char *p = t + 1; *p; p++)
        if (*p == '/' && p[-1] != ':') { *p = 0; mkdir(t, 0777); *p = '/'; }
}

static bool exists(const char *path) { struct stat st; return stat(path, &st) == 0; }

static bool read_all(const char *path, uint8_t **d, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    *d = malloc(l > 0 ? l : 1); *n = l;
    bool ok = *d && fread(*d, 1, l, f) == (size_t)l;
    fclose(f);
    if (!ok) free(*d);
    return ok;
}

static bool write_all(const char *path, const void *d, size_t n) {
    mkparents(path);
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

static bool copy_file(const char *src, const char *dst) {
    uint8_t *d; size_t n;
    if (!read_all(src, &d, &n)) return false;
    bool ok = write_all(dst, d, n);
    free(d);
    return ok;
}

static void rm_tree(const char *path) {
    DIR *dir = opendir(path);
    if (!dir) { remove(path); return; }
    struct dirent *de;
    char sub[PATHMAX];
    while ((de = readdir(dir))) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        snprintf(sub, sizeof sub, "%s/%s", path, de->d_name);
        rm_tree(sub);
    }
    closedir(dir);
    rmdir(path);
}

static void contents(const Env *e, const char *rel, char *out) { snprintf(out, PATHMAX, "%s/atmosphere/contents/%s", e->root, rel); }
static void flag_of(const Env *e, const char *rel, char *out) { snprintf(out, PATHMAX, "%s/atmosphere/contents/%.16s/fsmitm.flag", e->root, rel); }
static void marker(const Env *e, char *out) { snprintf(out, PATHMAX, "%s/2on1/installed.txt", e->root); }

int install_state(const Env *e, const Pack *p) {
    char path[PATHMAX];
    marker(e, path);
    if (exists(path)) return STATE_BASIC;
    for (uint32_t i = 0; i < p->nmanaged; i++) { contents(e, p->managed[i], path); if (exists(path)) return STATE_OTHER; }
    return STATE_NONE;
}

static void progress(const Env *e, int done, int total, const char *what) { if (e->progress) e->progress(e->progress_ctx, done, total, what); }

// Copy every managed file that exists (and the flags of their titles) into backups/<name>.
static bool backup(const Env *e, const Pack *p, const char *name, int *count) {
    char src[PATHMAX], dst[PATHMAX];
    *count = 0;
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        contents(e, p->managed[i], src);
        if (exists(src)) {
            snprintf(dst, sizeof dst, "%s/2on1/backups/%s/atmosphere/contents/%s", e->root, name, p->managed[i]);
            if (!copy_file(src, dst)) return false;
            (*count)++;
        }
        flag_of(e, p->managed[i], src);
        snprintf(dst, sizeof dst, "%s/2on1/backups/%s/atmosphere/contents/%.16s/fsmitm.flag", e->root, name, p->managed[i]);
        if (exists(src) && !exists(dst) && !copy_file(src, dst)) return false;
    }
    return true;
}

static bool remove_managed(const Env *e, const Pack *p) {
    char path[PATHMAX];
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        contents(e, p->managed[i], path);
        if (exists(path) && remove(path) != 0) return false;
    }
    return true;
}

// Remove a title's fsmitm.flag when its romfs folder holds no files any more.
static bool has_files(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return false;
    struct dirent *de;
    char sub[PATHMAX];
    bool any = false;
    while (!any && (de = readdir(d))) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        snprintf(sub, sizeof sub, "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(sub, &st) == 0) any = S_ISDIR(st.st_mode) ? has_files(sub) : true;
    }
    closedir(d);
    return any;
}

static void tidy_flags(const Env *e, const Pack *p) {
    char dir[PATHMAX], flag[PATHMAX];
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        snprintf(dir, sizeof dir, "%s/atmosphere/contents/%.16s/romfs", e->root, p->managed[i]);
        flag_of(e, p->managed[i], flag);
        if (exists(flag) && !has_files(dir)) remove(flag);
    }
}

// Remove folders left empty under atmosphere/contents/<title>/ (rmdir fails on non-empty ones,
// so other mods' files and folders are never touched).
static void prune_dirs(const Env *e, const Pack *p) {
    char path[PATHMAX], top[PATHMAX];
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        contents(e, p->managed[i], path);
        snprintf(top, sizeof top, "%s/atmosphere/contents/%.16s", e->root, p->managed[i]);
        char *s;
        while ((s = strrchr(path, '/')) && (size_t)(s - path) >= strlen(top)) {
            *s = 0;
            if (rmdir(path) != 0) break;
        }
    }
}

// Remove <root>/2on1/backups and <root>/2on1 when nothing is left in them.
static void prune_own(const Env *e) {
    char path[PATHMAX];
    snprintf(path, sizeof path, "%s/2on1/backups", e->root);
    rmdir(path);
    snprintf(path, sizeof path, "%s/2on1", e->root);
    rmdir(path);
}

bool install_basic(const Env *e, const Pack *p, const char **why) {
    char staging[PATHMAX], path[PATHMAX], dst[PATHMAX];
    snprintf(staging, sizeof staging, "%s/2on1/staging", e->root);
    rm_tree(staging);
    int total = p->count + 3;
    for (uint32_t i = 0; i < p->count; i++) {
        const PackTarget *t = &p->t[i];
        progress(e, i, total, t->path);
        uint8_t *stock; size_t n;
        if (!e->read(e->read_ctx, t, &stock, &n, why)) return false;
        Buf out = {0};
        bool ok = pack_build(t, stock, n, e->sha1, &out, why);
        free(stock);
        snprintf(path, sizeof path, "%s/%s", staging, t->path);
        ok = ok && (write_all(path, out.p, out.n) || fail(why, "cannot write to the SD card"));
        buf_free(&out);
        if (!ok) { rm_tree(staging); return false; }
    }
    progress(e, p->count, total, "backing up current files");
    int saved;
    if (!backup(e, p, e->stamp, &saved)) return fail(why, "backup failed: nothing was changed");
    progress(e, p->count + 1, total, "installing");
    if (!remove_managed(e, p)) return fail(why, "cannot remove old files (restore the backup)");
    for (uint32_t i = 0; i < p->count; i++) {
        snprintf(path, sizeof path, "%s/%s", staging, p->t[i].path);
        contents(e, p->t[i].path, dst);
        mkparents(dst);
        if (rename(path, dst) != 0) return fail(why, "cannot move new files in (restore the backup)");
        flag_of(e, p->t[i].path, dst);
        if (!exists(dst) && !write_all(dst, "", 0)) return fail(why, "cannot write fsmitm.flag");
    }
    tidy_flags(e, p);
    prune_dirs(e, p);
    rm_tree(staging);
    marker(e, path);
    char info[96];
    int l = snprintf(info, sizeof info, "basic\nbackup %s\n", e->stamp);
    write_all(path, info, l);
    progress(e, total, total, "done");
    return true;
}

bool uninstall_all(const Env *e, const Pack *p, const char **why) {
    char name[64], path[PATHMAX];
    snprintf(name, sizeof name, "%s", e->stamp);
    int saved;
    progress(e, 0, 3, "backing up current files");
    if (!backup(e, p, name, &saved)) return fail(why, "backup failed: nothing was changed");
    progress(e, 1, 3, "removing");
    if (!remove_managed(e, p)) return fail(why, "cannot remove files");
    tidy_flags(e, p);
    prune_dirs(e, p);
    marker(e, path);
    remove(path);
    prune_own(e);
    progress(e, 3, 3, "done");
    return true;
}

bool restore_backup(const Env *e, const Pack *p, const char *name, const char **why) {
    char src[PATHMAX], dst[PATHMAX], path[PATHMAX];
    snprintf(path, sizeof path, "%s/2on1/backups/%s", e->root, name);
    if (!exists(path)) return fail(why, "backup not found");
    progress(e, 0, 2, "removing current files");
    if (!remove_managed(e, p)) return fail(why, "cannot remove files");
    progress(e, 1, 2, "restoring");
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        snprintf(src, sizeof src, "%s/atmosphere/contents/%s", path, p->managed[i]);
        contents(e, p->managed[i], dst);
        if (exists(src) && !copy_file(src, dst)) return fail(why, "copy failed");
        snprintf(src, sizeof src, "%s/atmosphere/contents/%.16s/fsmitm.flag", path, p->managed[i]);
        flag_of(e, p->managed[i], dst);
        if (exists(src) && !exists(dst) && !copy_file(src, dst)) return fail(why, "copy failed");
    }
    tidy_flags(e, p);
    prune_dirs(e, p);
    marker(e, path);
    remove(path);
    progress(e, 2, 2, "done");
    return true;
}

bool delete_backup(const Env *e, const char *name, const char **why) {
    char path[PATHMAX];
    if (!name[0] || strchr(name, '/') || name[0] == '.') return fail(why, "bad backup name");
    snprintf(path, sizeof path, "%s/2on1/backups/%s", e->root, name);
    if (!exists(path)) return fail(why, "backup not found");
    rm_tree(path);
    if (exists(path)) return fail(why, "cannot delete the backup");
    prune_own(e);
    return true;
}

static int cmp_desc(const void *a, const void *b) { return strcmp((const char *)b, (const char *)a); }

int list_backups(const Env *e, char names[][32], int max) {
    char path[PATHMAX];
    snprintf(path, sizeof path, "%s/2on1/backups", e->root);
    DIR *d = opendir(path);
    if (!d) return 0;
    int n = 0;
    struct dirent *de;
    while (n < max && (de = readdir(d)))
        if (de->d_name[0] != '.' && strlen(de->d_name) < 32) snprintf(names[n++], 32, "%s", de->d_name);
    closedir(d);
    qsort(names, n, 32, cmp_desc);
    return n;
}
