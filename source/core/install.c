#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "install.h"
#include "texops.h"
#include "prosnd.h"
#include "openpak.h"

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
static void marker(const Env *e, char *out) { snprintf(out, PATHMAX, "%s/" DATA_DIR "/installed.txt", e->root); }

int install_state(const Env *e, const Pack *p) {
    char path[PATHMAX];
    marker(e, path);
    if (exists(path)) return STATE_BASIC;
    for (uint32_t i = 0; i < p->nmanaged; i++) { contents(e, p->managed[i], path); if (exists(path)) return STATE_OTHER; }
    return STATE_NONE;
}

static void progress(const Env *e, int done, int total, const char *what) { if (e->progress) e->progress(e->progress_ctx, done, total, what); }

static bool in_stock(const Env *e, const char *rel) {
    for (uint32_t i = 0; e->stock && i < e->nstock; i++) if (!strcmp(e->stock[i], rel)) return true;
    return false;
}

static bool read_stock_file(const Env *e, const char *rel, uint8_t **d, size_t *n) {
    PackTarget t;
    memset(&t, 0, sizeof t);
    snprintf(t.path, sizeof t.path, "%s", rel);
    t.tid = strtoull(rel, NULL, 16);
    const char *why;
    return e->read(e->read_ctx, &t, d, n, &why);
}

// A file of a whole title (see whole_title) that equals its stock file: the system has it, so
// backups leave it out (it would add the title's whole RomFS, ~41 MB, to every backup).
static bool stock_copy(const Env *e, const char *rel, const char *sd) {
    if (!in_stock(e, rel)) return false;
    uint8_t *a, *b; size_t an, bn;
    if (!read_stock_file(e, rel, &a, &an)) return false;
    bool same = false;
    if (read_all(sd, &b, &bn)) { same = an == bn && !memcmp(a, b, an); free(b); }
    free(a);
    return same;
}

// Copy every managed file that exists (and the flags of their titles) into backups/<name>.
static bool backup(const Env *e, const Pack *p, const char *name, int *count) {
    char src[PATHMAX], dst[PATHMAX];
    *count = 0;
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        contents(e, p->managed[i], src);
        if (exists(src) && !stock_copy(e, p->managed[i], src)) {
            snprintf(dst, sizeof dst, "%s/" DATA_DIR "/backups/%s/atmosphere/contents/%s", e->root, name, p->managed[i]);
            if (!copy_file(src, dst)) return false;
            (*count)++;
        }
        flag_of(e, p->managed[i], src);
        snprintf(dst, sizeof dst, "%s/" DATA_DIR "/backups/%s/atmosphere/contents/%.16s/fsmitm.flag", e->root, name, p->managed[i]);
        if (exists(src) && !exists(dst) && !copy_file(src, dst)) return false;
    }
    snprintf(dst, sizeof dst, "%s/" DATA_DIR "/backups/%s", e->root, name);
    if (e->system && exists(dst)) {                          // which system the files were made for
        char info[64];
        int l = snprintf(info, sizeof info, "system %s\n", e->system);
        snprintf(dst, sizeof dst, "%s/" DATA_DIR "/backups/%s/info.txt", e->root, name);
        if (!write_all(dst, info, (size_t)l)) return false;
    }
    return true;
}

