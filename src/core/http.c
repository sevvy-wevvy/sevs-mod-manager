#include "internal.h"
#include <ctype.h>
#include <stdlib.h>

void smm_url_escape(const char *s, char *out, size_t n)
{
    size_t k = 0;
    static const char hex[] = "0123456789ABCDEF";
    for (; *s && k + 4 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out[k++] = (char)c;
        else {
            out[k++] = '%';
            out[k++] = hex[c >> 4];
            out[k++] = hex[c & 15];
        }
    }
    out[k] = 0;
}

const char *smm_http_backend(void)
{
    return "curl";
}

static const char *revoke_flag(void)
{
    return smm_os_is_windows() ? "--ssl-no-revoke" : "-s";
}

static int bad_url(const char *url)
{
    if (smm_starts_with_nocase(url, "https://") || smm_starts_with_nocase(url, "http://")) return 0;
    smm_set_error("Refusing to fetch a link that isn't http or https");
    return 1;
}

static int curl_missing(void)
{
    smm_set_error("curl was not found. Install curl to use online features.");
    return -1;
}

static int parse_status(SmmBuf *b)
{
    if (b->n < 4) return -1;
    size_t cut = b->n - 4;
    if (b->p[cut] != '\n') return -1;
    int code = atoi(b->p + cut + 1);
    b->n = cut;
    b->p[cut] = 0;
    return code;
}

static SMM_TLS int curl_exit;

static int run_curl(const char *const *argv, SmmBuf *out)
{
    SmmBuf tmp = {0};
    int exit_code = 0;
    if (smm_os_run(argv, &tmp, &exit_code) != 0) {
        smm_buf_free(&tmp);
        return curl_missing();
    }
    curl_exit = exit_code;
    if (exit_code != 0) {
        smm_buf_free(&tmp);
        smm_set_error("Network request failed (curl exit %d)", exit_code);
        return -1;
    }
    int code = parse_status(&tmp);
    if (out) {
        smm_buf_append(out, tmp.p ? tmp.p : "", tmp.n);
    }
    smm_buf_free(&tmp);
    if (code < 0) smm_set_error("Bad response from curl");
    return code;
}

int smm_http_get(const char *url, SmmBuf *out)
{
    int handled = 0;
    int r = smm_demo_http(url, out, &handled);
    if (handled) return r;
    if (bad_url(url)) return -1;
    const char *argv[18];
    int n = 0;
    argv[n++] = "curl";
    argv[n++] = revoke_flag();
    argv[n++] = "-sSL";
    int packed = n;
    argv[n++] = "--compressed";
    argv[n++] = "--max-time";
    argv[n++] = "120";
    argv[n++] = "-A";
    argv[n++] = SMM_USER_AGENT;
    if (strstr(url, "api.github.com")) {
        argv[n++] = "-H";
        argv[n++] = "Accept: application/vnd.github+json";
    }
    argv[n++] = "-w";
    argv[n++] = "\n%{http_code}";
    argv[n++] = url;
    argv[n] = NULL;
    curl_exit = 0;
    r = run_curl(argv, out);
    if (r < 0 && curl_exit == 2) {
        memmove(&argv[packed], &argv[packed + 1], (size_t)(n - packed) * sizeof argv[0]);
        r = run_curl(argv, out);
    }
    return r;
}

static long long content_length(const char *url)
{
    const char *argv[] = {"curl", revoke_flag(), "-sIL", "--max-time", "20", "-A", SMM_USER_AGENT, url, NULL};
    SmmBuf b = {0};
    int code = 0;
    long long len = -1;
    if (smm_os_run(argv, &b, &code) == 0 && b.p) {
        const char *p = b.p;
        while (*p) {
            if (smm_starts_with_nocase(p, "content-length:")) len = atoll(p + 15);
            const char *nl = strchr(p, '\n');
            if (!nl) break;
            p = nl + 1;
        }
    }
    smm_buf_free(&b);
    return len;
}

static int download(const char *url, const char *dest, SmmProgress *p, const char *label, int pct_from, int pct_to, long long max_bytes)
{
    int handled = 0;
    int r = smm_demo_download(url, dest, &handled);
    if (handled) {
        if (r == 0 && max_bytes > 0 && smm_os_size(dest) > max_bytes) {
            smm_os_remove(dest);
            smm_set_error("%s is bigger than the %lld MB limit", label, max_bytes / (1024 * 1024));
            return -1;
        }
        return r;
    }
    if (bad_url(url)) return -1;
    char part[SMM_PATH], dir[SMM_PATH], cap[32];
    smm_fmt(part, sizeof part, "%s.part", dest);
    smm_dirname(dest, dir, sizeof dir);
    if (dir[0]) smm_os_mkdir_p(dir);
    smm_os_remove(part);
    long long total = content_length(url);
    if (max_bytes > 0 && total > max_bytes) {
        smm_set_error("%s is bigger than the %lld MB limit", label, max_bytes / (1024 * 1024));
        return -1;
    }
    smm_fmt(cap, sizeof cap, "%lld", max_bytes > 0 ? max_bytes : 0);
    const char *argv[] = {"curl", revoke_flag(), "-sSL", "--fail", "--max-time", "300", "-A", SMM_USER_AGENT, "-o", part, url, NULL, NULL, NULL};
    if (max_bytes > 0) {
        argv[10] = "--max-filesize";
        argv[11] = cap;
        argv[12] = url;
    }
    SmmProc *proc = smm_os_spawn(argv);
    if (!proc) return curl_missing();
    int code = 0, timed_out = 0, too_big = 0;
    long long start = smm_os_ms();
    while (smm_os_proc_running(proc, &code)) {
        long long sz = smm_os_size(part);
        if (sz < 0) sz = 0;
        if (max_bytes > 0 && sz > max_bytes) {
            too_big = 1;
            break;
        }
        int pct = total > 0 ? pct_from + (int)(sz * (pct_to - pct_from) / total) : pct_from;
        if (pct > pct_to) pct = pct_to;
        smm_progress(p, pct, "Downloading %s... %lldKB", label, sz / 1024);
        smm_os_sleep(120);
        if (smm_os_ms() - start > 310000) {
            timed_out = 1;
            break;
        }
    }
    smm_os_proc_free(proc);
    if (!too_big && max_bytes > 0 && smm_os_size(part) > max_bytes) too_big = 1;
    if (too_big) {
        smm_os_remove(part);
        smm_set_error("%s is bigger than the %lld MB limit", label, max_bytes / (1024 * 1024));
        return -1;
    }
    if (code != 0 || timed_out) {
        smm_os_remove(part);
        smm_set_error("Download of %s failed (curl exit %d)", label, code);
        return -1;
    }
    smm_os_remove(dest);
    if (smm_os_rename(part, dest) != 0) {
        smm_set_error("Couldn't save %s", label);
        return -1;
    }
    return 0;
}

int smm_http_download(const char *url, const char *dest, SmmProgress *p, const char *label, int pct_from, int pct_to)
{
    return download(url, dest, p, label, pct_from, pct_to, 0);
}

int smm_http_download_max(const char *url, const char *dest, SmmProgress *p, const char *label, int pct_from, int pct_to, long long max_bytes)
{
    return download(url, dest, p, label, pct_from, pct_to, max_bytes);
}
