#include "internal.h"
#include <stdlib.h>

#define BEPINEX_VERSION "5.4.23.5"
#define BONEWORKS_MELON_URL "https://github.com/LavaGang/MelonLoader/releases/download/v0.5.7/MelonLoader.x64.zip"
#define MELON_VERSION "0.7.3"
#define GDWEAVE_VERSION "2.0.14"
#define GDWEAVE_URL "https://github.com/NotNite/GDWeave/releases/download/v" GDWEAVE_VERSION "/GDWeave.zip"
#define GDWEAVE_SHA256 "7be3ca59150cdc8b177fa3e4525da293b71739be021b74af99eb56a1f2dd2603"
#define GDWEAVE_SIZE 1817549LL

static const char *ml_url(int x64)
{
    return x64 ? "https://github.com/LavaGang/MelonLoader/releases/download/v" MELON_VERSION "/MelonLoader.x64.zip"
               : "https://github.com/LavaGang/MelonLoader/releases/download/v" MELON_VERSION "/MelonLoader.x86.zip";
}

static const char *bep_url(int x64)
{
    return x64 ? "https://github.com/BepInEx/BepInEx/releases/download/v" BEPINEX_VERSION "/BepInEx_win_x64_" BEPINEX_VERSION ".zip"
               : "https://github.com/BepInEx/BepInEx/releases/download/v" BEPINEX_VERSION "/BepInEx_win_x86_" BEPINEX_VERSION ".zip";
}

static const char *entry_dll(int kind)
{
    if (kind == SMM_LOADER_GDWEAVE) return "winmm.dll";
    if (kind == SMM_LOADER_GEODE) return "XInput1_4.dll";
    return kind == SMM_LOADER_BEPINEX ? "winhttp.dll" : "version.dll";
}

static int bepinex_installed(const char *dir)
{
    char a[SMM_PATH], b[SMM_PATH];
    smm_join(a, sizeof a, dir, "BepInEx");
    smm_join(b, sizeof b, dir, "winhttp.dll");
    return smm_os_is_dir(a) && smm_os_is_file(b);
}

static int melon_installed(const char *dir)
{
    char a[SMM_PATH], b[SMM_PATH];
    smm_join(a, sizeof a, dir, "MelonLoader");
    smm_join(b, sizeof b, dir, "version.dll");
    return smm_os_is_dir(a) && smm_os_is_file(b);
}

static int gdweave_installed(const char *dir)
{
    char a[SMM_PATH], b[SMM_PATH], c[SMM_PATH];
    smm_join(a, sizeof a, dir, "GDWeave");
    smm_join(b, sizeof b, a, "core");
    smm_join(c, sizeof c, b, "GDWeave.dll");
    smm_join(a, sizeof a, dir, "winmm.dll");
    return smm_os_is_file(c) && smm_os_is_file(a);
}

static int geode_installed(const char *dir)
{
    char a[SMM_PATH], b[SMM_PATH];
    smm_join(a, sizeof a, dir, "Geode.dll");
    smm_join(b, sizeof b, dir, "XInput1_4.dll");
    return smm_os_is_file(a) && smm_os_is_file(b);
}

const char *smm_mod_ext(int kind)
{
    if (kind == SMM_LOADER_GEODE) return ".geode";
    return kind == SMM_LOADER_GODOT ? ".zip" : ".dll";
}

const char *smm_mods_folder_name(int kind)
{
    return kind == SMM_LOADER_GEODE ? "geode/mods" : "mods";
}

const char *smm_loader_name(int kind)
{
    if (kind == SMM_LOADER_GDWEAVE) return "GDWeave";
    if (kind == SMM_LOADER_GEODE) return "Geode";
    if (kind == SMM_LOADER_GODOT) return "Godot Mod Loader";
    return kind == SMM_LOADER_BEPINEX ? "BepInEx" : "MelonLoader";
}

int smm_loader_from_name(const char *name)
{
    if (!name) return -1;
    if (smm_strcasecmp(name, "BepInEx") == 0 || strcmp(name, "0") == 0) return SMM_LOADER_BEPINEX;
    if (smm_strcasecmp(name, "MelonLoader") == 0 || strcmp(name, "1") == 0) return SMM_LOADER_MELON;
    if (smm_strcasecmp(name, "GDWeave") == 0 || strcmp(name, "2") == 0) return SMM_LOADER_GDWEAVE;
    if (smm_strcasecmp(name, "Geode") == 0 || strcmp(name, "3") == 0) return SMM_LOADER_GEODE;
    if (smm_strcasecmp(name, "Godot") == 0 || smm_strcasecmp(name, "Godot Mod Loader") == 0 || strcmp(name, "4") == 0) return SMM_LOADER_GODOT;
    return -1;
}

