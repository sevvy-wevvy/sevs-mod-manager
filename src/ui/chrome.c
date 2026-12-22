#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "../core/internal.h"

#define TITLE_H 40
#define TAB_H 38
#define STATUS_H 24
#define WIN_RAD 14
#define SIDE_W 200
#define R2_TOP 30
#define MONKE_TITLE_H 30
#define MONKE_TAB_H 38
#define COMPACT_TOP 30
#define COMPACT_W 52
#define BIG_TITLE_H 52
#define BIG_TAB_H 68

static const char *const NAV[TAB_COUNT] = {"Mods", "Installed", "Logs", "Loadouts", "Modpacks", "Config", "Settings"};

static double ul_x, ul_w, ul_tx, ul_tw;
static int ul_init;
static int starting, running;
static long launched_at, last_poll, starting_since;
static int menu_open;
static int menu_frame;
#define MENU_MAX 64
static char menu_names[MENU_MAX][128];
static char menu_paths[MENU_MAX][1024];
static int menu_n;
static int menu_disabled[MENU_MAX];
static Scroll menu_scroll;
static R menu_anchor;
static int menu_up;
static int light_hover[3];

static int layout(void)
{
    return smm_settings.layout;
}

static int file_exists(const char *p)
{
    return smm_os_is_file(p);
}

void play_state(int *s, int *r)
{
    *s = starting;
    *r = running;
}

static void build_menu(void)
{
    menu_n = 0;
    menu_scroll.off = 0;
    for (int i = 0; i < smm_preset_count() && menu_n < MENU_MAX; i++) {
        const SmmPreset *p = smm_preset_at(i);
        if (strcmp(p->name, "Custom") == 0) continue;
        char found[1024];
        if (!smm_preset_locate(p, found, sizeof(found))) {
            if (strcasecmp(p->name, smm_settings.game_name) != 0 || !file_exists(smm_settings.game_path)) continue;
            snprintf(found, sizeof(found), "%s", smm_settings.game_path);
        }
        snprintf(menu_names[menu_n], 128, "%s", p->name);
        snprintf(menu_paths[menu_n], 1024, "%s", found);
        menu_disabled[menu_n] = strcasecmp(p->name, smm_settings.game_name) == 0;
        menu_n++;
    }
    for (int i = 0; i < smm_settings.custom_games.n && menu_n < MENU_MAX; i++) {
        if (!file_exists(smm_settings.custom_games.v[i])) continue;
        snprintf(menu_names[menu_n], 128, "%s", smm_settings.custom_games.k[i]);
        snprintf(menu_paths[menu_n], 1024, "%s", smm_settings.custom_games.v[i]);
        menu_disabled[menu_n] = strcasecmp(menu_names[menu_n], smm_settings.game_name) == 0;
        menu_n++;
    }
}

static void quick_switch(const char *path, const char *name)
{
    snprintf(smm_settings.game_path, sizeof(smm_settings.game_path), "%s", path);
    snprintf(smm_settings.game_name, sizeof(smm_settings.game_name), "%s", name);
    smm_state_save();
    smm_ensure_sb_folder();
    smm_dc_load_settings();
    app_game_changed();
    app_status("Switched to %s.", name);
}

