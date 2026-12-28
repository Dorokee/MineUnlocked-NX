// SPDX-License-Identifier: GPL-2.0-or-later
// Mine Unlocked by RT Forge: Vibrant Visuals controls for Minecraft Bedrock
// 1.26.71 on Switch 1.
#ifndef MU_GRAPHICS_H
#define MU_GRAPHICS_H

#include <stddef.h>

#define MU_GAME_VERSION "1.26.71"
#define MU_BUILD_ID "E8A43FBBD4339FB0BB246D8B1D3A583E1114D83A"

// Separate paths from BetterBedrock NX: our own patch folder, our own config
// folder, and our own NRO. The LayeredFS target path is fixed by Minecraft.
#define MU_PATCH_DIR "sdmc:/atmosphere/exefs_patches/mine-unlocked-vv"
#define MU_PATCH_PATH MU_PATCH_DIR "/" MU_BUILD_ID ".ips"
#define MU_TITLE_DIR "sdmc:/atmosphere/contents/0100D71004694000"
#define MU_TUNING_DIR MU_TITLE_DIR "/romfs/renderer/platform_config/switch"
#define MU_CONFIG_DIR "sdmc:/config/mine-unlocked"
#define MU_CONFIG_PATH MU_CONFIG_DIR "/config.ini"

typedef struct {
    int vv;                   // 1 = enabled (patch + LayeredFS files), 0 = disabled
    int cap;                  // maximum render distance, chunks
    int default_distance;     // default deferred render distance, chunks
    int bloom;                // 0/1
    int clouds;               // 0 low, 1 medium, 2 high, 3 ultra
    int block_lights;         // 0 low, 1 medium, 2 high, 3 ultra
    int reflections;          // 0 off, 1 low, 2 medium, 3 high, 4 ultra
    int shadows;              // 0 low, 1 medium, 2 high, 3 ultra
    int volumetric_fog;       // 0 off, 1 low, 2 medium, 3 high, 4 ultra
    int upscaling;            // 0 bilinear, 1 taau
    int res_handheld;         // resolution enum index
    int res_docked;           // resolution enum index
    int lighting_mixed_res;   // 0/1
} gfx_settings;

typedef struct {
    int patch;                // 1 = our patch installed, 0 = none, -1 = different file
    int tuning;               // 1 = our files match settings, 0 = none, -1 = partial/other
    gfx_settings chosen;      // saved settings
} gfx_state;

// Individual Vibrant Visuals option values exposed to the UI.
enum {
    MU_SET_BLOOM,
    MU_SET_CLOUDS,
    MU_SET_BLOCK_LIGHTS,
    MU_SET_REFLECTIONS,
    MU_SET_SHADOWS,
    MU_SET_VOLUMETRIC_FOG,
    MU_SET_UPSCALING,
    MU_SET_RES_HANDHELD,
    MU_SET_RES_DOCKED,
    MU_SET_LIGHTING_MIXED_RES,
    MU_SET_COUNT
};

int gfx_setting_value_count(int id);
const char *gfx_setting_value_name(int id, int idx);  // display name
int gfx_setting_get(const gfx_settings *s, int id);
void gfx_setting_set(gfx_settings *s, int id, int idx);

int gfx_cap_count(void);
int gfx_cap_at(int i);
int gfx_levels_for_cap(int cap, int *out, int max_out);  // returns count (5 or 6)

void gfx_settings_defaults(gfx_settings *s);
void gfx_query(gfx_state *st);

// Turn Vibrant Visuals + the current settings on or off.
int gfx_set_vv(int on, gfx_settings *s, char *msg, size_t msg_cap);

// Save changed settings, rewriting the LayeredFS files when VV is on.
int gfx_update_settings(gfx_settings *s, char *msg, size_t msg_cap);

// Render one of the three LayeredFS files (0..2). Returns bytes written or -1.
int gfx_render_file(const gfx_settings *s, int i, char *out, size_t cap);
const char *gfx_file_name(int i);

// The IPS32 patch bytes (for tests / verification).
const unsigned char *gfx_patch_bytes(size_t *len);

#endif
