#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "../core/internal.h"

typedef struct {
    int source;
    char community[96];
    char key[SMM_PATH + 200];
    SmmMods out;
    int ok;
    char err[200];
} LoadReq;

#define LIST_AGE 600

static const char *const TAB_NAMES[4] = {"All", "Featured", "Verified", "Unverified"};

static SmmMods cache;
static char cache_key[SMM_PATH + 200];
static long long cache_at;
static int *view;
static int view_n;
static int tab_idx;
static char search[160];
static char list_status[200] = "Loading...";
static int sel = -1;
static char sel_key[200];
static Scroll list_scroll;
static Job load_job;
static LoadReq *req;
static int tutorial_on;
static int tutorial_busy;
static int tutorial_pct;
static int tutorial_done;
static int ctx_open;
static double ctx_x, ctx_y;
static int ctx_frame;

static void drop_view(void)
{
    free(view);
    view = NULL;
    view_n = 0;
    sel = -1;
}

static void drop_cache(void)
{
    drop_view();
    smm_mods_free(&cache);
    memset(&cache, 0, sizeof(cache));
    cache_key[0] = 0;
}

static SmmMod *shown(int i)
{
    return &cache.v[view[i]];
}

static const char *community(void)
{
    const char *c = smm_game_community();
    return c ? c : "";
}

static void current_key(char *out, size_t n)
{
    snprintf(out, n, "%d|%s|%d|%s|%s", smm_game_source(), community(), smm_detect_loader(), smm_settings.game_name, smm_settings.game_path);
}

static int manual_only(void)
{
    return smm_strs_find(&smm_settings.manual_only_games, smm_settings.game_name, 0) >= 0;
}

int mods_loading(void)
{
    return job_running(&load_job);
}

void mods_set_status(const char *s)
{
    snprintf(list_status, sizeof(list_status), "%s", s);
}

static void mod_key(const SmmMod *m, char *out, size_t n)
{
    smm_mod_key(m, out, n);
}

static int is_installed(const SmmMod *m)
{
    return smm_mod_is_installed(m, app_installed());
}

static int is_disabled(const SmmMod *m)
{
    char key[200];
    mod_key(m, key, sizeof(key));
    const SmmInstalledList *l = app_installed();
    for (int i = 0; i < l->n; i++)
        if (!l->v[i].enabled && strcasecmp(l->v[i].name, key) == 0) return 1;
    return 0;
}

static void remember_selection(void)
{
    sel_key[0] = 0;
    if (sel >= 0 && sel < view_n) snprintf(sel_key, sizeof(sel_key), "%d|%s", shown(sel)->source, shown(sel)->dll_name);
}

static void rebuild_view(void)
{
    remember_selection();
    free(view);
    view_n = 0;
    view = malloc((size_t)(cache.n ? cache.n : 1) * sizeof(*view));
    sel = -1;
    for (int i = 0; view && i < cache.n; i++) {
        const SmmMod *m = &cache.v[i];
        if (tab_idx == 1 && !m->featured) continue;
        if (tab_idx == 2 && !m->verified) continue;
        if (tab_idx == 3 && m->verified) continue;
        if (search[0] && !smm_stristr(m->name, search) && !smm_stristr(m->author, search)) continue;
        if (sel_key[0]) {
            char k[200];
            snprintf(k, sizeof(k), "%d|%s", m->source, m->dll_name);
            if (strcmp(k, sel_key) == 0) sel = view_n;
        }
        view[view_n++] = i;
    }
}

static void count_status(void)
{
    char t[64];
    snprintf(t, sizeof(t), "%d mods", view_n);
    mods_set_status(t);
}

static void load_worker(void *p)
{
    LoadReq *r = p;
    int rc = 0;
    if (r->source == SMM_SRC_MONKEFORGE) rc = smm_mf_list(&r->out);
    else if (r->source == SMM_SRC_GEODE) rc = smm_geode_list(&r->out);
    else rc = smm_ts_list_packages(r->community, &r->out);
    r->ok = rc >= 0;
    if (r->ok) smm_sort_mods(&r->out);
    else snprintf(r->err, sizeof(r->err), "%s", smm_error());
}

