#include "internal.h"
#include <stdlib.h>

typedef struct {
    char key[200];
    SmmStrs files;
} MelonPkg;

typedef struct {
    MelonPkg *v;
    int n, cap;
} MelonPkgs;

static int record_path(char *out, size_t n)
{
    char sb[SMM_PATH];
    if (!smm_sb_dir(sb, sizeof sb)) return 0;
    smm_join3(out, n, sb, "settings", "melon_files.json");
    return 1;
}

static void pkgs_free(MelonPkgs *l)
{
    for (int i = 0; i < l->n; i++) smm_strs_free(&l->v[i].files);
    free(l->v);
    memset(l, 0, sizeof *l);
}

static MelonPkg *pkgs_add(MelonPkgs *l, const char *key)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 16;
        l->v = smm_xrealloc(l->v, (size_t)l->cap * sizeof(MelonPkg));
    }
    MelonPkg *g = &l->v[l->n++];
    memset(g, 0, sizeof *g);
    smm_copy(g->key, sizeof g->key, key);
    return g;
}

static int pkgs_find(const MelonPkgs *l, const char *key)
{
    for (int i = 0; i < l->n; i++)
        if (smm_strcasecmp(l->v[i].key, key) == 0) return i;
    return -1;
}

static void game_file(const char *rel, const char *suffix, char *out, size_t n)
{
    char game[SMM_PATH], full[SMM_PATH];
    out[0] = 0;
    if (!smm_game_dir(game, sizeof game)) return;
    smm_join(full, sizeof full, game, rel);
    smm_fmt(out, n, "%s%s", full, suffix);
}

static int present(const char *rel)
{
    char on[SMM_PATH], off[SMM_PATH];
    game_file(rel, "", on, sizeof on);
    game_file(rel, ".disabled", off, sizeof off);
    return smm_os_is_file(on) || smm_os_is_file(off);
}

static void pkgs_load(MelonPkgs *l)
{
    char p[SMM_PATH];
    if (!record_path(p, sizeof p)) return;
    SmmBuf b = {0};
    if (smm_file_read(p, &b) != 0) return;
    SmmJson *j = smm_json_parse(b.p, b.n);
    smm_buf_free(&b);
    if (j && j->type == SMM_J_OBJ)
        for (int i = 0; i < j->n; i++) {
            const SmmJson *a = &j->kids[i];
            if (a->type != SMM_J_ARR || pkgs_find(l, a->key) >= 0) continue;
            MelonPkg *g = pkgs_add(l, a->key);
            for (int k = 0; k < a->n; k++)
                if (a->kids[k].type == SMM_J_STR && smm_gd_safe_entry(a->kids[k].str) && present(a->kids[k].str)) smm_strs_add(&g->files, a->kids[k].str);
            if (!g->files.n) l->n--;
        }
    smm_json_free(j);
}

static void pkgs_save(const MelonPkgs *l)
{
    char p[SMM_PATH], d[SMM_PATH];
    if (!record_path(p, sizeof p)) return;
    smm_dirname(p, d, sizeof d);
    smm_os_mkdir_p(d);
    SmmBuf b = {0};
    smm_buf_append(&b, "{", 1);
    for (int i = 0; i < l->n; i++) {
        if (i) smm_buf_append(&b, ",", 1);
        smm_json_escape(&b, l->v[i].key);
        smm_buf_append(&b, ":[", 2);
        for (int k = 0; k < l->v[i].files.n; k++) {
            if (k) smm_buf_append(&b, ",", 1);
            smm_json_escape(&b, l->v[i].files.v[k]);
        }
        smm_buf_append(&b, "]", 1);
    }
    smm_buf_append(&b, "}", 1);
    smm_file_write_atomic(p, b.p, b.n);
    smm_buf_free(&b);
}

static void route(const char *rel, char *out, size_t n, int *keep)
{
    static const char *const folders[] = {"Plugins", "UserLibs", "UserData", "Mods"};
    out[0] = 0;
    *keep = 0;
    for (const char *p = rel; strchr(p, '/'); p = strchr(p, '/') + 1) {
        size_t l = strcspn(p, "/");
        for (int i = 0; i < 4; i++) {
            if (strlen(folders[i]) != l || !smm_starts_with_nocase(p, folders[i])) continue;
            if (i == 3) goto loose;
            smm_fmt(out, n, "%s/%s", folders[i], p + l + 1);
            *keep = i == 2;
            return;
        }
    }
loose:
    if (smm_ends_with_nocase(rel, ".dll")) smm_fmt(out, n, "Mods/%s", smm_basename(rel));
}

int smm_melon_place(const char *content, const char *key)
{
    SmmStrs files = {0}, placed = {0};
    smm_os_walk_files(content, &files);
    size_t root = strlen(content);
    int rc = 0;
    for (int i = 0; i < files.n; i++) {
        char rel[SMM_PATH], to[SMM_PATH], dest[SMM_PATH], off[SMM_PATH];
        smm_copy(rel, sizeof rel, files.v[i] + root + 1);
        for (char *c = rel; *c; c++)
            if (*c == '\\') *c = '/';
        int keep = 0;
        route(rel, to, sizeof to, &keep);
        if (!to[0]) continue;
        game_file(to, "", dest, sizeof dest);
        if (keep && smm_os_exists(dest)) continue;
        game_file(to, ".disabled", off, sizeof off);
        if (smm_os_copy(files.v[i], dest) != 0) {
            rc = -1;
            continue;
        }
        if (smm_ends_with_nocase(to, ".dll")) smm_os_remove(off);
        if (!keep && !smm_starts_with(to, "UserData/") && smm_strs_find(&placed, to, 1) < 0) smm_strs_add(&placed, to);
    }
    smm_strs_free(&files);
    if (placed.n) {
        MelonPkgs l = {0};
        pkgs_load(&l);
        int at = pkgs_find(&l, key);
        MelonPkg *g = at >= 0 ? &l.v[at] : pkgs_add(&l, key);
        for (int i = 0; i < g->files.n; i++) {
            if (smm_strs_find(&placed, g->files.v[i], 1) >= 0) continue;
            char old[SMM_PATH];
            game_file(g->files.v[i], "", old, sizeof old);
            smm_os_remove(old);
            game_file(g->files.v[i], ".disabled", old, sizeof old);
            smm_os_remove(old);
        }
        smm_strs_free(&g->files);
        g->files = placed;
        pkgs_save(&l);
        pkgs_free(&l);
    }
    return rc;
}