static void menu_overlay(void)
{
    if (!menu_open) return;
    double ih = row_h(30, 30), w = 220 * K.fs;
    double full = (menu_n ? menu_n : 1) * ih;
    double room = menu_up ? menu_anchor.y - 16 : K.h - menu_anchor.y - menu_anchor.h - 16;
    double h = (full + 8 > room ? room : full + 8);
    R b = rect(menu_anchor.x + menu_anchor.w - w, menu_anchor.y + menu_anchor.h + 4, w, h);
    if (menu_up) b = rect(menu_anchor.x + 8, menu_anchor.y - h - 4, w, h);
    int saved = K.blocked;
    K.blocked = 0;
    shadow(b, 8, 12, 0x77000000);
    fill(b, 8, col_lighten(P.surface, 6));
    stroke(inset(b, 0.5), 8, 1, P.border);
    if (!menu_n) tx_in(rect(b.x + 12, b.y + 4, b.w - 24, ih), "No other games set up yet", 13, P.sub, 0, AL_LEFT);
    R inner = rect(b.x, b.y + 4, b.w, b.h - 8);
    sc_begin(&menu_scroll, inner, menu_n * ih);
    for (int i = 0; i < menu_n; i++) {
        R ir = rect(b.x + 4, inner.y + i * ih - menu_scroll.off, b.w - 8, ih);
        if (ir.y + ih < inner.y || ir.y > inner.y + inner.h) continue;
        int hov = !menu_disabled[i] && ui_hover(ir);
        if (hov) fill(ir, 6, P.alt), ui_cursor(GOOME_CURSOR_HAND);
        draw_game_dot(rect(ir.x + 8, ir.y + (ih - 22) / 2, 22, 22), menu_names[i], menu_paths[i]);
        tx_fit(rect(ir.x + 38, ir.y, ir.w - 48, ir.h), menu_names[i], 13, menu_disabled[i] ? P.sub : P.text, 0, AL_LEFT);
        if (hov && ui_click(ir)) {
            quick_switch(menu_paths[i], menu_names[i]);
            menu_open = 0;
        }
    }
    sc_end(&menu_scroll, inner, menu_n * ih);
    if (K.pressed && !inside(b, K.mx, K.my) && K.frame != menu_frame) menu_open = 0;
    K.blocked = saved;
}

static void poll_game(void)
{
    if (K.now - last_poll < 1000) return;
    last_poll = K.now;
    int r = app_has_game() ? smm_game_running() > 0 : 0;
    if (starting) {
        if (r) starting = 0;
        else if (launched_at && K.now - launched_at > 30000) starting = 0, launched_at = 0;
    }
    if (r == running) return;
    if (!r && running && launched_at && K.now - launched_at < 10000) {
        char m[300];
        snprintf(m, sizeof(m), "%s closed just a few seconds after launching. It may have crashed. Check the log?", smm_settings.game_name);
        dlg_message(TAG_GAME_CLOSED, "Game Closed Quickly", m, DB_YESNO, DI_WARN);
    }
    launched_at = 0;
    running = r;
    logs_game_state(r);
}

static void do_launch(void)
{
    if (smm_game_launch() >= 0) {
        launched_at = K.now;
        if (smm_strs_find(&smm_settings.disable_starting_indicator, smm_settings.game_name, 1) < 0) {
            starting = 1;
            starting_since = K.now;
        }
    }
}

static void on_play(void)
{
    if (starting) return;
    if (running) {
        smm_game_stop();
        return;
    }
    if (!app_has_game()) return;
    if (proton_before_play(do_launch)) return;
    do_launch();
}

static void draw_play(R r)
{
    uint32_t tint = starting ? col_rgb(52, 120, 246) : running ? col_rgb(220, 60, 60) : col_rgb(60, 190, 100);
    uint32_t f = col_lerp(P.alt, tint, 0.3), h = col_lerp(P.alt, tint, 0.45);
    const char *label = starting ? "Starting..." : running ? "Stop" : "Play";
    int big = layout() == SMM_LAYOUT_BIG, small = r.w < 60;
    if (big) f = col_lerp(P.alt, tint, 0.65), h = col_lerp(P.alt, tint, 0.85);
    int hov = ui_hover(r);
    if (hov) ui_cursor(GOOME_CURSOR_HAND);
    fill(r, big ? 12 : 8, hov ? h : f);
    if (layout() == SMM_LAYOUT_MONKE) stroke(inset(r, 1), 0, 2, hov ? tint : col_lerp(P.border, tint, 0.5));
    double size = big ? 17 : 12, gs = big ? 16 : small ? 14 : 10;
    double tw = small ? 0 : tx_w(label, size, 1), iw = starting && !small ? 0 : gs;
    double x = r.x + (r.w - tw - (iw && tw ? iw + 7 : iw)) / 2;
    if (iw) {
        R ir = rect(x, r.y + (r.h - gs) / 2, gs, gs);
        if (running) ic_stop(inset(ir, 0.5), P.text);
        else ic_play(rect(ir.x + 1, ir.y - 0.5, gs - 1, gs + 1), starting ? P.sub : P.text);
        x += iw + 7;
    }
    if (!small) tx(x, r.y + (r.h - tx_h(size)) / 2, label, size, P.text, 1);
    else w_tooltip(r, label);
    if (ui_click(r)) on_play();
}