static void start_load(void)
{
    if (job_running(&load_job)) return;
    int source = smm_game_source();
    if (source == SMM_SRC_NONE) {
        drop_cache();
        mods_set_status("No mod library, use Install External Mod");
        return;
    }
    if (req) smm_mods_free(&req->out);
    free(req);
    req = calloc(1, sizeof(*req));
    req->source = source;
    snprintf(req->community, sizeof(req->community), "%s", community());
    current_key(req->key, sizeof(req->key));
    mods_set_status("Loading...");
    job_start(&load_job, load_worker, req);
}

void mods_poll(void)
{
    if (!job_finished(&load_job) || !req) return;
    char key[SMM_PATH + 200];
    current_key(key, sizeof(key));
    if (strcmp(key, req->key) != 0) {
        smm_mods_free(&req->out);
        free(req);
        req = NULL;
        start_load();
        return;
    }
    if (!req->ok) {
        char t[260];
        snprintf(t, sizeof(t), "Load failed: %s", req->err);
        mods_set_status(t);
    } else {
        remember_selection();
        char keep[200];
        snprintf(keep, sizeof(keep), "%s", sel_key);
        drop_cache();
        cache = req->out;
        memset(&req->out, 0, sizeof(req->out));
        snprintf(cache_key, sizeof(cache_key), "%s", req->key);
        cache_at = smm_os_now();
        rebuild_view();
        for (int i = 0; keep[0] && i < view_n; i++) {
            char k[200];
            snprintf(k, sizeof(k), "%d|%s", shown(i)->source, shown(i)->dll_name);
            if (strcmp(k, keep) == 0) sel = i;
        }
        count_status();
        app_status("Ready.");
    }
    smm_mods_free(&req->out);
    free(req);
    req = NULL;
}

void mods_init(void)
{
    sel = -1;
    start_load();
}

void mods_activate(void)
{
    char key[SMM_PATH + 200];
    current_key(key, sizeof(key));
    if (cache.n > 0 && strcmp(key, cache_key) == 0 && smm_os_now() - cache_at < LIST_AGE) return;
    drop_cache();
    start_load();
}

static void refresh_list(void)
{
    smm_cache_expire();
    drop_cache();
    start_load();
}

void mods_select(int idx)
{
    mods_poll();
    if (idx >= 0 && idx < view_n) sel = idx;
}

static void switch_tab(int i)
{
    tab_idx = i;
    rebuild_view();
    count_status();
}

static void use_thunderstore(const char *slug)
{
    smm_map_set(&smm_settings.thunderstore_communities, smm_settings.game_name, slug);
    smm_state_save();
    char t[200];
    snprintf(t, sizeof(t), "Using Thunderstore community \"%s\".", slug);
    mods_set_status(t);
    mods_activate();
}

static void toggle_source(void)
{
    const char *game = smm_settings.game_name;
    const SmmPreset *preset = smm_game_preset();
    int source = smm_game_source();
    char guess[96] = "";
    if (source == SMM_SRC_GEODE) return;
    if (smm_mf_supported()) {
        if (source == SMM_SRC_THUNDERSTORE) {
            smm_map_del(&smm_settings.thunderstore_communities, game);
            smm_strs_remove(&smm_settings.manual_only_games, game);
            smm_state_save();
            mods_activate();
            mods_set_status("Using MonkeForge.");
            return;
        }
        if (smm_ts_guess_community(game, guess, sizeof(guess)) < 0 || !guess[0]) snprintf(guess, sizeof(guess), "gorilla-tag");
        smm_strs_remove(&smm_settings.manual_only_games, game);
        use_thunderstore(guess);
        return;
    }
    if (source == SMM_SRC_THUNDERSTORE) return;
    if (preset && !preset->default_community && !manual_only()) return;
    smm_strs_remove(&smm_settings.manual_only_games, game);
    if (preset && preset->default_community) use_thunderstore(preset->default_community);
    else if (smm_ts_guess_community(game, guess, sizeof(guess)) >= 0 && guess[0]) use_thunderstore(guess);
    else {
        mods_set_status("Couldn't guess a community, pick one.");
        dlg_community_open();
    }
}