static void count_files(const MelonPkg *g, int *on, int *off)
{
    *on = *off = 0;
    for (int i = 0; i < g->files.n; i++) {
        char a[SMM_PATH], b[SMM_PATH];
        game_file(g->files.v[i], "", a, sizeof a);
        game_file(g->files.v[i], ".disabled", b, sizeof b);
        if (!smm_ends_with_nocase(g->files.v[i], ".dll")) continue;
        if (smm_os_is_file(a)) (*on)++;
        else if (smm_os_is_file(b)) (*off)++;
    }
}

int smm_melon_tracked(const char *key, int *on, int *off)
{
    MelonPkgs l = {0};
    pkgs_load(&l);
    int at = pkgs_find(&l, key);
    *on = *off = 0;
    if (at >= 0) count_files(&l.v[at], on, off);
    pkgs_free(&l);
    return at >= 0;
}

int smm_melon_set_enabled(const char *key, int enabled)
{
    MelonPkgs l = {0};
    pkgs_load(&l);
    int at = pkgs_find(&l, key);
    int rc = 0;
    for (int i = 0; at >= 0 && i < l.v[at].files.n; i++) {
        const char *rel = l.v[at].files.v[i];
        if (!smm_ends_with_nocase(rel, ".dll")) continue;
        char on[SMM_PATH], off[SMM_PATH];
        game_file(rel, "", on, sizeof on);
        game_file(rel, ".disabled", off, sizeof off);
        const char *from = enabled ? off : on, *to = enabled ? on : off;
        if (!smm_os_is_file(from)) continue;
        smm_os_remove(to);
        if (smm_os_rename(from, to) != 0) rc = -1;
    }
    pkgs_free(&l);
    return rc;
}

int smm_melon_uninstall(const char *key)
{
    MelonPkgs l = {0};
    pkgs_load(&l);
    int at = pkgs_find(&l, key);
    int rc = 0;
    for (int i = 0; at >= 0 && i < l.v[at].files.n; i++) {
        const char *suffix[] = {"", ".disabled"};
        for (int k = 0; k < 2; k++) {
            char path[SMM_PATH], trash[SMM_PATH];
            game_file(l.v[at].files.v[i], suffix[k], path, sizeof path);
            if (!smm_os_is_file(path)) continue;
            smm_fmt(trash, sizeof trash, "%s.delete", path);
            smm_os_remove(trash);
            if (smm_os_rename(path, trash) != 0) rc = -1;
        }
    }
    if (at >= 0) {
        smm_strs_free(&l.v[at].files);
        memmove(&l.v[at], &l.v[at + 1], (size_t)(l.n - at - 1) * sizeof(MelonPkg));
        l.n--;
        pkgs_save(&l);
    }
    pkgs_free(&l);
    return rc;
}

static int owns(const MelonPkg *g, const char *path)
{
    for (int i = 0; i < g->files.n; i++) {
        char on[SMM_PATH], off[SMM_PATH];
        game_file(g->files.v[i], "", on, sizeof on);
        game_file(g->files.v[i], ".disabled", off, sizeof off);
        if (smm_strcasecmp(path, on) == 0 || smm_strcasecmp(path, off) == 0) return 1;
    }
    return 0;
}

void smm_melon_group(SmmInstalledList *l)
{
    MelonPkgs pkgs = {0};
    pkgs_load(&pkgs);
    int kept = 0;
    for (int i = 0; i < l->n; i++) {
        int mine = 0;
        for (int k = 0; k < pkgs.n && !mine; k++) mine = owns(&pkgs.v[k], l->v[i].path);
        if (!mine) l->v[kept++] = l->v[i];
    }
    l->n = kept;
    for (int k = 0; k < pkgs.n; k++) {
        SmmInstalled m;
        memset(&m, 0, sizeof m);
        smm_copy(m.name, sizeof m.name, pkgs.v[k].key);
        int on, off;
        count_files(&pkgs.v[k], &on, &off);
        m.enabled = on > 0 || !off;
        for (int i = 0; i < pkgs.v[k].files.n; i++) {
            char path[SMM_PATH];
            game_file(pkgs.v[k].files.v[i], "", path, sizeof path);
            if (!smm_os_is_file(path)) game_file(pkgs.v[k].files.v[i], ".disabled", path, sizeof path);
            if (!m.path[0] || smm_starts_with(pkgs.v[k].files.v[i], "Mods/")) smm_copy(m.path, sizeof m.path, path);
            m.size_bytes += smm_os_size(path);
        }
        if (l->n == l->cap) {
            l->cap = l->cap ? l->cap * 2 : 32;
            l->v = smm_xrealloc(l->v, (size_t)l->cap * sizeof(SmmInstalled));
        }
        l->v[l->n++] = m;
    }
    pkgs_free(&pkgs);
}