void backup_system(const Env *e, const char *name, char *out, size_t n) {
    char path[PATHMAX], t[64];
    uint8_t *d; size_t dn;
    out[0] = 0;
    snprintf(path, sizeof path, "%s/" DATA_DIR "/backups/%s/info.txt", e->root, name);
    if (!read_all(path, &d, &dn)) return;
    snprintf(t, sizeof t, "%.*s", (int)(dn < 63 ? dn : 63), (const char *)d);
    free(d);
    if (strncmp(t, "system ", 7)) return;
    size_t k = strcspn(t + 7, "\r\n");
    snprintf(out, n, "%.*s", (int)k, t + 7);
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

// Backups hold no stock copies (see stock_copy): after a restore, every whole title that has files
// again gets its other stock files back, so it stays whole.
static bool fill_titles(const Env *e) {
    char dir[PATHMAX], dst[PATHMAX];
    for (uint32_t i = 0; e->stock && i < e->nstock; i++) {
        snprintf(dir, sizeof dir, "%s/atmosphere/contents/%.16s/romfs", e->root, e->stock[i]);
        contents(e, e->stock[i], dst);
        if (!whole_title(e->stock[i]) || exists(dst) || !has_files(dir)) continue;
        uint8_t *d; size_t n;
        if (!read_stock_file(e, e->stock[i], &d, &n)) return false;
        bool ok = write_all(dst, d, n);
        free(d);
        if (!ok) return false;
    }
    return true;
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

// Remove <root>/switch/2on1/backups and <root>/switch/2on1 when nothing is left in them.
static void prune_own(const Env *e) {
    char path[PATHMAX];
    snprintf(path, sizeof path, "%s/" DATA_DIR "/backups", e->root);
    rmdir(path);
    snprintf(path, sizeof path, "%s/" DATA_DIR, e->root);
    rmdir(path);
}

// One file to build: a pack target, a Pro sound file made from a stock file, or a stock file as it is.
typedef struct { const PackTarget *t; const PackPro *pro; PackTarget src; int snd; } Job;     // snd: -1 pack, -2 qlaunch, -3 myPage, -4 netConnect, -5 stock file unchanged, >= 0 overlay #
#define JOB_STOCK -5
#define SND_QLAUNCH "0100000000001000/romfs/sound/qlaunch.bfsar"
#define SND_MYPAGE "0100000000001013/romfs/sound/myPage.bfsar"
#define SND_NETCONNECT "0100000000001006/romfs/sound/netConnect.bfsar"

static void add_snd(Job *j, int *n, const char *path, int snd) {
    memset(&j[*n], 0, sizeof *j);
    snprintf(j[*n].src.path, sizeof j[*n].src.path, "%s", path);
    j[*n].src.tid = strtoull(path, NULL, 16);
    j[*n].snd = snd;
    (*n)++;
}

static const char *job_path(const Job *j) { return j->t ? j->t->path : j->src.path; }

bool whole_title(const char *path) {
    return strncmp(path, "0100000000001000", 16) && strncmp(path, "010000000000100C", 16);
}

// The other stock files of every title that has a job (see whole_title). False when such a title has
// none listed (its system files could not be read): without them, ams.mitm would still read the system.
static bool add_stock_jobs(const Env *e, Job *jobs, int *nj) {
    if (!e->stock) return true;
    int built = *nj;
    for (int k = 0; k < built; k++) {
        const char *jp = job_path(&jobs[k]);
        bool listed = false;
        for (uint32_t i = 0; i < e->nstock && !listed; i++) listed = !strncmp(e->stock[i], jp, 16);
        if (whole_title(jp) && !listed) return false;
    }
    for (uint32_t i = 0; i < e->nstock; i++) {
        const char *s = e->stock[i];
        bool title = false, have = false;
        for (int k = 0; k < built && !have; k++) {
            const char *jp = job_path(&jobs[k]);
            if (!strncmp(jp, s, 16)) title = true;
            if (!strcmp(jp, s)) have = true;
        }
        if (title && !have) add_snd(jobs, nj, s, JOB_STOCK);
    }
    return true;
}

// With OpenPak switched on, its icons go into the HOME menu just built (see openpak.h). If that is
// not possible the HOME menu stays as 2on1 built it.
static void brand_home(const Env *e, uint8_t **d, size_t *n) {
    char path[PATHMAX];
    uint8_t *brand; size_t bn;
    snprintf(path, sizeof path, "%s/" OPENPAK_BRAND, e->root);
    if (!read_all(path, &brand, &bn)) return;
    openpak_brand_home(brand, bn, d, n);
    free(brand);
}

static bool build_job(const Env *e, const Job *j, const ProInputs *snd, uint8_t **d, size_t *n, const char **why) {
    uint8_t *stock; size_t sn;
    if (!e->read(e->read_ctx, j->t ? j->t : &j->src, &stock, &sn, why)) return false;
    bool ok;
    if (j->t) {
        Buf out = {0};
        texops_set_art(j->pro ? snd->art : NULL);
        texops_set_hud(j->pro ? snd->hud : NULL);
        ok = pack_build_pro(j->t, j->pro, e->pro_strict, stock, sn, e->sha1, &out, NULL, why);
        texops_set_art(NULL);
        texops_set_hud(NULL);
        *d = out.p; *n = out.n;
        if (!ok) buf_free(&out);
        else if (!strcmp(j->t->path, OPENPAK_HOME)) brand_home(e, d, n);
    } else if (j->snd == -2) { ok = prosnd_qlaunch(stock, sn, snd->sys, snd->sys_n, d, why); *n = sn; }
    else if (j->snd == -3) { ok = prosnd_mypage(stock, sn, snd->sys, snd->sys_n, d, why); *n = sn; }
    else if (j->snd == -4) { ok = prosnd_netconnect(stock, sn, snd->sys, snd->sys_n, d, why); *n = sn; }
    else if (j->snd == JOB_STOCK) { *d = stock; *n = sn; stock = NULL; ok = true; }
    else ok = prosnd_overlay(j->snd, stock, sn, snd->ovl, snd->ovl_n, d, n, why);
    free(stock);
    return ok;
}

bool install_parts(const Env *e, const Pack *p, uint32_t parts, const ProInputs *snd, const char **why) {
    char staging[PATHMAX], path[PATHMAX], dst[PATHMAX];
    if (parts & PARTS_LAYOUT) parts |= PART_BIT(PART_BASE);
    if ((parts & PARTS_SOUND) && (!snd || !snd->sys || !snd->ovl)) return fail(why, "the Switch 2 sound files are missing");
    if ((parts & PART_BIT(PART_ICONS)) && (!snd || !snd->art)) return fail(why, "the Switch 2 icons are missing");
    if ((parts & PART_BIT(PART_HUD)) && (!snd || !snd->hud)) return fail(why, "the Switch 2 HUD font is missing");
    uint32_t pro_mask = (parts & PART_BIT(PART_ICONS) ? PRO_ICONS : 0) | (parts & PART_BIT(PART_HUD) ? PRO_HUD : 0);
    Job *jobs = calloc(p->count + 3 + prosnd_overlay_count() + e->nstock, sizeof *jobs);
    int nj = 0;
    if (!jobs) return fail(why, "out of memory");
    for (uint32_t i = 0; i < p->count; i++) {
        int k = part_of(p->t[i].path);
        if (k < 0 || !(parts & PART_BIT(k))) continue;
        if ((parts & PART_BIT(PART_SND_USER)) && !strcmp(p->t[i].path, SND_MYPAGE)) continue;   // made below
        jobs[nj].t = &p->t[i];
        jobs[nj].pro = pro_mask ? pack_pro(p, &p->t[i], pro_mask) : NULL;
        jobs[nj++].snd = -1;
    }
    if (parts & PART_BIT(PART_SND_HOME)) {
        add_snd(jobs, &nj, SND_QLAUNCH, -2);
        add_snd(jobs, &nj, SND_NETCONNECT, -4);          // Wi-Fi settings: the same button sounds
    }
    if (parts & PART_BIT(PART_SND_USER)) add_snd(jobs, &nj, SND_MYPAGE, -3);
    if (parts & PART_BIT(PART_SND_OVERLAY))
        for (int i = 0; i < prosnd_overlay_count(); i++) {
            snprintf(path, sizeof path, "010000000000100C/romfs/sound/%s.raw", prosnd_overlay_name(i));
            add_snd(jobs, &nj, path, i);
        }
    if (!nj) { free(jobs); return fail(why, "nothing is chosen"); }
    if (!add_stock_jobs(e, jobs, &nj)) { free(jobs); return fail(why, "system file not found"); }
    snprintf(staging, sizeof staging, "%s/" DATA_DIR "/staging", e->root);
    rm_tree(staging);
    int total = nj + 3;
    for (int i = 0; i < nj; i++) {
        progress(e, i, total, job_path(&jobs[i]));
        uint8_t *d = NULL; size_t n = 0;
        bool ok = build_job(e, &jobs[i], snd, &d, &n, why);
        snprintf(path, sizeof path, "%s/%s", staging, job_path(&jobs[i]));
        ok = ok && (write_all(path, d, n) || fail(why, "cannot write to the SD card"));
        free(d);
        if (!ok) { rm_tree(staging); free(jobs); return false; }
    }
    progress(e, nj, total, "backing up current files");
    int saved;
    if (!backup(e, p, e->stamp, &saved)) { rm_tree(staging); free(jobs); return fail(why, "backup failed: nothing was changed"); }
    progress(e, nj + 1, total, "installing");
    if (!remove_managed(e, p)) { free(jobs); return fail(why, "cannot remove old files (restore the backup)"); }
    for (int i = 0; i < nj; i++) {
        snprintf(path, sizeof path, "%s/%s", staging, job_path(&jobs[i]));
        contents(e, job_path(&jobs[i]), dst);
        mkparents(dst);
        if (rename(path, dst) != 0) { free(jobs); return fail(why, "cannot move new files in (restore the backup)"); }
        flag_of(e, job_path(&jobs[i]), dst);
        if (!exists(dst) && !write_all(dst, "", 0)) { free(jobs); return fail(why, "cannot write fsmitm.flag"); }
    }
    free(jobs);
    tidy_flags(e, p);
    prune_dirs(e, p);
    rm_tree(staging);
    marker(e, path);
    char info[96];
    int l = snprintf(info, sizeof info, "basic\nparts %x\nbackup %s\n", (unsigned)parts, e->stamp);
    write_all(path, info, l);
    progress(e, total, total, "done");
    return true;
}

bool install_basic(const Env *e, const Pack *p, const char **why) { return install_parts(e, p, PARTS_LAYOUT, NULL, why); }

uint32_t installed_parts(const Env *e) {
    char path[PATHMAX];
    uint8_t *d; size_t n;
    marker(e, path);
    if (!read_all(path, &d, &n)) return 0;
    char t[128];
    snprintf(t, sizeof t, "%.*s", (int)(n < 127 ? n : 127), (const char *)d);
    free(d);
    const char *s = strstr(t, "\nparts ");
    return s ? (uint32_t)strtoul(s + 7, NULL, 16) : PARTS_LAYOUT | PART_BIT(PART_BASE);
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
    snprintf(path, sizeof path, "%s/" DATA_DIR "/backups/%s", e->root, name);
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
    if (!fill_titles(e)) return fail(why, "copy failed");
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
    snprintf(path, sizeof path, "%s/" DATA_DIR "/backups/%s", e->root, name);
    if (!exists(path)) return fail(why, "backup not found");
    rm_tree(path);
    if (exists(path)) return fail(why, "cannot delete the backup");
    prune_own(e);
    return true;
}

static int cmp_desc(const void *a, const void *b) { return strcmp((const char *)b, (const char *)a); }

int list_backups(const Env *e, char names[][32], int max) {
    char path[PATHMAX];
    snprintf(path, sizeof path, "%s/" DATA_DIR "/backups", e->root);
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