static SmmMod tutorial_mod;

static SmmMod *selected(void)
{
    if (tutorial_on) return &tutorial_mod;
    return sel >= 0 && sel < view_n ? shown(sel) : NULL;
}

void mods_tutorial_show(int on)
{
    tutorial_on = on;
    tutorial_busy = 0;
    tutorial_pct = 0;
    tutorial_done = 0;
    if (on) {
        memset(&tutorial_mod, 0, sizeof(tutorial_mod));
        tutorial_mod.id = -1;
        snprintf(tutorial_mod.name, sizeof(tutorial_mod.name), "Example Mod");
        snprintf(tutorial_mod.dll_name, sizeof(tutorial_mod.dll_name), "TutorialExampleMod");
        snprintf(tutorial_mod.description, sizeof(tutorial_mod.description), "A demo mod for the tutorial. Nothing real gets downloaded.");
        snprintf(tutorial_mod.author, sizeof(tutorial_mod.author), "Tutorial");
        tutorial_mod.verified = 1;
        tutorial_mod.source = SMM_SRC_NONE;
    }
}

int mods_tutorial_installed(void)
{
    return tutorial_done;
}

static void queue_install(SmmMod *m)
{
    if (!app_has_game()) {
        mods_set_status("No game path set.");
        return;
    }
    int kind = smm_detect_loader();
    char game[SMM_PATH];
    smm_game_dir(game, sizeof(game));
    if (!smm_loader_installed(kind, game)) {
        smm_queue_install_loader(kind);
    }
    if (m->source == SMM_SRC_THUNDERSTORE && !m->download_url[0]) {
        mods_set_status("This package has no download available.");
        return;
    }
    SmmMods missing;
    memset(&missing, 0, sizeof(missing));
    if (m->source == SMM_SRC_THUNDERSTORE) {
        smm_missing_deps(m, &cache, app_installed(), &missing);
        for (int i = 0; i < missing.n; i++) smm_queue_install_mod(&missing.v[i]);
        free(missing.v);
    }
    smm_queue_install_mod(m);
    app_status("Installing %s...", m->name);
}

static void do_install(SmmMod *m)
{
    if (tutorial_on) {
        tutorial_busy = 1;
        tutorial_pct = 0;
        return;
    }
    if (!m->verified) {
        char t[400];
        snprintf(t, sizeof(t), "\"%s\" is unverified. It hasn't been reviewed and could contain malicious code. Install anyway?", m->name);
        dlg_message(TAG_UNVERIFIED, "Unverified Mod", t, DB_YESNO, DI_WARN);
        return;
    }
    queue_install(m);
}

static void do_uninstall(SmmMod *m)
{
    SmmStrs deps;
    memset(&deps, 0, sizeof(deps));
    smm_dependents_installed(m, &cache, app_installed(), &deps);
    if (deps.n > 0) {
        char list[300] = "";
        for (int i = 0; i < deps.n; i++) {
            if (i) strncat(list, ", ", sizeof(list) - strlen(list) - 1);
            strncat(list, deps.v[i], sizeof(list) - strlen(list) - 1);
        }
        char t[700];
        snprintf(t, sizeof(t), "%s depend%s on this mod and may break without it. Uninstall anyway?", list, deps.n == 1 ? "s" : "");
        dlg_message(TAG_UNINSTALL_DEPS, "Other Mods Depend On This", t, DB_YESNO, DI_WARN);
        smm_strs_free(&deps);
        return;
    }
    smm_strs_free(&deps);
    char key[200];
    mod_key(m, key, sizeof(key));
    smm_mod_uninstall(key);
    smm_mod_version_delete(key);
    app_refresh_installed();
}