static void light(int i, double x, double y, uint32_t c, int *action)
{
    R r = rect(x - 3, y - 3, 18, 18);
    int hov = ui_hover(r);
    if (hov) ui_cursor(GOOME_CURSOR_HAND);
    double target = hov ? 1 : 0;
    double g = (light_hover[i] ? 1.0 : 0.0);
    (void)g;
    if (hov) goome_draw_circle(K.c, x + 6, y + 6, 8, col_alpha(0xFFFFFFFF, 60));
    goome_draw_circle(K.c, x + 6, y + 6, 6, c);
    light_hover[i] = (int)target;
    if (ui_click(r)) *action = i + 1;
}

typedef struct {
    R title, tabs, side, body, status;
} Frame;

static int side_width(int lay)
{
    return lay == SMM_LAYOUT_R2MODMAN ? SIDE_W : lay == SMM_LAYOUT_COMPACT ? COMPACT_W : 0;
}

static Frame frame(void)
{
    Frame f;
    memset(&f, 0, sizeof(f));
    int lay = layout();
    f.status = rect(0, K.h - STATUS_H, K.w, STATUS_H);
    if (lay == SMM_LAYOUT_R2MODMAN) {
        f.side = rect(0, 0, SIDE_W, K.h);
        f.title = rect(0, 0, SIDE_W, R2_TOP);
        f.status = rect(SIDE_W, K.h - STATUS_H, K.w - SIDE_W, STATUS_H);
        f.body = rect(SIDE_W, 0, K.w - SIDE_W, K.h - STATUS_H);
    } else if (lay == SMM_LAYOUT_COMPACT) {
        f.title = rect(0, 0, K.w, COMPACT_TOP);
        f.side = rect(0, COMPACT_TOP, COMPACT_W, K.h - COMPACT_TOP - STATUS_H);
        f.body = rect(COMPACT_W, COMPACT_TOP, K.w - COMPACT_W, K.h - COMPACT_TOP - STATUS_H);
    } else if (lay == SMM_LAYOUT_BIG) {
        f.title = rect(0, 0, K.w, BIG_TITLE_H);
        f.tabs = rect(0, K.h - STATUS_H - BIG_TAB_H, K.w, BIG_TAB_H);
        f.body = rect(0, BIG_TITLE_H + 1, K.w, K.h - BIG_TITLE_H - BIG_TAB_H - 2 - STATUS_H);
    } else {
        int mk = lay == SMM_LAYOUT_MONKE;
        double th = mk ? MONKE_TITLE_H : TITLE_H, nh = mk ? MONKE_TAB_H : TAB_H;
        f.title = rect(0, 0, K.w, th);
        f.tabs = rect(0, th, K.w, nh);
        f.body = rect(0, th + nh + 1, K.w, K.h - th - nh - 1 - STATUS_H);
    }
    return f;
}

static void lights(R r)
{
    int act = 0;
    light(0, r.x + 14, r.y + 13, col_rgb(255, 95, 86), &act);
    light(1, r.x + 36, r.y + 13, col_rgb(255, 189, 46), &act);
    light(2, r.x + 58, r.y + 13, col_rgb(39, 201, 63), &act);
    if (act == 1) K.quit = 1;
    if (act == 2) goome_window_state(K.g, GOOME_STATE_MINIMIZED);
    if (act == 3) goome_window_state(K.g, K.maximized ? GOOME_STATE_NORMAL : GOOME_STATE_MAXIMIZED);
}

