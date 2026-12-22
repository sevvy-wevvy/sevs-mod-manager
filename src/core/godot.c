#include "internal.h"
#include <stdlib.h>

#define UNPACKED "mods-unpacked/"
#define GODOT_MAX_UNPACKED (1024LL * 1024 * 1024)

int smm_godot_is_loader_package(const char *full_name)
{
    return smm_stristr(full_name, "GodotModLoader") != NULL;
}

int smm_godot_mod_dirs(const char *zip, SmmStrs *out)
{
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) return -1;
    size_t pl = strlen(UNPACKED);
    for (int i = 0; i < z.n; i++) {
        const char *name = z.e[i].name;
        if (!smm_starts_with(name, UNPACKED)) continue;
        size_t l = strcspn(name + pl, "/");
        char dir[160];
        if (!l || l >= sizeof dir || name[pl + l] != '/') continue;
        memcpy(dir, name + pl, l);
        dir[l] = 0;
        if (smm_strs_find(out, dir, 0) < 0) smm_strs_add(out, dir);
    }
    smm_zip_close(&z);
    return out->n;
}

int smm_godot_check_zip(const char *zip)
{
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) return -1;
    int rc = smm_gd_check_zip(&z, GODOT_MAX_UNPACKED);
    smm_zip_close(&z);
    if (rc != 0) return -1;
    SmmStrs dirs = {0};
    smm_godot_mod_dirs(zip, &dirs);
    rc = dirs.n ? 0 : -1;
    smm_strs_free(&dirs);
    if (rc != 0) smm_set_error("%s isn't a Godot mod (no mods-unpacked folder in it)", smm_basename(zip));
    return rc;
}

int smm_godot_version(const char *zip, char *out, size_t n)
{
    out[0] = 0;
    SmmZip z;
    if (smm_zip_open_file(&z, zip) != 0) return 0;
    for (int i = 0; i < z.n && !out[0]; i++) {
        if (strcmp(smm_basename(z.e[i].name), "manifest.json") != 0) continue;
        SmmBuf b = {0};
        if (smm_zip_extract_mem(&z, i, &b) == 0) {
            SmmJson *j = smm_json_parse(b.p, b.n);
            smm_copy(out, n, smm_json_str(j, "version_number", ""));
            smm_json_free(j);
        }
        smm_buf_free(&b);
    }
    smm_zip_close(&z);
    return out[0] != 0;
}
