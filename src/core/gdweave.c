#include "internal.h"
#include <stdlib.h>

#define GD_MAX_DOWNLOAD (256LL * 1024 * 1024)
#define GD_MAX_UNPACKED (1024LL * 1024 * 1024)
#define GD_MAX_ENTRIES 20000

typedef struct {
    char full_name[160];
    char version[48];
    char sha256[72];
    char when[40];
    long long size;
    SmmStrs folders;
    SmmStrs configs;
} GdPkg;

typedef struct {
    GdPkg *v;
    int n, cap;
} GdPkgs;

typedef struct {
    char prefix[SMM_PATH];
    char id[128];
} GdRoot;

typedef struct {
    GdRoot *v;
    int n, cap;
} GdRoots;

static void pkgs_free(GdPkgs *l)
{
    for (int i = 0; i < l->n; i++) {
        smm_strs_free(&l->v[i].folders);
        smm_strs_free(&l->v[i].configs);
    }
    free(l->v);
    memset(l, 0, sizeof *l);
}

static GdPkg *pkgs_add(GdPkgs *l)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 16;
        l->v = smm_xrealloc(l->v, (size_t)l->cap * sizeof(GdPkg));
    }
    GdPkg *g = &l->v[l->n++];
    memset(g, 0, sizeof *g);
    return g;
}

static void pkgs_drop(GdPkgs *l, int i)
{
    smm_strs_free(&l->v[i].folders);
    smm_strs_free(&l->v[i].configs);
    memmove(&l->v[i], &l->v[i + 1], (size_t)(l->n - i - 1) * sizeof(GdPkg));
    l->n--;
}

static int pkgs_find(const GdPkgs *l, const char *full)
{
    for (int i = 0; i < l->n; i++)
        if (smm_strcasecmp(l->v[i].full_name, full) == 0) return i;
    return -1;
}

static int pkgs_owner(const GdPkgs *l, const char *folder)
{
    for (int i = 0; i < l->n; i++)
        if (smm_strs_find(&l->v[i].folders, folder, 1) >= 0) return i;
    return -1;
}

int smm_gd_manifest_path(char *out, size_t n)
{
    char sb[SMM_PATH], d[SMM_PATH];
    if (!smm_sb_dir(sb, sizeof sb)) return 0;
    smm_join(d, sizeof d, sb, "settings");
    smm_join(out, n, d, "gdweave_mods.json");
    return 1;
}

static void read_strs(SmmStrs *s, const SmmJson *a)
{
    if (!a || a->type != SMM_J_ARR) return;
    for (int i = 0; i < a->n; i++)
        if (a->kids[i].type == SMM_J_STR) smm_strs_add(s, a->kids[i].str);
}

static void pkgs_load(GdPkgs *l)
{
    char p[SMM_PATH];
    if (!smm_gd_manifest_path(p, sizeof p)) return;
    SmmBuf b = {0};
    if (smm_file_read(p, &b) != 0) return;
    SmmJson *j = smm_json_parse(b.p, b.n);
    smm_buf_free(&b);
    const SmmJson *arr = smm_json_get(j, "Packages");
    if (arr && arr->type == SMM_J_ARR) {
        for (int i = 0; i < arr->n; i++) {
            const SmmJson *o = &arr->kids[i];
            const char *full = smm_json_str(o, "FullName", "");
            if (o->type != SMM_J_OBJ || !*full || pkgs_find(l, full) >= 0) continue;
            GdPkg *g = pkgs_add(l);
            smm_copy(g->full_name, sizeof g->full_name, full);
            smm_copy(g->version, sizeof g->version, smm_json_str(o, "Version", ""));
            smm_copy(g->sha256, sizeof g->sha256, smm_json_str(o, "Sha256", ""));
            smm_copy(g->when, sizeof g->when, smm_json_str(o, "InstalledUtc", ""));
            g->size = (long long)smm_json_num(o, "Size", 0);
            read_strs(&g->folders, smm_json_get(o, "Folders"));
            read_strs(&g->configs, smm_json_get(o, "Configs"));
        }
    }
    smm_json_free(j);
}

static void write_strs(SmmBuf *b, const char *key, const SmmStrs *s)
{
    smm_buf_printf(b, ",\n      \"%s\": [", key);
    for (int i = 0; i < s->n; i++) {
        if (i) smm_buf_append(b, ", ", 2);
        smm_json_escape(b, s->v[i]);
    }
    smm_buf_append(b, "]", 1);
}