static void drag_zone(R drag)
{
    if (K.pressed && ui_hover(drag) && !K.blocked) goome_window_drag(K.g, 0);
    if (K.dbl && ui_hover(drag)) goome_window_state(K.g, K.maximized ? GOOME_STATE_NORMAL : GOOME_STATE_MAXIMIZED);
}

static void toggle_menu(R anchor, int up)
{
    if (menu_open) menu_open = 0;
    else build_menu(), menu_open = 1, menu_up = up, menu_anchor = anchor, menu_frame = K.frame;
}

static void draw_title(R r, int rounded)
{
    int lay = layout();
    fill_rd(r, (goome_radii){rounded ? WIN_RAD : 0, rounded ? WIN_RAD : 0, 0, 0}, P.surface);
    lights(rect(r.x, r.y + (lay == SMM_LAYOUT_COMPACT ? -4 : lay == SMM_LAYOUT_BIG ? 6 : 0), r.w, r.h));
    tx_in(r, "Sev's Mod Manager", 13, P.text, 0, AL_CENTER);

    double sw = lay == SMM_LAYOUT_BIG ? 280 : 200;
    R box = rect(r.x + r.w - sw, r.y, sw, r.h);
    R iconbox = cut_right(&box, lay == SMM_LAYOUT_BIG ? 46 : 32);
    double side = lay == SMM_LAYOUT_BIG ? 28 : 20;
    int has = app_has_game();
    if (has) draw_game_dot(rect(iconbox.x + 6, r.y + (r.h - side) / 2, side, side), smm_settings.game_name, smm_settings.game_path);
    char label[160];
    snprintf(label, sizeof(label), "%s", has ? smm_settings.game_name : "No game selected");
    R lr = rect(box.x, box.y, box.w - 8, box.h);
    tx_fit(lr, label, 11.3, P.sub, 0, AL_RIGHT);
    R hit = rect(box.x, r.y, sw, r.h);
    if (ui_hover(hit)) ui_cursor(GOOME_CURSOR_HAND);
    if (ui_click(hit)) toggle_menu(hit, 0);

    drag_zone(rect(r.x + 78, r.y, r.w - 78 - sw, r.h));
}

static R nav_rect(R strip, int i)
{
    if (layout() == SMM_LAYOUT_MONKE) return rect(strip.x + 6 + i * 90, strip.y, 90, strip.h);
    if (layout() == SMM_LAYOUT_BIG) {
        double w = floor((strip.w - 184) / TAB_COUNT);
        return rect(strip.x + 8 + i * w, strip.y + 6, w - 4, strip.h - 12);
    }
    return rect(strip.x + 8 + i * 90, strip.y + 3, 90, 32);
}

static R side_nav_rect(int i)
{
    if (layout() == SMM_LAYOUT_COMPACT) return rect(6, COMPACT_TOP + 8 + i * 44, COMPACT_W - 12, 40);
    return rect(8, R2_TOP + 10 + i * 38, SIDE_W - 16, 36);
}

static R side_play_rect(void)
{
    return rect(8, K.h - 48 - 44 + 4, SIDE_W - 16, 36);
}

static R side_game_rect(void)
{
    return rect(0, K.h - 48, SIDE_W, 48);
}

static void nav_click(int i)
{
    if (!ui_click(tab_rect(i))) return;
    if (!tutorial_active() || i == TAB_MODS || i == TAB_INSTALLED) app_goto_tab(i);
}