static void finish_uninstall(SmmMod *m)
{
    char key[200];
    mod_key(m, key, sizeof(key));
    smm_mod_uninstall(key);
    smm_mod_version_delete(key);
    app_refresh_installed();
}

static void install_external(void)
{
    char path[SMM_PATH];
    int loader = smm_detect_loader();
    const char *title = "Select Mod DLL", *kind = "DLL files", *ext = smm_mod_ext(loader) + 1;
    if (loader == SMM_LOADER_GODOT) title = "Select Mod Zip", kind = "Zip files";
    else if (loader == SMM_LOADER_GEODE) title = "Select Geode Mod", kind = "Geode mods";
    else if (loader == SMM_LOADER_GDWEAVE) title = "Select Mod", kind = "Mod files", ext = "zip dll";
    if (file_pick_open(title, kind, ext, path, sizeof(path)) <= 0) return;
    char name[200];
    smm_stem(path, name, sizeof(name));
    if (smm_mod_install_local(path) >= 0) {
        char t[260];
        snprintf(t, sizeof(t), "%s installed.", name);
        mods_set_status(t);
        app_refresh_installed();
    } else {
        char t[300];
        snprintf(t, sizeof(t), "Install failed: %s", smm_error());
        mods_set_status(t);
    }
}

static R install_r;

const SmmMods *mods_latest(void)
{
    return &cache;
}

R mods_install_rect(void)
{
    return install_r;
}

static void draw_row(R row, const SmmMod *m, int selected_row, int hov)
{
    if (selected_row || hov) {
        SmmTheme t;
        smm_theme_current(&t);
        uint32_t hi = col_dark(P.bg) ? col_lighten(P.alt, 22) : col_darken(P.alt, 22);
        fill(rect(row.x + 4, row.y + 2, row.w - 8, row.h - 4), 8, selected_row ? hi : col_alpha(hi, 90));
    }
    const char *badge = m->featured ? "Featured" : m->verified ? "Verified" : "Unverified";
    uint32_t bc = m->featured ? col_rgb(255, 189, 46) : m->verified ? col_rgb(39, 201, 63) : col_rgb(136, 136, 136);
    double right = row.x + row.w - 12;
    if (m->icon_url[0]) {
        R ir = rect(row.x + row.w - 52, row.y + (row.h - 40) / 2, 40, 40);
        fill(ir, 6, P.alt);
        icon_cache_draw(m->icon_url, ir, 6);
        right = ir.x - 8;
    }
    double x = row.x + 12, y = row.y + 6;
    tx(x, y, badge, 9.3, bc, 0);
    tx_fit(rect(x, y + 12, right - x, 20), m->name, 13.3, P.text, 1, AL_LEFT);
    char sub[200];
    snprintf(sub, sizeof(sub), "@%s  \xc2\xb7  ", m->author);
    double sw = tx_w(sub, 10.7, 0);
    tx(x, y + 31, sub, 10.7, P.sub, 0);
    char up[24];
    if (m->source == SMM_SRC_MONKEFORGE || m->source == SMM_SRC_GEODE) {
        snprintf(up, sizeof(up), "%d downloads", m->upvotes);
        tx(x + sw, y + 31, up, 10.7, P.sub, 0);
    } else {
        snprintf(up, sizeof(up), "%d", m->upvotes);
        ic_up_tri(rect(x + sw, y + 35, 7, 7), P.sub);
        tx(x + sw + 8, y + 31, up, 10.7, P.sub, 0);
    }
    hline(row.x, row.x + row.w, row.y + row.h - 1, P.border);
}