static int pkgs_save(const GdPkgs *l)
{
    char p[SMM_PATH], d[SMM_PATH];
    if (!smm_gd_manifest_path(p, sizeof p)) return -1;
    smm_dirname(p, d, sizeof d);
    smm_os_mkdir_p(d);
    SmmBuf b = {0};
    smm_buf_append(&b, "{\n  \"Packages\": [", 17);
    for (int i = 0; i < l->n; i++) {
        const GdPkg *g = &l->v[i];
        smm_buf_append(&b, i ? ",\n    {\n      \"FullName\": " : "\n    {\n      \"FullName\": ", i ? 26 : 25);
        smm_json_escape(&b, g->full_name);
        smm_buf_append(&b, ",\n      \"Version\": ", 19);
        smm_json_escape(&b, g->version);
        smm_buf_append(&b, ",\n      \"Sha256\": ", 18);
        smm_json_escape(&b, g->sha256);
        smm_buf_printf(&b, ",\n      \"Size\": %lld,\n      \"InstalledUtc\": ", g->size);
        smm_json_escape(&b, g->when);
        write_strs(&b, "Folders", &g->folders);
        write_strs(&b, "Configs", &g->configs);
        smm_buf_append(&b, "\n    }", 6);
    }
    smm_buf_append(&b, l->n ? "\n  ]\n}\n" : "]\n}\n", l->n ? 7 : 4);
    int rc = smm_file_write_atomic(p, b.p, b.n);
    smm_buf_free(&b);
    return rc;
}

int smm_gd_safe_id(const char *id)
{
    size_t n = strlen(id);
    if (n == 0 || n >= 128 || id[0] == '.' || id[n - 1] == ' ' || id[n - 1] == '.') return 0;
    for (const char *c = id; *c; c++)
        if ((unsigned char)*c < 32 || strchr("/\\:<>\"|?*", *c)) return 0;
    return 1;
}

int smm_gd_safe_entry(const char *name)
{
    if (!*name || name[0] == '/' || name[0] == '\\' || strchr(name, ':')) return 0;
    for (const char *p = name; *p; p++) {
        if ((unsigned char)*p < 32) return 0;
        if ((p == name || p[-1] == '/' || p[-1] == '\\') && p[0] == '.' && p[1] == '.' && (p[2] == '/' || p[2] == '\\' || !p[2])) return 0;
    }
    return 1;
}

int smm_gd_check_zip(const SmmZip *z, long long max_total)
{
    if (z->n > GD_MAX_ENTRIES) {
        smm_set_error("The zip has too many files (%d)", z->n);
        return -1;
    }
    long long total = 0;
    for (int i = 0; i < z->n; i++) {
        if (!smm_gd_safe_entry(z->e[i].name)) {
            smm_set_error("The zip has an unsafe path in it (%s), nothing was installed", z->e[i].name);
            return -1;
        }
        total += z->e[i].size;
    }
    if (max_total > 0 && total > max_total) {
        smm_set_error("The zip unpacks to %lld MB, that's over the %lld MB limit", total / (1024 * 1024), max_total / (1024 * 1024));
        return -1;
    }
    return 0;
}

int smm_gd_verify_file(const char *path, const char *sha256, long long size)
{
    if (size > 0 && smm_os_size(path) != size) {
        smm_set_error("The download is %lld bytes but should be %lld, nothing was installed", smm_os_size(path), size);
        return -1;
    }
    if (sha256 && *sha256) {
        char got[72], want[72];
        smm_copy(want, sizeof want, sha256);
        for (char *c = want; *c; c++)
            if (*c >= 'A' && *c <= 'Z') *c += 32;
        if (smm_sha256_file(path, got) != 0 || strcmp(got, want) != 0) {
            smm_set_error("The download failed its checksum, nothing was installed");
            return -1;
        }
    }
    return 0;
}

static int is_dir_entry(const char *name)
{
    size_t l = strlen(name);
    return l && name[l - 1] == '/';
}

static int is_junk(const char *name)
{
    return smm_starts_with_nocase(name, "__MACOSX/") || smm_starts_with(smm_basename(name), "._");
}

static int is_root_extra(const char *name)
{
    static const char *const names[] = {"manifest.json", "icon.png", "README.md", "CHANGELOG.md", "LICENSE", "LICENSE.md", "LICENSE.txt"};
    if (strchr(name, '/')) return 0;
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (smm_strcasecmp(name, names[i]) == 0) return 1;
    return 0;
}