static void nav_icon(int i, R r, uint32_t c)
{
    double x = r.x, y = r.y, w = r.w;
    double u = w / 18;
    switch (i) {
    case TAB_MODS:
        for (int k = 0; k < 4; k++) goome_draw_round_rect(K.c, x + (k % 2) * 10 * u, y + (k / 2) * 10 * u, 8 * u, 8 * u, 2, c);
        break;
    case TAB_INSTALLED:
        goome_draw_line(K.c, x + 9 * u, y + u, x + 9 * u, y + 11 * u, 2 * u, c);
        goome_draw_line(K.c, x + 4 * u, y + 7 * u, x + 9 * u, y + 12 * u, 2 * u, c);
        goome_draw_line(K.c, x + 14 * u, y + 7 * u, x + 9 * u, y + 12 * u, 2 * u, c);
        goome_draw_line(K.c, x + u, y + 16 * u, x + 17 * u, y + 16 * u, 2 * u, c);
        break;
    case TAB_LOGS:
        for (int k = 0; k < 4; k++) goome_draw_rect(K.c, x + u, y + (2 + k * 4.4) * u, (k % 2 ? 11 : 16) * u, 1.8 * u, c);
        break;
    case TAB_LOADOUTS:
        goome_draw_triangle(K.c, x + 9 * u, y, x, y + 5 * u, x + 18 * u, y + 5 * u, c);
        goome_draw_triangle(K.c, x + 9 * u, y + 10 * u, x, y + 5 * u, x + 18 * u, y + 5 * u, c);
        for (int k = 0; k < 2; k++) {
            goome_draw_line(K.c, x + u, y + (10 + k * 4) * u, x + 9 * u, y + (14 + k * 4) * u, 1.6 * u, c);
            goome_draw_line(K.c, x + 17 * u, y + (10 + k * 4) * u, x + 9 * u, y + (14 + k * 4) * u, 1.6 * u, c);
        }
        break;
    case TAB_MODPACKS:
        goome_draw_round_rect(K.c, x, y + u, 18 * u, 5 * u, 1.5, c);
        goome_draw_rrect_line(K.c, x + 1.5 * u, y + 7 * u, 15 * u, 10 * u, goome_radius(1.5), 1.8 * u, c);
        goome_draw_rect(K.c, x + 6 * u, y + 9.5 * u, 6 * u, 2 * u, c);
        break;
    case TAB_CONFIG:
        for (int k = 0; k < 3; k++) {
            goome_draw_rect(K.c, x, y + (3 + k * 6) * u, 18 * u, 1.6 * u, c);
            goome_draw_circle(K.c, x + (k == 1 ? 12 : 5) * u, y + (3.8 + k * 6) * u, 2.8 * u, c);
        }
        break;
    default:
        goome_draw_ring(K.c, x + 9 * u, y + 9 * u, 5 * u, 3 * u, c);
        for (int k = 0; k < 8; k++) {
            double a = k * 0.785398;
            goome_draw_line(K.c, x + (9 + 6 * cos(a)) * u, y + (9 + 6 * sin(a)) * u, x + (9 + 8.5 * cos(a)) * u, y + (9 + 8.5 * sin(a)) * u, 2.4 * u, c);
        }
        break;
    }
}

static void draw_tabs(R r)
{
    int lay = layout();
    int mk = lay == SMM_LAYOUT_MONKE, big = lay == SMM_LAYOUT_BIG;
    fill(r, 0, P.surface);
    int cur = app_tab();
    for (int i = 0; i < TAB_COUNT; i++) {
        R b = nav_rect(r, i);
        int hov = ui_hover(b);
        if (hov || (big && i == cur)) fill(b, 8, P.alt);
        if (hov) ui_cursor(GOOME_CURSOR_HAND);
        if (mk) stroke(inset(b, 1), 0, 2, P.border);
        if (big) {
            nav_icon(i, rect(b.x + (b.w - 20) / 2, b.y + 8, 20, 20), i == cur ? P.text : P.sub);
            tx_fit(rect(b.x + 2, b.y + 31, b.w - 4, 22), NAV[i], 12.5, i == cur ? P.text : P.sub, i == cur, AL_CENTER);
        } else tx_in(b, NAV[i], 13, P.text, i == cur, AL_CENTER);
        nav_click(i);
    }
    R cb = nav_rect(r, cur);
    ul_tx = cb.x + 6 - r.x;
    ul_tw = cb.w - 12;
    if (!ul_init) ul_x = ul_tx, ul_w = ul_tw, ul_init = 1;
    ul_x += (ul_tx - ul_x) * 0.28;
    ul_w += (ul_tw - ul_w) * 0.28;
    if (fabs(ul_x - ul_tx) > 0.4 || fabs(ul_w - ul_tw) > 0.4) K.animating = 1;
    else ul_x = ul_tx, ul_w = ul_tw;
    fill(rect(r.x + ul_x, big ? r.y + 1 : r.y + r.h - 4, ul_w, 3), 2, P.accent);
    draw_play(play_rect());
}

