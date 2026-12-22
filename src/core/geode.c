#include "internal.h"
#include <stdlib.h>

#define GEODE_API "https://api.geode-sdk.org/v1"
#define GEODE_SITE "https://geode-sdk.org/mods/"
#define GEODE_PAGE 100
#define GEODE_MAX_PAGES 40
#define GEODE_TTL 600
#define GEODE_MAX_DOWNLOAD (256LL * 1024 * 1024)
#define GEODE_MAX_DEPTH 24

typedef struct {
    char tag[32];
    char gd[16];
    char url[512];
    char hash[72];
} GeodeLoader;

int smm_geode_safe_id(const char *id)
{
    size_t n = strlen(id);
    if (n == 0 || n >= 96 || id[0] == '.' || id[n - 1] == '.') return 0;
    for (const char *c = id; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("._-", *c))) return 0;
    return 1;
}

static const char *bare(const char *v)
{
    return *v == 'v' || *v == 'V' ? v + 1 : v;
}

static int compare_versions(const char *a, const char *b)
{
    a = bare(a);
    b = bare(b);
    for (int i = 0; i < 3; i++) {
        long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
        if (x != y) return x < y ? -1 : 1;
        if (*a == '.') a++;
        if (*b == '.') b++;
    }
    if (*a == '-' && *b != '-') return -1;
    if (*b == '-' && *a != '-') return 1;
    return strcmp(a, b);
}

int smm_geode_satisfies(const char *have, const char *want)
{
    if (!*want || !strcmp(want, "*")) return 1;
    size_t op = strspn(want, "<>=");
    int c = compare_versions(have, want + op);
    if (op == 1 && want[0] == '=') return c == 0;
    if (op == 1 && want[0] == '<') return c < 0;
    if (op == 1 && want[0] == '>') return c > 0;
    if (op == 2 && want[0] == '<') return c <= 0;
    return c >= 0;
}

static void add_dep(SmmMap *deps, const char *id, const SmmJson *d)
{
    if (!smm_geode_safe_id(id)) return;
    if (d->type == SMM_J_STR) {
        smm_map_set(deps, id, d->str);
        return;
    }
    const char *importance = smm_json_str(d, "importance", "required");
    if (strcmp(importance, "required") != 0 || !smm_json_bool(d, "required", 1)) return;
    smm_map_set(deps, id, smm_json_str(d, "version", "*"));
}

static void read_deps(SmmMap *deps, const SmmJson *d)
{
    if (!d) return;
    for (int i = 0; i < d->n; i++) {
        const SmmJson *k = &d->kids[i];
        if (d->type == SMM_J_OBJ) add_dep(deps, k->key, k);
        else if (d->type == SMM_J_ARR && k->type == SMM_J_OBJ) add_dep(deps, smm_json_str(k, "mod_id", smm_json_str(k, "id", "")), k);
    }
}

int smm_geode_read_mod(const char *path, char *id, size_t idn, char *version, size_t vn, SmmMap *deps)
{
    SmmZip z;
    if (smm_zip_open_file(&z, path) != 0) return -1;
    int at = smm_zip_find(&z, "mod.json");
    SmmBuf b = {0};
    int rc = -1;
    if (at >= 0 && smm_zip_extract_mem(&z, at, &b) == 0) {
        SmmJson *j = smm_json_parse(b.p, b.n);
        const char *i = smm_json_str(j, "id", "");
        if (smm_geode_safe_id(i)) {
            smm_copy(id, idn, i);
            smm_copy(version, vn, bare(smm_json_str(j, "version", "")));
            if (deps) read_deps(deps, smm_json_get(j, "dependencies"));
            rc = 0;
        }
        smm_json_free(j);
    }
    smm_buf_free(&b);
    smm_zip_close(&z);
    if (rc != 0) smm_set_error("%s isn't a Geode mod (no mod.json with a valid id)", smm_basename(path));
    return rc;
}

static SmmJson *api_get(const char *url, const char *what)
{
    SmmBuf b = {0};
    int code = smm_cached_get(url, GEODE_TTL, &b);
    SmmJson *j = code >= 200 && code < 300 ? smm_json_parse(b.p, b.n) : NULL;
    smm_buf_free(&b);
    if (!j) {
        if (code >= 0) smm_set_error("Geode answered with HTTP %d for %s", code, what);
        else smm_set_error("Couldn't reach Geode for %s", what);
    }
    return j;
}