static const char *config_name(const char *name)
{
    if (!smm_starts_with_nocase(name, "GDWeave/configs/")) return NULL;
    const char *rest = name + 16;
    return *rest && !strchr(rest, '/') ? rest : NULL;
}

static int find_roots(const SmmZip *z, GdRoots *out)
{
    for (int i = 0; i < z->n; i++) {
        const char *name = z->e[i].name;
        if (is_dir_entry(name) || is_junk(name) || !strchr(name, '/')) continue;
        if (smm_strcasecmp(smm_basename(name), "manifest.json") != 0) continue;
        SmmBuf b = {0};
        if (smm_zip_extract_mem(z, i, &b) != 0) {
            smm_buf_free(&b);
            smm_set_error("Couldn't read %s in the zip", name);
            return -1;
        }
        SmmJson *j = smm_json_parse(b.p, b.n);
        smm_buf_free(&b);
        const char *id = j && j->type == SMM_J_OBJ ? smm_json_str(j, "Id", NULL) : NULL;
        if (!id) {
            smm_json_free(j);
            continue;
        }
        if (!smm_gd_safe_id(id)) {
            smm_set_error("The mod id \"%s\" isn't a safe folder name", id);
            smm_json_free(j);
            return -1;
        }
        for (int k = 0; k < out->n; k++)
            if (smm_strcasecmp(out->v[k].id, id) == 0) {
                smm_set_error("The zip has the mod %s in it twice", id);
                smm_json_free(j);
                return -1;
            }
        if (out->n == out->cap) {
            out->cap = out->cap ? out->cap * 2 : 4;
            out->v = smm_xrealloc(out->v, (size_t)out->cap * sizeof(GdRoot));
        }
        GdRoot *r = &out->v[out->n++];
        smm_copy(r->id, sizeof r->id, id);
        smm_copy(r->prefix, sizeof r->prefix, name);
        r->prefix[strlen(name) - strlen(smm_basename(name))] = 0;
        smm_json_free(j);
    }
    for (int a = 0; a < out->n; a++)
        for (int b = 0; b < out->n; b++)
            if (a != b && smm_starts_with_nocase(out->v[b].prefix, out->v[a].prefix)) {
                smm_set_error("%s is inside %s in the zip, that layout isn't supported", out->v[b].id, out->v[a].id);
                return -1;
            }
    return 0;
}

static int root_of(const GdRoots *roots, const char *name)
{
    for (int i = 0; i < roots->n; i++)
        if (smm_starts_with_nocase(name, roots->v[i].prefix)) return i;
    return -1;
}

static void temp_dir(const char *tag, char *out, size_t n)
{
    char t[SMM_PATH], name[96];
    smm_os_temp_dir(t, sizeof t);
    smm_os_mkdir_p(t);
    smm_fmt(name, sizeof name, "smm_%s_%lld_%d", tag, smm_os_now(), rand() % 100000);
    smm_join(out, n, t, name);
}

static int extract_to(const SmmZip *z, int i, const char *base, const char *rel)
{
    char dest[SMM_PATH];
    smm_join(dest, sizeof dest, base, rel);
    return smm_zip_extract_file(z, i, dest);
}