static void draw_list(R lp)
{
    R inner = inset(lp, 2);
    R status = cut_bottom(&inner, 22);
    R prog = cut_bottom(&inner, 3);
    tx_in(rect(status.x + 6, status.y, status.w - 6, status.h), list_status, 12, P.sub, 0, AL_LEFT);
    int pct = tutorial_busy ? tutorial_pct : app_progress_pct();
    if (pct > 0) fill(rect(prog.x, prog.y, prog.w * pct / 100.0, prog.h), 0, P.accent);
    fill(inner, 0, P.surface);
    double rh = 56;
    sc_begin(&list_scroll, inner, view_n * rh);
    int first = (int)(list_scroll.off / rh), last = (int)((list_scroll.off + inner.h) / rh) + 1;
    if (first < 0) first = 0;
    if (last > view_n) last = view_n;
    int ctx_row = -1;
    for (int i = first; i < last; i++) {
        R row = rect(inner.x, inner.y + i * rh - list_scroll.off, inner.w, rh);
        int hov = ui_hover(row);
        if (hov) ui_cursor(GOOME_CURSOR_HAND);
        if (ui_click(row)) sel = i;
        if (ui_rclick(row)) {
            sel = i;
            ctx_row = i;
        }
        draw_row(row, shown(i), i == sel, hov && i != sel);
    }
    if (ctx_row >= 0) {
        ctx_open = 1;
        ctx_x = K.mx;
        ctx_y = K.my;
        ctx_frame = K.frame;
    }
    sc_end(&list_scroll, inner, view_n * rh);
}

static void draw_ctx_menu(void)
{
    if (!ctx_open || sel < 0 || sel >= view_n) {
        ctx_open = 0;
        return;
    }
    SmmMod *m = shown(sel);
    int inst = is_installed(m), dis = !inst && is_disabled(m);
    const char *items[3];
    int n = 0;
    items[n++] = inst || dis ? "Uninstall" : "Install";
    if (m->repo_url[0]) {
        items[n++] = m->source == SMM_SRC_MONKEFORGE ? "Open MonkeForge Page" : m->source == SMM_SRC_GEODE ? "Open Geode Page" : "Open Thunderstore Page";
        items[n++] = "Copy Link";
    }
    double w = 200, ih = 30, h = n * ih + 8;
    R b = rect(ctx_x, ctx_y, w, h);
    if (b.x + w > K.w) b.x = K.w - w - 4;
    if (b.y + h > K.h) b.y = K.h - h - 4;
    int saved = K.blocked;
    K.blocked = 0;
    shadow(b, 8, 12, 0x77000000);
    fill(b, 8, col_lighten(P.surface, 6));
    stroke(inset(b, 0.5), 8, 1, P.border);
    int pick = -1;
    for (int i = 0; i < n; i++) {
        R ir = rect(b.x + 4, b.y + 4 + i * ih, b.w - 8, ih);
        int hov = ui_hover(ir);
        if (hov) fill(ir, 6, P.alt), ui_cursor(GOOME_CURSOR_HAND);
        tx_in(rect(ir.x + 10, ir.y, ir.w - 20, ir.h), items[i], 13, P.text, 0, AL_LEFT);
        if (ui_click(ir)) pick = i;
    }
    if (K.pressed && !inside(b, K.mx, K.my) && K.frame != ctx_frame) ctx_open = 0;
    K.blocked = saved;
    if (pick < 0) return;
    ctx_open = 0;
    if (pick == 0) {
        if (inst || dis) do_uninstall(m);
        else do_install(m);
    } else if (pick == 1) smm_open_url(m->repo_url);
    else if (pick == 2) goome_clipboard_set(K.g, m->repo_url);
}

static double btn_w(const char *s)
{
    return tx_w(s, 13, 0) + 22;
}