static int latest_loader(GeodeLoader *out)
{
    memset(out, 0, sizeof *out);
    SmmJson *j = api_get(GEODE_API "/loader/versions/latest", "the loader");
    if (!j) return -1;
    const SmmJson *p = smm_json_get(j, "payload");
    const SmmJson *win = smm_json_get(smm_json_get(p, "downloads"), "win");
    smm_copy(out->tag, sizeof out->tag, smm_json_str(p, "tag", ""));
    smm_copy(out->gd, sizeof out->gd, smm_json_str(smm_json_get(p, "gd"), "win", ""));
    smm_copy(out->url, sizeof out->url, smm_json_str(win, "url", ""));
    smm_copy(out->hash, sizeof out->hash, smm_json_str(win, "hash", ""));
    smm_json_free(j);
    if (!out->gd[0] || !out->url[0] || !out->hash[0]) {
        smm_set_error("Geode's loader info is incomplete");
        return -1;
    }
    return 0;
}

static const char *developer(const SmmJson *mod)
{
    const SmmJson *d = smm_json_get(mod, "developers");
    if (!d || d->type != SMM_J_ARR || !d->n) return "";
    const SmmJson *pick = &d->kids[0];
    for (int i = 0; i < d->n; i++)
        if (smm_json_bool(&d->kids[i], "is_owner", 0)) pick = &d->kids[i];
    return smm_json_str(pick, "display_name", smm_json_str(pick, "username", ""));
}

int smm_geode_parse_list(const char *text, size_t n, SmmMods *out, long long *total)
{
    SmmJson *j = smm_json_parse(text, n);
    const SmmJson *payload = smm_json_get(j, "payload");
    const SmmJson *data = smm_json_get(payload, "data");
    if (!data || data->type != SMM_J_ARR) {
        smm_json_free(j);
        smm_set_error("Couldn't read the Geode mod list");
        return -1;
    }
    if (total) *total = (long long)smm_json_num(payload, "count", 0);
    for (int i = 0; i < data->n; i++) {
        const SmmJson *it = &data->kids[i];
        const char *id = smm_json_str(it, "id", "");
        const SmmJson *v = smm_json_at(smm_json_get(it, "versions"), 0);
        if (!smm_geode_safe_id(id) || !v) continue;
        SmmMod m;
        memset(&m, 0, sizeof m);
        m.id = out->n + 1;
        smm_copy(m.name, sizeof m.name, smm_json_str(v, "name", id));
        smm_copy(m.dll_name, sizeof m.dll_name, id);
        smm_copy(m.author, sizeof m.author, developer(it));
        smm_copy(m.description, sizeof m.description, smm_json_str(v, "description", ""));
        smm_copy(m.version, sizeof m.version, bare(smm_json_str(v, "version", "")));
        smm_copy(m.download_url, sizeof m.download_url, smm_json_str(v, "download_link", ""));
        smm_fmt(m.icon_url, sizeof m.icon_url, "%s/mods/%s/logo", GEODE_API, id);
        smm_fmt(m.repo_url, sizeof m.repo_url, "%s%s", GEODE_SITE, id);
        m.upvotes = (int)smm_json_num(it, "download_count", 0);
        m.featured = smm_json_bool(it, "featured", 0);
        m.verified = 1;
        m.source = SMM_SRC_GEODE;
        smm_mods_add(out, &m);
    }
    int got = data->n;
    smm_json_free(j);
    return got;
}

int smm_geode_list(SmmMods *out)
{
    GeodeLoader loader;
    if (latest_loader(&loader) != 0) return -1;
    char gd[64];
    smm_url_escape(loader.gd, gd, sizeof gd);
    long long total = 0, seen = 0;
    for (int page = 1; page <= GEODE_MAX_PAGES; page++) {
        char url[256];
        smm_fmt(url, sizeof url, "%s/mods?per_page=%d&page=%d&sort=downloads&platforms=win&gd=%s", GEODE_API, GEODE_PAGE, page, gd);
        SmmBuf b = {0};
        int code = smm_cached_get(url, GEODE_TTL, &b);
        if (code < 200 || code >= 300) {
            smm_buf_free(&b);
            if (code >= 0) smm_set_error("Geode answered with HTTP %d", code);
            return -1;
        }
        int got = smm_geode_parse_list(b.p, b.n, out, &total);
        smm_buf_free(&b);
        if (got < 0) return -1;
        seen += got;
        if (got == 0 || seen >= total) break;
    }
    return out->n;
}