int smm_gd_install_zip(const char *zip, const char *full_name, const char *version, const char *sha256, long long size, SmmProgress *p)
{
    char gd[SMM_PATH], mods[SMM_PATH];
    if (!smm_gdweave_dir(gd, sizeof gd) || !smm_gdweave_mods_dir(mods, sizeof mods)) return smm_op_fail(p, "No game path set.");
    if (!*full_name || strpbrk(full_name, "/\\")) return smm_op_fail(p, "%s has an invalid name.", full_name);
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) return smm_op_fail(p, "%s", smm_error());
    GdRoots roots = {0};
    GdPkgs pkgs = {0};
    SmmStrs configs = {0};
    char staging[SMM_PATH] = "";
    int rc = -1;
    if (smm_gd_check_zip(&z, GD_MAX_UNPACKED) != 0 || find_roots(&z, &roots) != 0) {
        smm_op_fail(p, "%s: %s", full_name, smm_error());
        goto out;
    }
    int others = 0;
    for (int i = 0; i < z.n; i++) {
        const char *name = z.e[i].name;
        if (is_dir_entry(name) || is_junk(name) || is_root_extra(name) || root_of(&roots, name) >= 0) continue;
        if (config_name(name)) smm_strs_add(&configs, name);
        else others++;
    }
    if (roots.n == 0 && others > 0) {
        smm_op_fail(p, "%s doesn't have a GDWeave mod in it (no manifest.json with an Id), so it wasn't installed.", full_name);
        goto out;
    }
    pkgs_load(&pkgs);
    for (int i = 0; i < roots.n; i++) {
        int o = pkgs_owner(&pkgs, roots.v[i].id);
        if (o >= 0 && smm_strcasecmp(pkgs.v[o].full_name, full_name) != 0) {
            smm_op_fail(p, "%s wants to install %s, but %s already put it there. Remove %s first.", full_name, roots.v[i].id, pkgs.v[o].full_name, pkgs.v[o].full_name);
            goto out;
        }
    }
    smm_progress(p, 90, "Unpacking %s...", full_name);
    temp_dir("gd", staging, sizeof staging);
    smm_os_mkdir_p(staging);
    for (int i = 0; i < z.n; i++) {
        const char *name = z.e[i].name;
        if (is_dir_entry(name) || is_junk(name)) continue;
        int r = root_of(&roots, name);
        char rel[SMM_PATH];
        if (r >= 0) {
            const char *rest = name + strlen(roots.v[r].prefix);
            if (!*rest) continue;
            smm_join(rel, sizeof rel, roots.v[r].id, rest);
        } else if (config_name(name)) {
            smm_join(rel, sizeof rel, ".configs", config_name(name));
        } else {
            continue;
        }
        if (extract_to(&z, i, staging, rel) != 0) {
            smm_op_fail(p, "Couldn't unpack %s from %s", name, full_name);
            goto out;
        }
    }
    smm_progress(p, 96, "Installing %s...", full_name);
    smm_os_mkdir_p(mods);
    int at = pkgs_find(&pkgs, full_name);
    if (at >= 0) {
        for (int i = 0; i < pkgs.v[at].folders.n; i++) {
            const char *old = pkgs.v[at].folders.v[i];
            int keep = 0;
            for (int k = 0; k < roots.n; k++)
                if (smm_strcasecmp(roots.v[k].id, old) == 0) keep = 1;
            if (keep || !smm_gd_safe_id(old)) continue;
            char path[SMM_PATH];
            smm_join(path, sizeof path, mods, old);
            smm_os_remove_tree(path);
        }
    } else {
        at = pkgs.n;
        pkgs_add(&pkgs);
    }
    GdPkg *g = &pkgs.v[at];
    smm_strs_free(&g->folders);
    for (int i = 0; i < roots.n; i++) {
        char src[SMM_PATH], dest[SMM_PATH];
        smm_join(src, sizeof src, staging, roots.v[i].id);
        smm_join(dest, sizeof dest, mods, roots.v[i].id);
        smm_os_remove_tree(dest);
        if (!smm_os_is_dir(src)) smm_os_mkdir_p(src);
        if (smm_os_move_tree(src, dest) != 0) {
            smm_op_fail(p, "Couldn't move %s into the game folder", roots.v[i].id);
            pkgs_save(&pkgs);
            goto out;
        }
        smm_strs_add(&g->folders, roots.v[i].id);
    }
    char cfg_dir[SMM_PATH];
    smm_join(cfg_dir, sizeof cfg_dir, gd, "configs");
    for (int i = 0; i < configs.n; i++) {
        const char *base = config_name(configs.v[i]);
        char src[SMM_PATH], dest[SMM_PATH], sub[SMM_PATH];
        smm_join(sub, sizeof sub, staging, ".configs");
        smm_join(src, sizeof src, sub, base);
        smm_join(dest, sizeof dest, cfg_dir, base);
        if (smm_os_exists(dest)) continue;
        smm_os_mkdir_p(cfg_dir);
        if (smm_os_copy(src, dest) == 0 && smm_strs_find(&g->configs, base, 1) < 0) smm_strs_add(&g->configs, base);
    }
    smm_copy(g->full_name, sizeof g->full_name, full_name);
    smm_copy(g->version, sizeof g->version, version ? version : "");
    smm_copy(g->sha256, sizeof g->sha256, sha256 ? sha256 : "");
    g->size = size;
    smm_iso_time(smm_os_now(), g->when, sizeof g->when);
    if (pkgs_save(&pkgs) != 0) {
        smm_op_fail(p, "Installed %s but couldn't write the install list", full_name);
        goto out;
    }
    smm_progress(p, 100, "%s installed.", full_name);
    rc = 0;