int smm_loader_installed(int kind, const char *game_dir)
{
    if (kind == SMM_LOADER_GDWEAVE) return gdweave_installed(game_dir);
    if (kind == SMM_LOADER_GEODE) return geode_installed(game_dir);
    if (kind == SMM_LOADER_GODOT) return 1;
    return kind == SMM_LOADER_BEPINEX ? bepinex_installed(game_dir) : melon_installed(game_dir);
}

int smm_is_gdweave_game(void)
{
    char dir[SMM_PATH], p[SMM_PATH];
    if (!smm_game_dir(dir, sizeof dir)) return 0;
    if (!strcmp(smm_current_preset()->slug, "webfishing")) return 1;
    if (smm_strcasecmp(smm_basename(smm_settings.game_path), "webfishing.exe") == 0) return 1;
    smm_join(p, sizeof p, dir, "GDWeave");
    return smm_os_is_dir(p);
}

int smm_detect_loader(void)
{
    char dir[SMM_PATH];
    if (!smm_game_dir(dir, sizeof dir)) return SMM_LOADER_BEPINEX;
    int forced = smm_loader_from_name(smm_map_get(&smm_settings.loader_overrides, smm_settings.game_name));
    if (forced >= 0) return forced;
    if (smm_is_gdweave_game()) return SMM_LOADER_GDWEAVE;
    int usual = smm_loader_from_name(smm_game_preset()->loader);
    if (usual == SMM_LOADER_GEODE || usual == SMM_LOADER_GODOT) return usual;
    if (geode_installed(dir)) return SMM_LOADER_GEODE;
    if (bepinex_installed(dir)) return SMM_LOADER_BEPINEX;
    if (melon_installed(dir) || usual == SMM_LOADER_MELON) return SMM_LOADER_MELON;
    char ga[SMM_PATH];
    smm_join(ga, sizeof ga, dir, "GameAssembly.dll");
    return smm_os_is_file(ga) ? SMM_LOADER_MELON : SMM_LOADER_BEPINEX;
}

int smm_exe_is_x64(const char *exe)
{
    FILE *f = smm_os_fopen(exe, "rb");
    if (!f) return 1;
    unsigned char h[64];
    int x64 = 1;
    if (fread(h, 1, 64, f) == 64 && h[0] == 'M' && h[1] == 'Z') {
        long pe = (long)(h[0x3C] | h[0x3D] << 8 | h[0x3E] << 16 | (unsigned)h[0x3F] << 24);
        unsigned char s[6];
        if (pe > 0 && fseek(f, pe, SEEK_SET) == 0 && fread(s, 1, 6, f) == 6 && s[0] == 'P' && s[1] == 'E' && s[2] == 0 && s[3] == 0)
            x64 = !(s[4] == 0x4c && s[5] == 0x01);
    }
    fclose(f);
    return x64;
}

static int gdweave_install(const char *game_dir, SmmProgress *p, void (*wipe)(void))
{
    char tmp[SMM_PATH], zip[SMM_PATH];
    smm_os_temp_dir(tmp, sizeof tmp);
    smm_os_mkdir_p(tmp);
    smm_join(zip, sizeof zip, tmp, "GDWeave_install.zip");
    smm_progress(p, 5, "Downloading GDWeave...");
    if (smm_http_download_max(GDWEAVE_URL, zip, p, "GDWeave", 5, 80, GDWEAVE_SIZE) != 0) return -1;
    int rc = smm_gd_loader_from_zip(zip, game_dir, smm_demo_enabled() ? NULL : GDWEAVE_SHA256, smm_demo_enabled() ? 0 : GDWEAVE_SIZE, p, wipe);
    smm_os_remove(zip);
    return rc;
}