static int mod_paths(const char *id, char *on, char *off, size_t n)
{
    char dir[SMM_PATH], fn[120];
    if (!smm_mods_install_dir(dir, sizeof dir)) return 0;
    smm_fmt(fn, sizeof fn, "%s.geode", id);
    smm_join(on, n, dir, fn);
    smm_fmt(off, n, "%s.disabled", on);
    return 1;
}

static int place(const char *file, const char *id)
{
    char on[SMM_PATH], off[SMM_PATH];
    if (!mod_paths(id, on, off, sizeof on)) return -1;
    const char *dest = smm_os_is_file(off) && !smm_os_is_file(on) ? off : on;
    smm_os_remove(on);
    smm_os_remove(off);
    return smm_os_copy(file, dest);
}

static int download_checked(const char *url, const char *hash, const char *label, char *path, size_t n, SmmProgress *p)
{
    if (!smm_starts_with_nocase(url, "https://") || !*hash) {
        smm_set_error("%s has no safe download", label);
        return -1;
    }
    char tmp[SMM_PATH], name[96];
    smm_os_temp_dir(tmp, sizeof tmp);
    smm_os_mkdir_p(tmp);
    smm_fmt(name, sizeof name, "smm_geode_%lld_%d", smm_os_now(), rand() % 100000);
    smm_join(path, n, tmp, name);
    if (smm_http_download_max(url, path, p, label, 5, 85, GEODE_MAX_DOWNLOAD) != 0) return -1;
    if (smm_gd_verify_file(path, hash, 0) != 0) {
        smm_os_remove(path);
        return -1;
    }
    return 0;
}

static int install_one(const char *id, const char *want, const char *gd, SmmStrs *seen, int depth, SmmProgress *p);

static int install_deps(const SmmMap *deps, const char *gd, SmmStrs *seen, int depth, SmmProgress *p)
{
    for (int i = 0; i < deps->n; i++)
        if (install_one(deps->k[i], deps->v[i], gd, seen, depth + 1, p) != 0) return -1;
    return 0;
}

static int keep_installed(const char *id, const char *want, const char *gd, SmmStrs *seen, int depth, SmmProgress *p)
{
    char on[SMM_PATH], off[SMM_PATH], got_id[96], version[48];
    if (!mod_paths(id, on, off, sizeof on)) return 0;
    const char *path = smm_os_is_file(on) ? on : smm_os_is_file(off) ? off : NULL;
    SmmMap deps = {0};
    int kept = path && smm_geode_read_mod(path, got_id, sizeof got_id, version, sizeof version, &deps) == 0 && smm_geode_satisfies(version, want);
    if (kept) {
        if (path == off) smm_os_rename(off, on);
        kept = install_deps(&deps, gd, seen, depth, p) == 0 ? 1 : -1;
    }
    smm_map_free(&deps);
    return kept;
}