out:
    if (staging[0]) smm_os_remove_tree(staging);
    smm_zip_close(&z);
    free(roots.v);
    pkgs_free(&pkgs);
    smm_strs_free(&configs);
    return rc;
}

int smm_gd_is_loader_package(const char *full_name)
{
    return smm_strcasecmp(full_name, "NotNet-GDWeave") == 0;
}

int smm_gd_install(const SmmMod *m, SmmProgress *p)
{
    char game[SMM_PATH];
    if (!smm_game_dir(game, sizeof game)) return smm_op_fail(p, "No game path set.");
    if (smm_gd_is_loader_package(m->dll_name)) return smm_loader_install(SMM_LOADER_GDWEAVE, game, p);
    if (!m->download_url[0]) return smm_op_fail(p, "%s has no download link.", m->name);
    if (m->file_size > GD_MAX_DOWNLOAD) return smm_op_fail(p, "%s is %lld MB, over the %lld MB limit.", m->name, m->file_size / (1024 * 1024), GD_MAX_DOWNLOAD / (1024 * 1024));
    char dir[SMM_PATH], zip[SMM_PATH], fn[220];
    temp_dir("dl", dir, sizeof dir);
    smm_os_mkdir_p(dir);
    smm_fmt(fn, sizeof fn, "%s.zip", m->dll_name);
    smm_join(zip, sizeof zip, dir, fn);
    smm_progress(p, 0, "Downloading %s...", m->name);
    int rc = -1;
    if (smm_http_download_max(m->download_url, zip, p, m->name, 0, 85, m->file_size > 0 ? m->file_size : GD_MAX_DOWNLOAD) != 0) {
        smm_op_fail(p, "%s", smm_error());
    } else if (smm_gd_verify_file(zip, NULL, m->file_size) != 0) {
        smm_op_fail(p, "%s: %s", m->name, smm_error());
    } else {
        char sha[72] = "";
        smm_sha256_file(zip, sha);
        rc = smm_gd_install_zip(zip, m->dll_name, m->version, sha, smm_os_size(zip), p);
    }
    smm_os_remove_tree(dir);
    return rc;
}

int smm_gd_loader_from_zip(const char *zip, const char *game_dir, const char *sha256, long long size, SmmProgress *p, void (*wipe)(void))
{
    if (smm_gd_verify_file(zip, sha256, size) != 0) return smm_op_fail(p, "GDWeave: %s", smm_error());
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) return smm_op_fail(p, "%s", smm_error());
    int rc = -1;
    char staging[SMM_PATH] = "";
    if (smm_gd_check_zip(&z, GD_MAX_UNPACKED) != 0) {
        smm_op_fail(p, "GDWeave: %s", smm_error());
        goto out;
    }
    int has_proxy = 0, has_core = 0;
    for (int i = 0; i < z.n; i++) {
        if (smm_strcasecmp(z.e[i].name, "winmm.dll") == 0) has_proxy = 1;
        if (smm_strcasecmp(z.e[i].name, "GDWeave/core/GDWeave.dll") == 0) has_core = 1;
    }
    if (!has_proxy || !has_core) {
        smm_op_fail(p, "That zip doesn't look like GDWeave.");
        goto out;
    }
    smm_progress(p, 88, "Extracting GDWeave...");
    temp_dir("gdl", staging, sizeof staging);
    smm_os_mkdir_p(staging);
    for (int i = 0; i < z.n; i++) {
        const char *name = z.e[i].name;
        if (is_dir_entry(name)) continue;
        int ok = 0;
        if (smm_strcasecmp(name, "winmm.dll") == 0) ok = extract_to(&z, i, staging, "winmm.dll") == 0;
        else if (smm_starts_with_nocase(name, "GDWeave/core/")) ok = extract_to(&z, i, staging, name + 8) == 0;
        else continue;
        if (!ok) {
            smm_op_fail(p, "Couldn't unpack %s", name);
            goto out;
        }
    }
    if (wipe) wipe();
    char gd[SMM_PATH], core[SMM_PATH], src[SMM_PATH], dest[SMM_PATH];
    smm_join(gd, sizeof gd, game_dir, "GDWeave");
    smm_join(core, sizeof core, gd, "core");
    smm_os_mkdir_p(gd);
    smm_os_remove_tree(core);
    smm_join(src, sizeof src, staging, "core");
    if (smm_os_move_tree(src, core) != 0) {
        smm_op_fail(p, "Couldn't copy GDWeave into the game folder");
        goto out;
    }
    smm_join(src, sizeof src, staging, "winmm.dll");
    smm_join(dest, sizeof dest, game_dir, "winmm.dll");
    smm_os_remove(dest);
    if (smm_os_move_tree(src, dest) != 0) {
        smm_op_fail(p, "Couldn't copy winmm.dll into the game folder");
        goto out;
    }
    smm_fmt(src, sizeof src, "%s.disabled", dest);
    smm_os_remove(src);
    const char *subs[] = {"mods", "configs"};
    for (int i = 0; i < 2; i++) {
        smm_join(dest, sizeof dest, gd, subs[i]);
        smm_os_mkdir_p(dest);
    }
    smm_progress(p, 100, "GDWeave installed.");
    rc = 0;
