#include "internal.h"
#include <stdlib.h>

#define VERSION_URL "https://raw.githubusercontent.com/sevvy-wevvy/sevs-mod-manager/refs/heads/main/ver.txt"
#define LIST_TTL 600
#define COMMUNITY_TTL 86400

int smm_ts_list_packages(const char *community, SmmMods *out)
{
    char ec[256], url[512];
    smm_url_escape(community, ec, sizeof ec);
    smm_fmt(url, sizeof url, "https://thunderstore.io/c/%s/api/v1/package/", ec);
    SmmBuf b = {0};
    int code = smm_cached_get(url, LIST_TTL, &b);
    if (code < 200 || code >= 300) {
        smm_buf_free(&b);
        if (code >= 0) smm_set_error("Thunderstore answered with HTTP %d", code);
        return -1;
    }
    SmmJson *j = smm_json_parse(b.p, b.n);
    smm_buf_free(&b);
    if (!j || j->type != SMM_J_ARR) {
        smm_json_free(j);
        smm_set_error("Couldn't read the Thunderstore package list");
        return -1;
    }
    int id = 1;
    for (int i = 0; i < j->n; i++) {
        const SmmJson *pkg = &j->kids[i];
        const SmmJson *vers = smm_json_get(pkg, "versions");
        if (!vers || vers->type != SMM_J_ARR || vers->n == 0) continue;
        const SmmJson *latest = &vers->kids[0];
        SmmMod m;
        memset(&m, 0, sizeof m);
        m.id = id++;
        smm_copy(m.name, sizeof m.name, smm_json_str(pkg, "name", ""));
        smm_copy(m.dll_name, sizeof m.dll_name, smm_json_str(pkg, "full_name", ""));
        smm_copy(m.author, sizeof m.author, smm_json_str(pkg, "owner", ""));
        smm_copy(m.description, sizeof m.description, smm_json_str(latest, "description", ""));
        smm_copy(m.repo_url, sizeof m.repo_url, smm_json_str(pkg, "package_url", ""));
        m.upvotes = (int)smm_json_num(pkg, "rating_score", 0);
        m.featured = smm_json_bool(pkg, "is_pinned", 0);
        m.verified = !smm_json_bool(pkg, "is_deprecated", 0);
        m.source = SMM_SRC_THUNDERSTORE;
        smm_copy(m.download_url, sizeof m.download_url, smm_json_str(latest, "download_url", ""));
        smm_copy(m.icon_url, sizeof m.icon_url, smm_json_str(latest, "icon", ""));
        smm_copy(m.version, sizeof m.version, smm_json_str(latest, "version_number", ""));
        m.file_size = (long long)smm_json_num(latest, "file_size", 0);
        const SmmJson *deps = smm_json_get(latest, "dependencies");
        if (deps && deps->type == SMM_J_ARR)
            for (int k = 0; k < deps->n; k++)
                if (deps->kids[k].type == SMM_J_STR) smm_strs_add(&m.deps, deps->kids[k].str);
        smm_mods_add(out, &m);
    }
    smm_json_free(j);
    return out->n;
}

static int cmp_comm(const void *a, const void *b)
{
    return smm_strcasecmp(((const SmmCommunity *)a)->name, ((const SmmCommunity *)b)->name);
}

int smm_ts_list_communities(SmmCommunities *out)
{
    SmmBuf b = {0};
    int code = smm_cached_get("https://thunderstore.io/api/cyberstorm/community/?page_size=1000", COMMUNITY_TTL, &b);
    if (code < 200 || code >= 300) {
        smm_buf_free(&b);
        return -1;
    }
    SmmJson *j = smm_json_parse(b.p, b.n);
    smm_buf_free(&b);
    const SmmJson *res = smm_json_get(j, "results");
    if (res && res->type == SMM_J_ARR) {
        for (int i = 0; i < res->n; i++) {
            const SmmJson *c = &res->kids[i];
            if (out->n == out->cap) {
                out->cap = out->cap ? out->cap * 2 : 64;
                out->v = smm_xrealloc(out->v, (size_t)out->cap * sizeof(SmmCommunity));
            }
            smm_copy(out->v[out->n].name, sizeof out->v[out->n].name, smm_json_str(c, "name", ""));
            smm_copy(out->v[out->n].identifier, sizeof out->v[out->n].identifier, smm_json_str(c, "identifier", ""));
            out->n++;
        }
    }
    smm_json_free(j);
    if (out->n > 1) qsort(out->v, (size_t)out->n, sizeof(SmmCommunity), cmp_comm);
    return out->n;
}

int smm_ts_guess_community(const char *game_name, char *out, size_t n)
{
    SmmCommunities c = {0};
    smm_ts_list_communities(&c);
    char target[256], a[256], b[256];
    smm_derive_slug(game_name, target, sizeof target);
    int found = 0;
    for (int i = 0; i < c.n && !found; i++) {
        smm_derive_slug(c.v[i].name, a, sizeof a);
        smm_derive_slug(c.v[i].identifier, b, sizeof b);
        if (!strcmp(a, target) || !strcmp(b, target)) {
            smm_copy(out, n, c.v[i].identifier);
            found = 1;
        }
    }
    smm_communities_free(&c);
    return found;
}

int smm_update_latest_version(void)
{
    char url[512];
    smm_fmt(url, sizeof url, "%s?date=%lld", VERSION_URL, smm_os_now());
    SmmBuf b = {0};
    int code = smm_http_get(url, &b);
    int v = -1;
    if (code >= 200 && code < 300 && b.p) {
        char *end;
        long x = strtol(b.p, &end, 10);
        while (*end == ' ' || *end == '\n' || *end == '\r') end++;
        if (end != b.p && !*end) v = (int)x;
    }
    smm_buf_free(&b);
    return v;
}

const char *smm_game_community(void)
{
    const char *c = smm_map_get(&smm_settings.thunderstore_communities, smm_settings.game_name);
    return c ? c : smm_current_preset()->default_community;
}

int smm_game_source(void)
{
    if (smm_detect_loader() == SMM_LOADER_GEODE) return SMM_SRC_GEODE;
    if (smm_strs_find(&smm_settings.manual_only_games, smm_settings.game_name, 0) >= 0) return SMM_SRC_NONE;
    if (smm_game_community()) return SMM_SRC_THUNDERSTORE;
    return smm_mf_supported() ? SMM_SRC_MONKEFORGE : SMM_SRC_NONE;
}