static int install_one(const char *id, const char *want, const char *gd, SmmStrs *seen, int depth, SmmProgress *p)
{
    if (!smm_geode_safe_id(id)) return smm_op_fail(p, "\"%s\" isn't a safe mod id.", id);
    if (smm_strs_find(seen, id, 1) >= 0) return 0;
    if (depth > GEODE_MAX_DEPTH) return smm_op_fail(p, "%s has too many nested dependencies.", id);
    smm_strs_add(seen, id);
    if (depth > 0) {
        int kept = keep_installed(id, want, gd, seen, depth, p);
        if (kept) return kept > 0 ? 0 : -1;
    }
    char url[512];
    if (want[0] == '=') {
        char ev[64];
        smm_url_escape(bare(want + 1), ev, sizeof ev);
        smm_fmt(url, sizeof url, "%s/mods/%s/versions/%s", GEODE_API, id, ev);
    } else {
        char eg[64];
        smm_url_escape(gd, eg, sizeof eg);
        smm_fmt(url, sizeof url, "%s/mods/%s/versions/latest?gd=%s&platforms=win", GEODE_API, id, eg);
    }
    smm_progress(p, 2, "Looking up %s...", id);
    SmmJson *j = api_get(url, id);
    if (!j) return smm_op_fail(p, "%s", smm_error());
    const SmmJson *v = smm_json_get(j, "payload");
    char link[512], hash[72], version[48];
    smm_copy(link, sizeof link, smm_json_str(v, "download_link", ""));
    smm_copy(hash, sizeof hash, smm_json_str(v, "hash", ""));
    smm_copy(version, sizeof version, bare(smm_json_str(v, "version", "")));
    SmmMap deps = {0};
    read_deps(&deps, smm_json_get(v, "dependencies"));
    smm_json_free(j);
    int rc = -1;
    char file[SMM_PATH] = "", got_id[96], got_version[48];
    if (install_deps(&deps, gd, seen, depth, p) != 0) goto out;
    if (download_checked(link, hash, id, file, sizeof file, p) != 0) {
        smm_op_fail(p, "%s: %s", id, smm_error());
        goto out;
    }
    if (smm_geode_read_mod(file, got_id, sizeof got_id, got_version, sizeof got_version, NULL) != 0 || smm_strcasecmp(got_id, id) != 0) {
        smm_op_fail(p, "The download for %s isn't that mod, nothing was installed.", id);
        goto out;
    }
    if (place(file, id) != 0) {
        smm_op_fail(p, "Couldn't copy %s into the game folder.", id);
        goto out;
    }
    smm_mod_version_set(id, version);
    smm_progress(p, 100, "%s installed.", id);
    rc = 0;
out:
    if (file[0]) smm_os_remove(file);
    smm_map_free(&deps);
    return rc;
}

int smm_geode_install(const SmmMod *m, SmmProgress *p)
{
    char game[SMM_PATH];
    if (!smm_game_dir(game, sizeof game)) return smm_op_fail(p, "No game path set.");
    GeodeLoader loader;
    if (latest_loader(&loader) != 0) return smm_op_fail(p, "%s", smm_error());
    SmmStrs seen = {0};
    int rc = install_one(m->dll_name, "*", loader.gd, &seen, 0, p);
    smm_strs_free(&seen);
    return rc;
}

int smm_geode_install_local(const char *path)
{
    char id[96], version[48];
    if (smm_geode_read_mod(path, id, sizeof id, version, sizeof version, NULL) != 0) return -1;
    if (place(path, id) != 0) {
        smm_set_error("Couldn't copy %s into the game folder", smm_basename(path));
        return -1;
    }
    smm_mod_version_set(id, version);
    return 0;
}

int smm_geode_loader_install(const char *game_dir, SmmProgress *p, void (*wipe)(void))
{
    smm_progress(p, 2, "Looking up Geode...");
    GeodeLoader loader;
    char zip[SMM_PATH];
    if (latest_loader(&loader) != 0 || download_checked(loader.url, loader.hash, "Geode", zip, sizeof zip, p) != 0)
        return smm_op_fail(p, "Geode: %s", smm_error());
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) {
        smm_os_remove(zip);
        return smm_op_fail(p, "%s", smm_error());
    }
    int rc = -1;
    if (smm_gd_check_zip(&z, GEODE_MAX_DOWNLOAD * 2) != 0) {
        smm_op_fail(p, "Geode: %s", smm_error());
        goto out;
    }
    if (smm_zip_find(&z, "XInput1_4.dll") < 0 || smm_zip_find(&z, "Geode.dll") < 0) {
        smm_op_fail(p, "That zip doesn't look like Geode.");
        goto out;
    }
    if (wipe) wipe();
    smm_progress(p, 88, "Extracting Geode...");
    for (int i = 0; i < z.n; i++) {
        const char *name = z.e[i].name;
        size_t l = strlen(name);
        if (!l || name[l - 1] == '/' || smm_ends_with_nocase(name, ".pdb") || smm_ends_with_nocase(name, ".lib")) continue;
        char dest[SMM_PATH];
        smm_join(dest, sizeof dest, game_dir, name);
        if (smm_zip_extract_file(&z, i, dest) != 0) {
            smm_op_fail(p, "Couldn't write %s into the game folder", name);
            goto out;
        }
    }
    char path[SMM_PATH];
    smm_join(path, sizeof path, game_dir, "XInput1_4.dll.disabled");
    smm_os_remove(path);
    smm_join3(path, sizeof path, game_dir, "geode", "mods");
    smm_os_mkdir_p(path);
    smm_progress(p, 100, "Geode installed.");
    rc = 0;
out:
    smm_zip_close(&z);
    smm_os_remove(zip);
    return rc;
}