static void draw_rail(Frame f)
{
    fill(f.side, 0, P.surface);
    vline(f.side.x + f.side.w - 1, f.side.y, f.side.y + f.side.h, P.border);
    int cur = app_tab();
    for (int i = 0; i < TAB_COUNT; i++) {
        R b = side_nav_rect(i);
        int hov = ui_hover(b);
        if (i == cur) fill(b, 10, P.accent);
        else if (hov) fill(b, 10, P.alt);
        if (hov) ui_cursor(GOOME_CURSOR_HAND);
        nav_icon(i, rect(b.x + (b.w - 18) / 2, b.y + (b.h - 18) / 2, 18, 18), i == cur ? P.accent_text : hov ? P.text : P.sub);
        w_tooltip(b, NAV[i]);
        nav_click(i);
    }
    draw_play(play_rect());
}

static void draw_sidebar(Frame f)
{
    fill(f.side, 0, P.surface);
    lights(f.title);
    drag_zone(rect(78, 0, SIDE_W - 78, R2_TOP));
    int cur = app_tab();
    for (int i = 0; i < TAB_COUNT; i++) {
        R b = side_nav_rect(i);
        int hov = ui_hover(b);
        if (i == cur) fill(b, 0, P.accent);
        else if (hov) fill(b, 0, P.alt);
        if (hov) ui_cursor(GOOME_CURSOR_HAND);
        tx_in(rect(b.x + 14, b.y, b.w - 22, b.h), NAV[i], 13, i == cur ? P.accent_text : P.text, 0, AL_LEFT);
        nav_click(i);
    }
    draw_play(play_rect());
    R g = side_game_rect();
    int has = app_has_game();
    if (has) draw_game_dot(rect(12, g.y + 8, 32, 32), smm_settings.game_name, smm_settings.game_path);
    tx_fit(rect(52, g.y, SIDE_W - 60, g.h), has ? smm_settings.game_name : "No game selected", 11.3, P.text, 0, AL_LEFT);
    if (ui_hover(g)) ui_cursor(GOOME_CURSOR_HAND);
    if (ui_click(g)) toggle_menu(g, 1);
}

R tab_rect(int i)
{
    int lay = layout();
    if (lay == SMM_LAYOUT_R2MODMAN || lay == SMM_LAYOUT_COMPACT) return side_nav_rect(i);
    return nav_rect(frame().tabs, i);
}

R play_rect(void)
{
    int lay = layout();
    if (lay == SMM_LAYOUT_R2MODMAN) return side_play_rect();
    if (lay == SMM_LAYOUT_COMPACT) return rect(6, K.h - STATUS_H - 48, COMPACT_W - 12, 40);
    if (lay == SMM_LAYOUT_BIG) return rect(K.w - 168, K.h - STATUS_H - BIG_TAB_H + 8, 156, BIG_TAB_H - 16);
    if (lay == SMM_LAYOUT_MONKE) return rect(K.w - 130 + 8, MONKE_TITLE_H, 114, MONKE_TAB_H);
    return rect(K.w - 130 + 8, TITLE_H + 3, 114, 32);
}

void chrome_layout_changed(int from, int to)
{
    ul_init = 0;
    menu_open = 0;
    if (!K.windowed || K.maximized) return;
    int add = side_width(to) - side_width(from);
    if (add) goome_window_size(K.g, (int)K.w + add, (int)K.h);
}