static void draw_detail(R dp)
{
    fill(dp, 0, P.alt);
    SmmMod *m = selected();
    if (!m) return;
    R c = inset(dp, 16);
    tx(c.x, c.y, m->name, 20, P.text, 1);
    char a[200];
    snprintf(a, sizeof(a), "by @%s  \xc2\xb7  ", m->author);
    double aw = tx_w(a, 13, 0);
    tx(c.x, c.y + 32, a, 13, P.sub, 0);
    char up[96];
    if (m->source == SMM_SRC_MONKEFORGE || m->source == SMM_SRC_GEODE) {
        snprintf(up, sizeof(up), "%d downloads  \xc2\xb7  v%s", m->upvotes, m->version);
        tx(c.x + aw, c.y + 32, up, 13, P.sub, 0);
    } else {
        snprintf(up, sizeof(up), "%d", m->upvotes);
        ic_up_tri(rect(c.x + aw, c.y + 37, 9, 9), P.sub);
        tx(c.x + aw + 12, c.y + 32, up, 13, P.sub, 0);
    }
    R bottom = rect(c.x, c.y + c.h - 60, c.w, 60);
    R desc = rect(c.x, c.y + 64, c.w, c.h - 64 - 60);
    tx_wrap(desc, m->description[0] ? m->description : "(no description)", 13, P.sub, 0, NULL);

    int inst = tutorial_on ? tutorial_done : is_installed(m);
    int dis = !tutorial_on && !inst && is_disabled(m);
    char st[64];
    snprintf(st, sizeof(st), "%s %s", inst || dis ? "\xe2\x97\x8f" : "\xe2\x97\x8b", inst ? "Installed" : dis ? "Disabled" : "Not installed");
    uint32_t stc = inst ? col_rgb(39, 201, 63) : dis ? col_rgb(255, 189, 46) : P.sub;
    double sx = c.x + c.w - 150;
    R sr = rect(sx, bottom.y, 150, bottom.h);
    double dot = 8;
    double tw = tx_w(inst || dis ? "Installed" : "Not installed", 13, 1);
    if (dis) tw = tx_w("Disabled", 13, 1);
    const char *word = inst ? "Installed" : dis ? "Disabled" : "Not installed";
    tx_in(sr, word, 13, stc, 1, AL_RIGHT);
    R dr = rect(sr.x + sr.w - tw - 16, sr.y + sr.h / 2 - dot / 2, dot, dot);
    if (inst || dis) goome_draw_circle(K.c, dr.x + 4, dr.y + 4, 4, stc);
    else goome_draw_ring(K.c, dr.x + 4, dr.y + 4, 3.4, 1.3, stc);
    (void)st;

    double x = bottom.x, by = bottom.y + (bottom.h - 30) / 2;
    char ibl[48];
    snprintf(ibl, sizeof(ibl), "%s", m->verified ? "Install" : "Install (Unverified)");
    if (!inst && !dis) {
        R br = rect(x, by, btn_w(ibl), 30);
        install_r = br;
        int busy = tutorial_busy || smm_queue_busy();
        if (w_button(br, ibl, BTN_ACCENT, !busy)) do_install(m);
        x += br.w + 6;
    }
    if (inst || dis) {
        R br = rect(x, by, btn_w("Uninstall"), 30);
        if (w_button(br, "Uninstall", BTN_SOLID, 1)) {
            if (tutorial_on) tutorial_done = 0;
            else do_uninstall(m);
        }
        x += br.w + 6;
    }
    const char *gh = m->source == SMM_SRC_MONKEFORGE ? "MonkeForge" : m->source == SMM_SRC_GEODE ? "Geode" : "Thunderstore";
    R gr = rect(x, by, btn_w(gh) + 16, 30);
    if (w_button(gr, "", BTN_SOLID, 1) && !tutorial_on && m->repo_url[0]) smm_open_url(m->repo_url);
    tx_in(rect(gr.x, gr.y, gr.w - 16, gr.h), gh, 13, P.text, 0, AL_CENTER);
    ic_ext(rect(gr.x + gr.w - 22, gr.y + 10, 10, 10), P.text);
    x += gr.w + 6;
    if (m->source == SMM_SRC_THUNDERSTORE && m->repo_url[0]) {
        R cr = rect(x, by, btn_w("Changelog") + 16, 30);
        int cl = w_button(cr, "", BTN_SOLID, 1);
        tx_in(rect(cr.x, cr.y, cr.w - 16, cr.h), "Changelog", 13, P.text, 0, AL_CENTER);
        if (cl) {
            char url[600];
            snprintf(url, sizeof(url), "%s/changelog/", m->repo_url);
            smm_open_url(url);
        }
        ic_ext(rect(cr.x + cr.w - 22, cr.y + 10, 10, 10), P.text);
    }
}