int smm_loader_install_after(int kind, const char *game_dir, SmmProgress *p, void (*wipe)(void))
{
    if (kind == SMM_LOADER_GDWEAVE) return gdweave_install(game_dir, p, wipe);
    if (kind == SMM_LOADER_GEODE) return smm_geode_loader_install(game_dir, p, wipe);
    if (kind == SMM_LOADER_GODOT) {
        char mods[SMM_PATH];
        if (wipe) wipe();
        smm_join(mods, sizeof mods, game_dir, "mods");
        smm_os_mkdir_p(mods);
        smm_progress(p, 100, "Godot Mod Loader is built into the game.");
        return 0;
    }
    int x64 = smm_exe_is_x64(smm_settings.game_path);
    const char *url = kind == SMM_LOADER_BEPINEX ? bep_url(x64) : ml_url(x64);
    if (kind == SMM_LOADER_MELON && !strcmp(smm_game_preset()->slug, "boneworks")) url = BONEWORKS_MELON_URL;
    const char *name = smm_loader_name(kind);
    char tmp[SMM_PATH], file[96];
    smm_os_temp_dir(tmp, sizeof tmp);
    smm_os_mkdir_p(tmp);
    smm_fmt(file, sizeof file, "%s_install.zip", name);
    char zip[SMM_PATH];
    smm_join(zip, sizeof zip, tmp, file);
    smm_progress(p, 5, "Downloading %s...", name);
    if (smm_http_download(url, zip, p, name, 5, 85) != 0) return -1;
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) {
        smm_os_remove(zip);
        return -1;
    }
    if (wipe) wipe();
    smm_progress(p, 88, "Extracting %s...", name);
    int rc = smm_zip_extract_all(&z, game_dir);
    smm_zip_close(&z);
    smm_os_remove(zip);
    if (rc != 0) return -1;
    char d[SMM_PATH], sub[SMM_PATH];
    if (kind == SMM_LOADER_BEPINEX) {
        smm_join(d, sizeof d, game_dir, "BepInEx");
        const char *subs[] = {"plugins", "config", "patchers"};
        for (int i = 0; i < 3; i++) {
            smm_join(sub, sizeof sub, d, subs[i]);
            smm_os_mkdir_p(sub);
        }
    } else {
        const char *subs[] = {"Mods", "Plugins", "UserData"};
        for (int i = 0; i < 3; i++) {
            smm_join(sub, sizeof sub, game_dir, subs[i]);
            smm_os_mkdir_p(sub);
        }
    }
    smm_progress(p, 98, "Cleaning up...");
    smm_progress(p, 100, "%s installed.", name);
    return 0;
}

int smm_loader_install(int kind, const char *game_dir, SmmProgress *p)
{
    return smm_loader_install_after(kind, game_dir, p, NULL);
}

int smm_loader_uninstall(int kind, const char *game_dir)
{
    char path[SMM_PATH];
    if (kind == SMM_LOADER_GDWEAVE) {
        smm_join(path, sizeof path, game_dir, "GDWeave");
        smm_os_remove_tree(path);
        const char *files[] = {"winmm.dll", "winmm.dll.disabled"};
        for (int i = 0; i < 2; i++) {
            smm_join(path, sizeof path, game_dir, files[i]);
            smm_os_remove(path);
        }
    } else if (kind == SMM_LOADER_GEODE) {
        smm_join(path, sizeof path, game_dir, "geode");
        smm_os_remove_tree(path);
        const char *files[] = {"XInput1_4.dll", "XInput1_4.dll.disabled", "Geode.dll", "GeodeUpdater.exe"};
        for (int i = 0; i < 4; i++) {
            smm_join(path, sizeof path, game_dir, files[i]);
            smm_os_remove(path);
        }
    } else if (kind == SMM_LOADER_GODOT) {
        return 0;
    } else if (kind == SMM_LOADER_BEPINEX) {
        smm_join(path, sizeof path, game_dir, "BepInEx");
        smm_os_remove_tree(path);
        const char *files[] = {"winhttp.dll", "winhttp.dll.disabled", "doorstop_config.ini"};
        for (int i = 0; i < 3; i++) {
            smm_join(path, sizeof path, game_dir, files[i]);
            smm_os_remove(path);
        }
    } else {
        const char *dirs[] = {"MelonLoader", "Mods", "Plugins", "UserData", "UserLibs"};
        for (int i = 0; i < 5; i++) {
            smm_join(path, sizeof path, game_dir, dirs[i]);
            smm_os_remove_tree(path);
        }
        const char *files[] = {"version.dll", "version.dll.disabled"};
        for (int i = 0; i < 2; i++) {
            smm_join(path, sizeof path, game_dir, files[i]);
            smm_os_remove(path);
        }
    }
    return 0;
}

int smm_loader_mods_enabled(int kind, const char *game_dir)
{
    char p[SMM_PATH];
    if (kind == SMM_LOADER_GODOT) return 1;
    smm_join(p, sizeof p, game_dir, entry_dll(kind));
    return smm_os_is_file(p);
}

int smm_loader_toggle_mods(int kind, const char *game_dir)
{
    char active[SMM_PATH], off[SMM_PATH];
    if (kind == SMM_LOADER_GODOT) return -1;
    smm_join(active, sizeof active, game_dir, entry_dll(kind));
    smm_fmt(off, sizeof off, "%s.disabled", active);
    if (smm_os_is_file(active)) {
        smm_os_remove(off);
        return smm_os_rename(active, off);
    }
    if (smm_os_is_file(off)) return smm_os_rename(off, active);
    return -1;
}

int smm_autodetect_game(char *out, size_t n)
{
    return smm_preset_locate(smm_current_preset(), out, n);
}