static void draw_status(R r, int rounded, int grip)
{
    fill_rd(r, (goome_radii){0, 0, rounded ? WIN_RAD : 0, rounded ? WIN_RAD : 0}, P.alt);
    tx_in(rect(r.x + 8, r.y, r.w - 60, r.h), app_status_text(), 11, P.sub, 0, AL_LEFT);
    if (!grip) return;
    double x = r.x + r.w - 14, y = r.y + r.h - 6;
    goome_draw_line(K.c, x, y - 8, x - 8, y, 1.4, P.border);
    goome_draw_line(K.c, x, y - 4, x - 4, y, 1.4, P.border);
}

static void edge_resize(void)
{
    if (K.maximized || K.blocked) return;
    double g = 6;
    int e = 0;
    if (K.mx < g) e |= GOOME_EDGE_LEFT;
    if (K.mx >= K.w - g) e |= GOOME_EDGE_RIGHT;
    if (K.my < g) e |= GOOME_EDGE_TOP;
    if (K.my >= K.h - g) e |= GOOME_EDGE_BOTTOM;
    if (!e) return;
    int cur = GOOME_CURSOR_ARROW;
    if ((e & 3) && (e & 12)) cur = ((e & 1) && (e & 4)) || ((e & 2) && (e & 8)) ? GOOME_CURSOR_RESIZE_NWSE : GOOME_CURSOR_RESIZE_NESW;
    else if (e & 3) cur = GOOME_CURSOR_RESIZE_EW;
    else cur = GOOME_CURSOR_RESIZE_NS;
    ui_cursor(cur);
    if (K.pressed) goome_window_drag(K.g, e);
}

void chrome_reset(void)
{
    menu_open = 0;
}

void chrome_draw(void)
{
    static int last_layout = -1;
    int lay = layout();
    if (last_layout >= 0 && last_layout != lay) chrome_layout_changed(last_layout, lay);
    last_layout = lay;
    K.square = lay == SMM_LAYOUT_R2MODMAN || lay == SMM_LAYOUT_MONKE;
    K.fs = lay == SMM_LAYOUT_BIG ? 1.18 : 1;
    int st = goome_window_get_state(K.g);
    K.maximized = st == GOOME_STATE_MAXIMIZED || st == GOOME_STATE_FULLSCREEN;
    int rounded = !K.maximized && !K.square;
    goome_erase(K.c, 0, 0, K.w, K.h);
    fill(rect(0, 0, K.w, K.h), rounded ? WIN_RAD : 0, P.bg);

    poll_game();
    tutorial_pre();
    int saved = K.blocked;
    K.blocked = saved || dlg_any() || menu_open || w_dropdown_open();
    int blocked_all = K.blocked;
    Frame f = frame();

    if (menu_open && !w_dropdown_open()) K.blocked = 1;
    if (lay == SMM_LAYOUT_R2MODMAN) {
        draw_sidebar(f);
    } else if (lay == SMM_LAYOUT_COMPACT) {
        draw_title(f.title, rounded);
        draw_rail(f);
    } else {
        draw_title(f.title, rounded);
        draw_tabs(f.tabs);
        if (lay == SMM_LAYOUT_BIG) hline(0, K.w, f.title.h, P.border);
        hline(0, K.w, lay == SMM_LAYOUT_BIG ? f.tabs.y - 1 : f.tabs.y + f.tabs.h, P.border);
    }
    switch (app_tab()) {
    case TAB_MODS: panel_mods(f.body); break;
    case TAB_INSTALLED: panel_installed(f.body); break;
    case TAB_LOGS: panel_logs(f.body); break;
    case TAB_LOADOUTS: panel_loadouts(f.body); break;
    case TAB_MODPACKS: panel_modpacks(f.body); break;
    case TAB_CONFIG: panel_config(f.body); break;
    case TAB_SETTINGS: panel_settings(f.body); break;
    }
    draw_status(f.status, rounded, !K.square);
    K.blocked = saved;
    if (!blocked_all) edge_resize();
    menu_overlay();
    w_dropdown_overlay();
    double fs = K.fs;
    K.fs = 1;
    dlg_draw();
    tutorial_draw();
    K.fs = fs;
    w_tooltip_overlay();
}