out:
    if (staging[0]) smm_os_remove_tree(staging);
    smm_zip_close(&z);
    return rc;
}

static int folder_state(const char *mods, const char *folder)
{
    char dir[SMM_PATH], f[SMM_PATH];
    smm_join(dir, sizeof dir, mods, folder);
    smm_join(f, sizeof f, dir, "manifest.json");
    if (smm_os_is_file(f)) return 1;
    smm_join(f, sizeof f, dir, "manifest.json.disabled");
    return smm_os_is_file(f) ? 0 : -1;
}

static void add_entry(SmmInstalledList *l, const SmmInstalled *m)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 32;
        l->v = smm_xrealloc(l->v, (size_t)l->cap * sizeof(SmmInstalled));
    }
    l->v[l->n++] = *m;
}

static void folder_version(const char *dir, int enabled, char *out, size_t n)
{
    char f[SMM_PATH];
    smm_join(f, sizeof f, dir, enabled ? "manifest.json" : "manifest.json.disabled");
    SmmBuf b = {0};
    out[0] = 0;
    if (smm_file_read(f, &b) == 0) {
        SmmJson *j = smm_json_parse(b.p, b.n);
        smm_copy(out, n, smm_json_str(smm_json_get(j, "Metadata"), "Version", ""));
        smm_json_free(j);
    }
    smm_buf_free(&b);
}

int smm_gd_scan(SmmInstalledList *out)
{
    char mods[SMM_PATH];
    if (!smm_gdweave_mods_dir(mods, sizeof mods)) return 0;
    GdPkgs pkgs = {0};
    pkgs_load(&pkgs);
    int changed = 0;
    for (int i = pkgs.n - 1; i >= 0; i--) {
        GdPkg *g = &pkgs.v[i];
        if (g->folders.n == 0) continue;
        for (int k = g->folders.n - 1; k >= 0; k--)
            if (!smm_gd_safe_id(g->folders.v[k]) || folder_state(mods, g->folders.v[k]) < 0) {
                smm_strs_remove(&g->folders, g->folders.v[k]);
                changed = 1;
            }
        if (g->folders.n == 0) {
            pkgs_drop(&pkgs, i);
            changed = 1;
        }
    }
    if (changed) pkgs_save(&pkgs);
    SmmDirList l = {0};
    if (smm_os_list(mods, &l) == 0) {
        for (int i = 0; i < l.n; i++) {
            if (!l.v[i].is_dir) continue;
            int st = folder_state(mods, l.v[i].name);
            if (st < 0) continue;
            char dir[SMM_PATH];
            smm_join(dir, sizeof dir, mods, l.v[i].name);
            int o = pkgs_owner(&pkgs, l.v[i].name);
            const char *name = o >= 0 ? pkgs.v[o].full_name : l.v[i].name;
            int found = -1;
            for (int k = 0; k < out->n; k++)
                if (smm_strcasecmp(out->v[k].name, name) == 0) found = k;
            if (found >= 0) {
                out->v[found].enabled |= st;
                out->v[found].size_bytes += smm_os_tree_size(dir);
                continue;
            }
            SmmInstalled m;
            memset(&m, 0, sizeof m);
            smm_copy(m.name, sizeof m.name, name);
            smm_copy(m.path, sizeof m.path, dir);
            m.enabled = st;
            m.is_folder = 1;
            m.size_bytes = smm_os_tree_size(dir);
            if (o >= 0) smm_copy(m.known_version, sizeof m.known_version, pkgs.v[o].version);
            else folder_version(dir, st, m.known_version, sizeof m.known_version);
            add_entry(out, &m);
        }
    }
    smm_dirlist_free(&l);
    pkgs_free(&pkgs);
    return out->n;
}