void panel_mods(R r)
{
    mods_poll();
    if (tutorial_busy) {
        tutorial_pct += 2;
        K.animating = 1;
        if (tutorial_pct >= 100) {
            tutorial_busy = 0;
            tutorial_done = 1;
            tutorial_pct = 0;
            mods_set_status("Example Mod installed.");
        } else {
            char t[80];
            snprintf(t, sizeof(t), "[%d%%] Installing Example Mod...", tutorial_pct);
            mods_set_status(t);
        }
    }
    int r_ = dlg_result(TAG_UNVERIFIED);
    if (r_ == DR_YES && sel >= 0 && sel < view_n) queue_install(shown(sel));
    r_ = dlg_result(TAG_UNINSTALL_DEPS);
    if (r_ == DR_YES && sel >= 0 && sel < view_n) finish_uninstall(shown(sel));

    R top = cut_top(&r, 44);
    fill(top, 0, P.surface);
    goome_radii bot = {0, 0, 8, 8};
    R row = rect(top.x + 8, top.y, top.w - 16, 38);
    R dd = cut_left(&row, 130);
    if (w_dropdown("tabdd", dd, TAB_NAMES, 4, &tab_idx, bot)) switch_tab(tab_idx);
    cut_left(&row, 6);
    char src[200];
    int source = smm_game_source();
    if (source == SMM_SRC_MONKEFORGE) snprintf(src, sizeof(src), "Source: MonkeForge");
    else if (source == SMM_SRC_THUNDERSTORE) snprintf(src, sizeof(src), "Source: Thunderstore (%s)", community());
    else if (source == SMM_SRC_GEODE) snprintf(src, sizeof(src), "Source: Geode");
    else snprintf(src, sizeof(src), "Source: None");
    R sb = rect(row.x, row.y, btn_w(src) + 6, 38);
    if (w_button_rd(sb, src, BTN_GHOST, 1, bot)) toggle_source();
    R refresh = rect(sb.x + sb.w + 4, row.y, btn_w("Refresh"), 38);
    if (w_button_rd(refresh, "Refresh", BTN_GHOST, !job_running(&load_job), bot)) refresh_list();
    double ew = btn_w("Install External Mod");
    double ex_x = top.x + (top.w - ew) / 2;
    if (ex_x < refresh.x + refresh.w + 8) ex_x = refresh.x + refresh.w + 8;
    double sw = row.x + row.w - (ex_x + ew + 8);
    if (sw > 160) sw = 160;
    if (sw < 90) sw = 90;
    R se = rect(row.x + row.w - sw, row.y, sw, row.h);
    if (w_input("search", se, search, sizeof(search), "Search mods...", 0, bot)) {
        rebuild_view();
        count_status();
    }
    R ex = rect(ex_x, top.y + 8, ew, 28);
    if (w_button(ex, "Install External Mod", BTN_SOLID, 1)) install_external();

    int right_list = smm_settings.layout == SMM_LAYOUT_R2MODMAN;
    R lp = right_list ? cut_right(&r, 380) : cut_left(&r, 380);
    fill(lp, 0, P.alt);
    if (right_list) {
        vline(lp.x, lp.y, lp.y + lp.h, col_rgb(55, 55, 55));
        draw_list(rect(lp.x + 1, lp.y, lp.w - 1, lp.h));
    } else {
        vline(lp.x + lp.w - 1, lp.y, lp.y + lp.h, col_rgb(55, 55, 55));
        draw_list(rect(lp.x, lp.y, lp.w - 1, lp.h));
    }
    draw_detail(r);
    draw_ctx_menu();
}
