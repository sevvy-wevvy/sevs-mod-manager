#include "internal.h"
#include <stdlib.h>

static long long g_expired;

void smm_cache_expire(void)
{
    g_expired = smm_os_now();
}

static void cache_dir(char *out, size_t n)
{
    char d[SMM_PATH];
    smm_app_data_dir(d, sizeof d);
    smm_join(out, n, d, "cache");
}

static void cache_path(const char *url, char *out, size_t n)
{
    unsigned long long h = 1469598103934665603ULL;
    for (const char *p = url; *p; p++) h = (h ^ (unsigned char)*p) * 1099511628211ULL;
    char dir[SMM_PATH], name[40];
    cache_dir(dir, sizeof dir);
    smm_fmt(name, sizeof name, "%016llx", h);
    smm_join(out, n, dir, name);
}

static int read_cached(const char *path, SmmBuf *out)
{
    SmmBuf b = {0};
    int ok = smm_file_read(path, &b) == 0;
    if (ok) smm_buf_append(out, b.p ? b.p : "", b.n);
    smm_buf_free(&b);
    return ok;
}

int smm_cache_fetch(const char *url, int ttl, SmmBuf *out)
{
    char path[SMM_PATH], dir[SMM_PATH];
    cache_path(url, path, sizeof path);
    int have = smm_os_is_file(path);
    long long when = have ? smm_os_mtime(path) : 0;
    if (have && ttl > 0 && smm_os_now() - when < ttl && when > g_expired && read_cached(path, out)) return 200;
    SmmBuf b = {0};
    int code = smm_http_get(url, &b);
    if (code >= 200 && code < 300) {
        cache_dir(dir, sizeof dir);
        smm_os_mkdir_p(dir);
        smm_file_write_atomic(path, b.p ? b.p : "", b.n);
    } else if (have && (code < 0 || code == 429 || code >= 500) && read_cached(path, out)) {
        smm_buf_free(&b);
        return 200;
    }
    smm_buf_append(out, b.p ? b.p : "", b.n);
    smm_buf_free(&b);
    return code;
}

int smm_cached_get(const char *url, int ttl, SmmBuf *out)
{
    return smm_demo_enabled() ? smm_http_get(url, out) : smm_cache_fetch(url, ttl, out);
}

void smm_cache_prune(long long max_age, long long max_bytes)
{
    char dir[SMM_PATH], path[SMM_PATH];
    cache_dir(dir, sizeof dir);
    SmmDirList l = {0};
    if (smm_os_list(dir, &l) != 0) return;
    long long now = smm_os_now(), total = 0;
    for (int i = 0; i < l.n; i++) {
        if (l.v[i].is_dir) continue;
        if (now - l.v[i].mtime > max_age) {
            smm_join(path, sizeof path, dir, l.v[i].name);
            smm_os_remove(path);
            l.v[i].is_dir = 1;
        } else {
            total += l.v[i].size;
        }
    }
    while (total > max_bytes) {
        int oldest = -1;
        for (int i = 0; i < l.n; i++)
            if (!l.v[i].is_dir && (oldest < 0 || l.v[i].mtime < l.v[oldest].mtime)) oldest = i;
        if (oldest < 0) break;
        smm_join(path, sizeof path, dir, l.v[oldest].name);
        smm_os_remove(path);
        total -= l.v[oldest].size;
        l.v[oldest].is_dir = 1;
    }
    smm_dirlist_free(&l);
}