static void folders_for(const GdPkgs *pkgs, const char *mods, const char *name, SmmStrs *out)
{
    int at = pkgs_find(pkgs, name);
    if (at >= 0) {
        for (int i = 0; i < pkgs->v[at].folders.n; i++)
            if (smm_gd_safe_id(pkgs->v[at].folders.v[i])) smm_strs_add(out, pkgs->v[at].folders.v[i]);
        return;
    }
    if (smm_gd_safe_id(name) && folder_state(mods, name) >= 0) smm_strs_add(out, name);
}

int smm_gd_set_enabled(const char *name, int enabled)
{
    char mods[SMM_PATH];
    if (!smm_gdweave_mods_dir(mods, sizeof mods)) return -1;
    GdPkgs pkgs = {0};
    SmmStrs folders = {0};
    pkgs_load(&pkgs);
    folders_for(&pkgs, mods, name, &folders);
    int rc = folders.n ? 0 : -1;
    for (int i = 0; i < folders.n; i++) {
        char dir[SMM_PATH], on[SMM_PATH], off[SMM_PATH];
        smm_join(dir, sizeof dir, mods, folders.v[i]);
        smm_join(on, sizeof on, dir, "manifest.json");
        smm_join(off, sizeof off, dir, "manifest.json.disabled");
        if (enabled && smm_os_is_file(off) && !smm_os_is_file(on)) {
            if (smm_os_rename(off, on) != 0) rc = -1;
        } else if (!enabled && smm_os_is_file(on)) {
            smm_os_remove(off);
            if (smm_os_rename(on, off) != 0) rc = -1;
        }
    }
    smm_strs_free(&folders);
    pkgs_free(&pkgs);
    return rc;
}

int smm_gd_uninstall(const char *name)
{
    char mods[SMM_PATH];
    if (!smm_gdweave_mods_dir(mods, sizeof mods)) return -1;
    GdPkgs pkgs = {0};
    SmmStrs folders = {0};
    pkgs_load(&pkgs);
    folders_for(&pkgs, mods, name, &folders);
    int rc = 0;
    for (int i = 0; i < folders.n; i++) {
        char dir[SMM_PATH];
        smm_join(dir, sizeof dir, mods, folders.v[i]);
        if (smm_os_remove_tree(dir) != 0 && smm_os_exists(dir)) rc = -1;
    }
    int at = pkgs_find(&pkgs, name);
    if (at < 0 && folders.n == 1) at = pkgs_owner(&pkgs, folders.v[0]);
    if (at >= 0) {
        pkgs_drop(&pkgs, at);
        pkgs_save(&pkgs);
    } else if (folders.n == 0) {
        rc = -1;
    }
    smm_strs_free(&folders);
    pkgs_free(&pkgs);
    return rc;
}

static int count_states(const char *full_name, int *on, int *off)
{
    char mods[SMM_PATH];
    *on = *off = 0;
    if (!smm_gdweave_mods_dir(mods, sizeof mods)) return 0;
    GdPkgs pkgs = {0};
    pkgs_load(&pkgs);
    int at = pkgs_find(&pkgs, full_name), meta = 0;
    if (at >= 0) {
        meta = pkgs.v[at].folders.n == 0;
        for (int i = 0; i < pkgs.v[at].folders.n; i++) {
            int st = smm_gd_safe_id(pkgs.v[at].folders.v[i]) ? folder_state(mods, pkgs.v[at].folders.v[i]) : -1;
            if (st == 1) (*on)++;
            else if (st == 0) (*off)++;
        }
    }
    pkgs_free(&pkgs);
    return meta;
}

int smm_gd_is_installed(const char *full_name)
{
    int on, off;
    int meta = count_states(full_name, &on, &off);
    return meta || on > 0;
}

int smm_gd_is_disabled(const char *full_name)
{
    int on, off;
    count_states(full_name, &on, &off);
    return on == 0 && off > 0;
}
