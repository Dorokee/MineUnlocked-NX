// SPDX-License-Identifier: GPL-2.0-or-later
#include "graphics.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

// Vibrant Visuals unlock + Ray Traced clamp for Minecraft 1.26.71 (main NSO
// build id MU_BUILD_ID). IPS32 offsets count Atmosphère's 0x100-byte NSO0
// header; the addresses below are in the decompressed image (offset = VA + 0x100).
//
//   Shared option-lookup stub (vtable +0xe0, and +0x10 retargeted to it)
//     0x62f0434  look up option; for 0x2c1 ("graphics_mode") clamp stored int >2 to 2
//     0x15d04190 vtable +0x10 entry: 0x62f0450 -> 0x62f0434
//   RayTracingHardwareOptions constructor / availability checks
//     0x62f395c  blr x8 -> mov w0, #1;  strb w0, [x19, #25] (deferred-supported flag)
//     0x62f47f0/4, 0x62f4a34/8, 0x62f4854/8, 0x62f4a98/c
//                                         -> mov w0, #1 ; b epilogue (+0x30)
//   Direct-reader fallbacks (also cover an aliased option object)
//     0x62f1a88  isRayTracingActive: cset w8, eq -> mov w8, wzr (never ray traced)
//     0x62f1b58/74/78  getGraphicsMode: return min(stored mode, 2)
//     0x63ee100  Video Settings mode accessor: clamp any value >2 to 2
//     0x445db88  deferred renderer check: b.ne -> b.lo (accept stored >=2 as VV)
//     0x4432cdc  _updateLightingModel calls getGraphicsMode (+0x70)
//     0x4432ce8/ec/f0  cmp w0,#2 ; cset w1,ge ; nop  (mode >=2 -> deferred=1, never RT=2)
static const unsigned char k_patch[] = {
    0x49, 0x50, 0x53, 0x33, 0x32, 0x04, 0x43, 0x2d, 0xdc, 0x00, 0x04, 0x08,
    0x39, 0x40, 0xf9, 0x04, 0x43, 0x2d, 0xe8, 0x00, 0x0c, 0x1f, 0x08, 0x00,
    0x71, 0xe1, 0xb7, 0x9f, 0x1a, 0x1f, 0x20, 0x03, 0xd5, 0x04, 0x45, 0xdc,
    0x88, 0x00, 0x04, 0x03, 0x02, 0x00, 0x54, 0x06, 0x2f, 0x05, 0x34, 0x00,
    0x38, 0xf3, 0x7b, 0xbf, 0xa9, 0xf3, 0x03, 0x01, 0x2a, 0x7b, 0xf2, 0x03,
    0x94, 0x40, 0x01, 0x00, 0xb4, 0x7f, 0x06, 0x0b, 0x71, 0xc1, 0x00, 0x00,
    0x54, 0x08, 0x18, 0x40, 0xb9, 0x1f, 0x09, 0x00, 0x71, 0x69, 0x00, 0x00,
    0x54, 0x48, 0x00, 0x80, 0x52, 0x08, 0x18, 0x00, 0xb9, 0xf3, 0x7b, 0xc1,
    0xa8, 0xc0, 0x03, 0x5f, 0xd6, 0x42, 0xf2, 0x11, 0x97, 0x06, 0x2f, 0x1b,
    0x88, 0x00, 0x04, 0xe8, 0x03, 0x1f, 0x2a, 0x06, 0x2f, 0x1c, 0x58, 0x00,
    0x04, 0x4a, 0x00, 0x80, 0x52, 0x06, 0x2f, 0x1c, 0x74, 0x00, 0x08, 0x1f,
    0x09, 0x00, 0x71, 0x00, 0x31, 0x8a, 0x1a, 0x06, 0x2f, 0x3a, 0x5c, 0x00,
    0x08, 0x20, 0x00, 0x80, 0x52, 0x60, 0x66, 0x00, 0x39, 0x06, 0x2f, 0x48,
    0xf0, 0x00, 0x08, 0x20, 0x00, 0x80, 0x52, 0x0c, 0x00, 0x00, 0x14, 0x06,
    0x2f, 0x49, 0x54, 0x00, 0x08, 0x20, 0x00, 0x80, 0x52, 0x0c, 0x00, 0x00,
    0x14, 0x06, 0x2f, 0x4b, 0x34, 0x00, 0x08, 0x20, 0x00, 0x80, 0x52, 0x0c,
    0x00, 0x00, 0x14, 0x06, 0x2f, 0x4b, 0x98, 0x00, 0x08, 0x20, 0x00, 0x80,
    0x52, 0x0c, 0x00, 0x00, 0x14, 0x06, 0x3e, 0xe2, 0x00, 0x00, 0x18, 0x08,
    0x19, 0x40, 0xb9, 0x49, 0x00, 0x80, 0x52, 0x1f, 0x01, 0x09, 0x6b, 0x00,
    0x31, 0x89, 0x1a, 0xfd, 0x7b, 0xc1, 0xa8, 0xc0, 0x03, 0x5f, 0xd6, 0x15,
    0xd0, 0x42, 0x90, 0x00, 0x08, 0x34, 0x04, 0x2f, 0x06, 0x00, 0x00, 0x00,
    0x00, 0x45, 0x45, 0x4f, 0x46,
};

static const int k_caps[] = {16, 24, 32, 36};
#define CAP_COUNT ((int)(sizeof k_caps / sizeof k_caps[0]))

static const char *const k_files[] = {
    "platform_configuration.switch.json",
    "shadow_configuration.switch.json",
    "render_distance_configuration.switch.json",
};
#define FILE_COUNT ((int)(sizeof k_files / sizeof k_files[0]))

// ---- individual VV option tables ----

static const char *const k_q_raw[] = {"low", "medium", "high", "ultra"};
static const char *const k_q_disp[] = {"Low", "Medium", "High", "Ultra"};
#define Q_COUNT ((int)(sizeof k_q_raw / sizeof k_q_raw[0]))

static const char *const k_e_raw[] = {"off", "low", "medium", "high", "ultra"};
static const char *const k_e_disp[] = {"Off", "Low", "Medium", "High", "Ultra"};
#define E_COUNT ((int)(sizeof k_e_raw / sizeof k_e_raw[0]))

static const char *const k_u_raw[] = {"bilinear", "taau"};
static const char *const k_u_disp[] = {"Bilinear", "TAAU"};
#define U_COUNT ((int)(sizeof k_u_raw / sizeof k_u_raw[0]))

static const char *const k_res_raw[] = {"360p", "480p", "540p", "720p", "1080p", "1440p", "2160p"};
static const char *const k_res_disp[] = {"360p", "480p", "540p", "720p", "1080p", "1440p", "2160p"};
#define RES_COUNT ((int)(sizeof k_res_raw / sizeof k_res_raw[0]))

static const char *const k_bool_disp[] = {"Off", "On"};
#define BOOL_COUNT 2

static int clamp_index(int idx, int count) {
    if (idx < 0) return 0;
    if (idx >= count) return count - 1;
    return idx;
}

static const char *q_raw(int i) { return k_q_raw[clamp_index(i, Q_COUNT)]; }
static const char *e_raw(int i) { return k_e_raw[clamp_index(i, E_COUNT)]; }
static const char *u_raw(int i) { return k_u_raw[clamp_index(i, U_COUNT)]; }
static const char *res_raw(int i) { return k_res_raw[clamp_index(i, RES_COUNT)]; }

int gfx_setting_value_count(int id) {
    switch (id) {
        case MU_SET_BLOOM:
        case MU_SET_LIGHTING_MIXED_RES: return BOOL_COUNT;
        case MU_SET_CLOUDS:
        case MU_SET_BLOCK_LIGHTS:
        case MU_SET_SHADOWS: return Q_COUNT;
        case MU_SET_REFLECTIONS:
        case MU_SET_VOLUMETRIC_FOG: return E_COUNT;
        case MU_SET_UPSCALING: return U_COUNT;
        case MU_SET_RES_HANDHELD:
        case MU_SET_RES_DOCKED: return RES_COUNT;
        default: return 0;
    }
}

const char *gfx_setting_value_name(int id, int idx) {
    int n = gfx_setting_value_count(id);
    if (n == 0) return "";
    idx = clamp_index(idx, n);
    switch (id) {
        case MU_SET_BLOOM:
        case MU_SET_LIGHTING_MIXED_RES: return k_bool_disp[idx];
        case MU_SET_CLOUDS:
        case MU_SET_BLOCK_LIGHTS:
        case MU_SET_SHADOWS: return k_q_disp[idx];
        case MU_SET_REFLECTIONS:
        case MU_SET_VOLUMETRIC_FOG: return k_e_disp[idx];
        case MU_SET_UPSCALING: return k_u_disp[idx];
        default: return k_res_disp[idx];
    }
}

int gfx_setting_get(const gfx_settings *s, int id) {
    switch (id) {
        case MU_SET_BLOOM: return s->bloom;
        case MU_SET_CLOUDS: return s->clouds;
        case MU_SET_BLOCK_LIGHTS: return s->block_lights;
        case MU_SET_REFLECTIONS: return s->reflections;
        case MU_SET_SHADOWS: return s->shadows;
        case MU_SET_VOLUMETRIC_FOG: return s->volumetric_fog;
        case MU_SET_UPSCALING: return s->upscaling;
        case MU_SET_RES_HANDHELD: return s->res_handheld;
        case MU_SET_RES_DOCKED: return s->res_docked;
        case MU_SET_LIGHTING_MIXED_RES: return s->lighting_mixed_res;
        default: return 0;
    }
}

void gfx_setting_set(gfx_settings *s, int id, int idx) {
    int n = gfx_setting_value_count(id);
    if (n == 0) return;
    idx = clamp_index(idx, n);
    switch (id) {
        case MU_SET_BLOOM: s->bloom = idx; break;
        case MU_SET_CLOUDS: s->clouds = idx; break;
        case MU_SET_BLOCK_LIGHTS: s->block_lights = idx; break;
        case MU_SET_REFLECTIONS: s->reflections = idx; break;
        case MU_SET_SHADOWS: s->shadows = idx; break;
        case MU_SET_VOLUMETRIC_FOG: s->volumetric_fog = idx; break;
        case MU_SET_UPSCALING: s->upscaling = idx; break;
        case MU_SET_RES_HANDHELD: s->res_handheld = idx; break;
        case MU_SET_RES_DOCKED: s->res_docked = idx; break;
        case MU_SET_LIGHTING_MIXED_RES: s->lighting_mixed_res = idx; break;
        default: break;
    }
}

const char *gfx_file_name(int i) {
    return i >= 0 && i < FILE_COUNT ? k_files[i] : NULL;
}

const unsigned char *gfx_patch_bytes(size_t *len) {
    *len = sizeof k_patch;
    return k_patch;
}

int gfx_cap_count(void) { return CAP_COUNT; }
int gfx_cap_at(int i) { return i >= 0 && i < CAP_COUNT ? k_caps[i] : k_caps[0]; }

int gfx_levels_for_cap(int cap, int *out, int max_out) {
    static const int l16[] = {8, 10, 12, 14, 16};
    static const int l24[] = {8, 12, 16, 20, 24};
    static const int l32[] = {8, 12, 16, 20, 26, 32};
    static const int l36[] = {8, 12, 16, 22, 28, 36};
    const int *src = l32;
    int n = 6;
    switch (cap) {
        case 16: src = l16; n = 5; break;
        case 24: src = l24; n = 5; break;
        case 32: src = l32; n = 6; break;
        case 36: src = l36; n = 6; break;
        default: src = l32; n = 6; break;
    }
    if (n > max_out) n = max_out;
    for (int i = 0; i < n; i++) out[i] = src[i];
    return n;
}

// ---- files ----

static char *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = n >= 0 ? (char *)malloc((size_t)n + 1) : NULL;
    if (b) {
        *len = fread(b, 1, (size_t)n, f);
        b[*len] = '\0';
    }
    fclose(f);
    return b;
}

// 1 = the file holds exactly `buf`, 0 = differs, -1 = missing
static int same_as(const char *path, const void *buf, size_t len) {
    size_t rl = 0;
    char *rb = read_all(path, &rl);
    if (!rb) return -1;
    int same = rl == len && memcmp(rb, buf, len) == 0;
    free(rb);
    return same;
}

static int write_all(const char *path, const void *buf, size_t len) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(buf, 1, len, f) == len;
    if (fclose(f) != 0) ok = 0;
    return ok && same_as(path, buf, len) == 1;
}

static void mkdirs(const char *path) {
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s", path);
    char *p = strchr(tmp, ':');
    p = p ? p + 2 : tmp + 1;
    for (; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0777);
            *p = '/';
        }
    }
    mkdir(tmp, 0777);
}

// Removes `dir` and its empty parents up to (not including) `stop`.
static void rmdirs(const char *dir, const char *stop) {
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s", dir);
    while (strlen(tmp) > strlen(stop) && rmdir(tmp) == 0) {
        char *slash = strrchr(tmp, '/');
        if (!slash) break;
        *slash = '\0';
    }
}

static void file_path(int i, char *out, size_t cap) {
    snprintf(out, cap, "%s/%s", MU_TUNING_DIR, k_files[i]);
}

// ---- the three LayeredFS files ----

// Shadow quality tables used for the four blocks in shadow_configuration.
// Low/medium/high mirror the old Fast/Balanced/Quality numbers, but now the
// quality string in platform_configuration picks the matching block.
typedef struct {
    int resolution;
    int update_every;
    int radius;
    int chunks;
    int cloud_shadows;
} shadow_level_def;

static const shadow_level_def k_shadow_levels[Q_COUNT] = {
    {1024, 2, 96, 4, 0},
    {1024, 2, 144, 6, 1},
    {2048, 1, 192, 8, 1},
    {2048, 1, 256, 8, 1},
};

static int lods(char *out, size_t cap, const gfx_settings *s, int res_idx) {
    return snprintf(out, cap,
                    "{\"bloom\": %s, \"clouds\": \"%s\", \"default_deferred_distance\": %d, "
                    "\"block_lights\": \"%s\", \"reflections\": \"%s\", \"shadows\": \"%s\", "
                    "\"upscaling_mode\": \"%s\", \"target_resolution\": \"%s\", "
                    "\"volumetric_fog\": \"%s\", \"lighting_mixed_res_enabled\": %s}",
                    s->bloom ? "true" : "false", q_raw(s->clouds), s->default_distance,
                    q_raw(s->block_lights), e_raw(s->reflections), q_raw(s->shadows),
                    u_raw(s->upscaling), res_raw(res_idx), e_raw(s->volumetric_fog),
                    s->lighting_mixed_res ? "true" : "false");
}

static int render_platform(const gfx_settings *s, char *out, size_t cap) {
    char hh[800], dk[800];
    lods(hh, sizeof hh, s, s->res_handheld);
    lods(dk, sizeof dk, s, s->res_docked);
    return snprintf(out, cap,
                    "{\n"
                    "  \"switch\": {\n"
                    "    \"tiers\": {\n"
                    "      \"handheld\": [\n"
                    "        {\"name\": \"Performance\", \"lods\": %s},\n"
                    "        {\"name\": \"Quality\", \"lods\": %s}\n"
                    "      ],\n"
                    "      \"docked\": [\n"
                    "        {\"name\": \"Performance\", \"lods\": %s},\n"
                    "        {\"name\": \"Quality\", \"lods\": %s}\n"
                    "      ]\n"
                    "    },\n"
                    "    \"block_light_config\": {\"file\": \"block_light_configuration.switch.json\"},\n"
                    "    \"reflection_config\": {\"file\": \"reflection_configuration.switch.json\"},\n"
                    "    \"render_distance_config\": {\"file\": \"render_distance_configuration.switch.json\"},\n"
                    "    \"shadow_config\": {\"file\": \"shadow_configuration.switch.json\"},\n"
                    "    \"volumetric_fog_config\": {\"file\": \"volumetric_fog_configuration.switch.json\"}\n"
                    "  }\n"
                    "}\n",
                    hh, hh, dk, dk);
}

// Schema follows Minecraft 1.26.71: shadow_range_near, max_shadow_frustum_radius,
// max_shadow_chunk_render_distance.
static int render_shadows(const gfx_settings *s, char *out, size_t cap) {
    static const char *const levels[] = {"low", "medium", "high", "ultra"};
    char level[1600];
    size_t used = 0;
    for (int i = 0; i < Q_COUNT; i++) {
        const shadow_level_def *d = &k_shadow_levels[i];
        int n = snprintf(level, sizeof level,
                         "{\n"
                         "    \"cascades\": [[{\"bias\": 0.000275, \"has_dynamic_geometry\": true, "
                         "\"has_static_geometry\": true, \"light_quantization_steps\": 1800, \"pcf_width\": 2, "
                         "\"range\": 1, \"resolution\": %d, \"slope_bias\": 0.00001, \"update_frequency\": %d, "
                         "\"update_offset\": 0}]],\n"
                         "    \"normal_offset_strength\": 0.065,\n"
                         "    \"shadow_range_near\": 0.025,\n"
                         "    \"max_shadow_frustum_radius\": %d.0,\n"
                         "    \"max_shadow_chunk_render_distance\": %d,\n"
                         "    \"cloud_shadow_contribution\": 0.4,\n"
                         "    \"cloud_shadow_pcf_width\": 1.0,\n"
                         "    \"cloud_shadow_quantization_steps\": 7200,\n"
                         "    \"sun_shadows\": true,\n"
                         "    \"moon_shadows\": true,\n"
                         "    \"cloud_shadows\": %s\n"
                         "  }",
                         d->resolution, d->update_every, d->radius, d->chunks,
                         d->cloud_shadows ? "true" : "false");
        if (n < 0 || (size_t)n >= sizeof level) return -1;
        int w = snprintf(out + used, cap - used, "%s  \"%s\": %s%s", i ? "" : "{\n", levels[i], level,
                         i < Q_COUNT - 1 ? ",\n" : "\n}\n");
        if (w < 0 || (size_t)w >= cap - used) return -1;
        used += (size_t)w;
    }
    (void)s;
    return (int)used;
}

static int render_distance(const gfx_settings *s, char *out, size_t cap) {
    int levels[8];
    int n = gfx_levels_for_cap(s->cap, levels, 8);
    char list[96] = "";
    size_t used = 0;
    for (int i = 0; i < n; i++)
        used += (size_t)snprintf(list + used, sizeof list - used, "%s%d", i ? ", " : "", levels[i]);
    return snprintf(out, cap,
                    "{\n  \"deferred_render_distance_configuration\": {\n    \"render_distance_levels\": [%s]\n  }\n}\n",
                    list);
}

int gfx_render_file(const gfx_settings *s, int i, char *out, size_t cap) {
    int n = i == 0 ? render_platform(s, out, cap)
            : i == 1 ? render_shadows(s, out, cap)
            : i == 2 ? render_distance(s, out, cap)
                     : -1;
    return n < 0 || (size_t)n >= cap ? -1 : n;
}

// ---- recognition of files written by older Mine Unlocked versions ----

typedef struct {
    const char *name;
    const char *res_handheld;
    const char *res_docked;
    int bloom;
    const char *clouds;
    const char *reflections;
    const char *fog;
    int shadow_resolution;
    int shadow_every;
    int shadow_radius;
    int shadow_chunks;
    int cloud_shadows;
} legacy_profile_def;

static const legacy_profile_def k_legacy_profiles[] = {
    {"Fast", "480p", "540p", 0, "low", "off", "off", 1024, 2, 96, 4, 0},
    {"Balanced", "540p", "720p", 1, "low", "off", "off", 1024, 2, 144, 6, 1},
    {"Quality", "720p", "720p", 1, "medium", "low", "low", 2048, 1, 192, 8, 1},
};
#define LEGACY_PROFILE_COUNT ((int)(sizeof k_legacy_profiles / sizeof k_legacy_profiles[0]))

static int legacy_lods(char *out, size_t cap, const legacy_profile_def *d, int default_distance,
                       const char *res, int mixed_res) {
    return snprintf(out, cap,
                    "{\"bloom\": %s, \"clouds\": \"%s\", \"default_deferred_distance\": %d, "
                    "\"block_lights\": \"low\", \"reflections\": \"%s\", \"shadows\": \"low\", "
                    "\"upscaling_mode\": \"bilinear\", \"target_resolution\": \"%s\", "
                    "\"volumetric_fog\": \"%s\", \"lighting_mixed_res_enabled\": %s}",
                    d->bloom ? "true" : "false", d->clouds, default_distance, d->reflections, res, d->fog,
                    mixed_res ? "true" : "false");
}

static int legacy_platform(const legacy_profile_def *d, int default_distance, char *out, size_t cap) {
    char hh[600], dk[600];
    legacy_lods(hh, sizeof hh, d, default_distance, d->res_handheld, 1);
    legacy_lods(dk, sizeof dk, d, default_distance, d->res_docked, 0);
    return snprintf(out, cap,
                    "{\n"
                    "  \"switch\": {\n"
                    "    \"tiers\": {\n"
                    "      \"handheld\": [\n"
                    "        {\"name\": \"Performance\", \"lods\": %s},\n"
                    "        {\"name\": \"Quality\", \"lods\": %s}\n"
                    "      ],\n"
                    "      \"docked\": [\n"
                    "        {\"name\": \"Performance\", \"lods\": %s},\n"
                    "        {\"name\": \"Quality\", \"lods\": %s}\n"
                    "      ]\n"
                    "    },\n"
                    "    \"block_light_config\": {\"file\": \"block_light_configuration.switch.json\"},\n"
                    "    \"reflection_config\": {\"file\": \"reflection_configuration.switch.json\"},\n"
                    "    \"render_distance_config\": {\"file\": \"render_distance_configuration.switch.json\"},\n"
                    "    \"shadow_config\": {\"file\": \"shadow_configuration.switch.json\"},\n"
                    "    \"volumetric_fog_config\": {\"file\": \"volumetric_fog_configuration.switch.json\"}\n"
                    "  }\n"
                    "}\n",
                    hh, hh, dk, dk);
}

static int legacy_shadows(const legacy_profile_def *d, char *out, size_t cap) {
    static const char *const levels[] = {"low", "medium", "high", "ultra"};
    char level[1200];
    int n = snprintf(level, sizeof level,
                     "{\n"
                     "    \"cascades\": [[{\"bias\": 0.000275, \"has_dynamic_geometry\": true, "
                     "\"has_static_geometry\": true, \"light_quantization_steps\": 1800, \"pcf_width\": 2, "
                     "\"range\": 1, \"resolution\": %d, \"slope_bias\": 0.00001, \"update_frequency\": %d, "
                     "\"update_offset\": 0}]],\n"
                     "    \"normal_offset_strength\": 0.065,\n"
                     "    \"shadow_range_near\": 0.025,\n"
                     "    \"max_shadow_frustum_radius\": %d.0,\n"
                     "    \"max_shadow_chunk_render_distance\": %d,\n"
                     "    \"cloud_shadow_contribution\": 0.4,\n"
                     "    \"cloud_shadow_pcf_width\": 1.0,\n"
                     "    \"cloud_shadow_quantization_steps\": 7200,\n"
                     "    \"sun_shadows\": true,\n"
                     "    \"moon_shadows\": true,\n"
                     "    \"cloud_shadows\": %s\n"
                     "  }",
                     d->shadow_resolution, d->shadow_every, d->shadow_radius, d->shadow_chunks,
                     d->cloud_shadows ? "true" : "false");
    if (n < 0 || (size_t)n >= sizeof level) return -1;
    size_t used = 0;
    for (int i = 0; i < 4; i++) {
        int w = snprintf(out + used, cap - used, "%s  \"%s\": %s%s", i ? "" : "{\n", levels[i], level,
                         i < 3 ? ",\n" : "\n}\n");
        if (w < 0 || (size_t)w >= cap - used) return -1;
        used += (size_t)w;
    }
    return (int)used;
}

static int legacy_render_file(const legacy_profile_def *d, int cap, int default_distance, int file_idx,
                              char *out, size_t out_cap) {
    if (file_idx == 0) return legacy_platform(d, default_distance, out, out_cap);
    if (file_idx == 1) return legacy_shadows(d, out, out_cap);
    if (file_idx == 2) {
        gfx_settings s;
        gfx_settings_defaults(&s);
        s.cap = cap;
        s.default_distance = default_distance;
        return render_distance(&s, out, out_cap);
    }
    return -1;
}

static int is_our_output(int file_idx, const char *buf, size_t len, const gfx_settings *s) {
    static char tmp[16384];
    int rn = gfx_render_file(s, file_idx, tmp, sizeof tmp);
    if (rn > 0 && (size_t)rn == len && memcmp(tmp, buf, len) == 0) return 1;

    for (int p = 0; p < LEGACY_PROFILE_COUNT; p++) {
        for (int c = 0; c < CAP_COUNT; c++) {
            int levels[8];
            int n = gfx_levels_for_cap(k_caps[c], levels, 8);
            for (int d = 0; d < n; d++) {
                rn = legacy_render_file(&k_legacy_profiles[p], k_caps[c], levels[d], file_idx, tmp, sizeof tmp);
                if (rn > 0 && (size_t)rn == len && memcmp(tmp, buf, len) == 0) return 1;
            }
        }
    }
    return 0;
}

// ---- settings ----

static int parse_choice(const char *v, const char *const *names, int n, int def) {
    for (int i = 0; i < n; i++)
        if (strcasecmp(v, names[i]) == 0) return i;
    return def;
}

static int valid_cap(int cap) {
    for (int i = 0; i < CAP_COUNT; i++)
        if (k_caps[i] == cap) return cap;
    return 32;
}

static int snap_default(int cap, int want) {
    int levels[8];
    int n = gfx_levels_for_cap(cap, levels, 8);
    int best = levels[0];
    int best_diff = abs(levels[0] - want);
    for (int i = 1; i < n; i++) {
        int diff = abs(levels[i] - want);
        if (diff <= best_diff) {
            best = levels[i];
            best_diff = diff;
        }
    }
    if (want >= levels[n - 1]) best = levels[n - 1];
    return best;
}

void gfx_settings_defaults(gfx_settings *s) {
    s->vv = 0;
    s->cap = 32;
    s->default_distance = 16;
    s->bloom = 1;
    s->clouds = 0;
    s->block_lights = 0;
    s->reflections = 0;
    s->shadows = 1;
    s->volumetric_fog = 0;
    s->upscaling = 0;
    s->res_handheld = 2;  // 540p
    s->res_docked = 3;    // 720p
    s->lighting_mixed_res = 1;
}

// Old config.ini had profile=Fast/Balanced/Quality. Map each old profile to
// the matching individual values so existing performance stays the same.
static void apply_legacy_profile(gfx_settings *s, const char *v) {
    if (!strncasecmp(v, "Fast", 4)) {
        s->bloom = 0;
        s->clouds = 0;
        s->block_lights = 0;
        s->reflections = 0;
        s->shadows = 0;
        s->volumetric_fog = 0;
        s->upscaling = 0;
        s->res_handheld = 1;  // 480p
        s->res_docked = 2;    // 540p
        s->lighting_mixed_res = 1;
    } else if (!strncasecmp(v, "Quality", 7)) {
        s->bloom = 1;
        s->clouds = 1;
        s->block_lights = 0;
        s->reflections = 1;
        s->shadows = 2;
        s->volumetric_fog = 1;
        s->upscaling = 0;
        s->res_handheld = 3;  // 720p
        s->res_docked = 3;    // 720p
        s->lighting_mixed_res = 1;
    } else {
        s->bloom = 1;
        s->clouds = 0;
        s->block_lights = 0;
        s->reflections = 0;
        s->shadows = 1;
        s->volumetric_fog = 0;
        s->upscaling = 0;
        s->res_handheld = 2;  // 540p
        s->res_docked = 3;    // 720p
        s->lighting_mixed_res = 1;
    }
}

// Returns 1 if an old profile= file was upgraded in memory.
static int read_settings(gfx_settings *s) {
    gfx_settings_defaults(s);
    size_t len = 0;
    char *b = read_all(MU_CONFIG_PATH, &len);
    if (!b) return 0;
    int legacy_profile = 0;
    int saw_granular = 0;
    char *line = b;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char *e = line + strlen(line);
        while (e > line && (e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = '\0';
        if (!strncmp(line, "vv=", 3)) {
            s->vv = atoi(line + 3) != 0;
        } else if (!strncmp(line, "profile=", 8)) {
            if (!saw_granular) {
                apply_legacy_profile(s, line + 8);
                legacy_profile = 1;
            }
        } else if (!strncmp(line, "cap=", 4)) {
            s->cap = valid_cap(atoi(line + 4));
        } else if (!strncmp(line, "default_distance=", 17)) {
            s->default_distance = atoi(line + 17);
        } else if (!strncmp(line, "bloom=", 6)) {
            s->bloom = atoi(line + 6) != 0;
            saw_granular = 1;
        } else if (!strncmp(line, "clouds=", 7)) {
            s->clouds = parse_choice(line + 7, k_q_raw, Q_COUNT, s->clouds);
            saw_granular = 1;
        } else if (!strncmp(line, "block_lights=", 13)) {
            s->block_lights = parse_choice(line + 13, k_q_raw, Q_COUNT, s->block_lights);
            saw_granular = 1;
        } else if (!strncmp(line, "reflections=", 12)) {
            s->reflections = parse_choice(line + 12, k_e_raw, E_COUNT, s->reflections);
            saw_granular = 1;
        } else if (!strncmp(line, "shadows=", 8)) {
            s->shadows = parse_choice(line + 8, k_q_raw, Q_COUNT, s->shadows);
            saw_granular = 1;
        } else if (!strncmp(line, "volumetric_fog=", 15)) {
            s->volumetric_fog = parse_choice(line + 15, k_e_raw, E_COUNT, s->volumetric_fog);
            saw_granular = 1;
        } else if (!strncmp(line, "upscaling_mode=", 15)) {
            s->upscaling = parse_choice(line + 15, k_u_raw, U_COUNT, s->upscaling);
            saw_granular = 1;
        } else if (!strncmp(line, "resolution_handheld=", 20)) {
            s->res_handheld = parse_choice(line + 20, k_res_raw, RES_COUNT, s->res_handheld);
            saw_granular = 1;
        } else if (!strncmp(line, "resolution_docked=", 18)) {
            s->res_docked = parse_choice(line + 18, k_res_raw, RES_COUNT, s->res_docked);
            saw_granular = 1;
        } else if (!strncmp(line, "lighting_mixed_res=", 19)) {
            s->lighting_mixed_res = atoi(line + 19) != 0;
            saw_granular = 1;
        }
        line = nl ? nl + 1 : NULL;
    }
    free(b);
    s->default_distance = snap_default(s->cap, s->default_distance);
    return legacy_profile && !saw_granular;
}

static int save_settings(const gfx_settings *s) {
    char buf[512];
    int n = snprintf(buf, sizeof buf,
                     "[mine-unlocked]\n"
                     "vv=%d\n"
                     "cap=%d\n"
                     "default_distance=%d\n"
                     "bloom=%d\n"
                     "clouds=%s\n"
                     "block_lights=%s\n"
                     "reflections=%s\n"
                     "shadows=%s\n"
                     "volumetric_fog=%s\n"
                     "upscaling_mode=%s\n"
                     "resolution_handheld=%s\n"
                     "resolution_docked=%s\n"
                     "lighting_mixed_res=%d\n",
                     s->vv ? 1 : 0, s->cap, s->default_distance, s->bloom ? 1 : 0,
                     q_raw(s->clouds), q_raw(s->block_lights), e_raw(s->reflections), q_raw(s->shadows),
                     e_raw(s->volumetric_fog), u_raw(s->upscaling), res_raw(s->res_handheld),
                     res_raw(s->res_docked), s->lighting_mixed_res ? 1 : 0);
    if (n < 0 || (size_t)n >= sizeof buf) return 0;
    mkdirs(MU_CONFIG_DIR);
    return write_all(MU_CONFIG_PATH, buf, (size_t)n);
}

static int write_patch(char *msg, size_t cap) {
    mkdirs(MU_PATCH_DIR);
    if (!write_all(MU_PATCH_PATH, k_patch, sizeof k_patch)) {
        snprintf(msg, cap, "Could not write the patch (%s).", strerror(errno));
        return 0;
    }
    return 1;
}

static int write_profile(const gfx_settings *s, char *msg, size_t cap) {
    static char buf[16384];
    char path[256];
    mkdirs(MU_TUNING_DIR);
    for (int i = 0; i < FILE_COUNT; i++) {
        int n = gfx_render_file(s, i, buf, sizeof buf);
        file_path(i, path, sizeof path);
        if (n < 0 || !write_all(path, buf, (size_t)n)) {
            snprintf(msg, cap, "Could not write %s.", k_files[i]);
            return 0;
        }
    }
    return 1;
}

static void remove_profile(const gfx_settings *s) {
    char path[256];
    for (int i = 0; i < FILE_COUNT; i++) {
        file_path(i, path, sizeof path);
        size_t len = 0;
        char *b = read_all(path, &len);
        if (b) {
            if (is_our_output(i, b, len, s)) unlink(path);
            free(b);
        }
    }
    rmdirs(MU_TUNING_DIR, MU_TITLE_DIR);
    rmdir(MU_TITLE_DIR);  // only when empty: other mods for Minecraft stay
}

static int installed_tuning(const gfx_settings *s) {
    static char want[16384];
    char path[256];
    int present = 0, all = 1;
    for (int i = 0; i < FILE_COUNT; i++) {
        struct stat st;
        file_path(i, path, sizeof path);
        if (stat(path, &st) == 0) present++;
        int n = gfx_render_file(s, i, want, sizeof want);
        if (n < 0 || same_as(path, want, (size_t)n) != 1) all = 0;
    }
    if (present == 0) return 0;
    return all ? 1 : -1;
}

void gfx_query(gfx_state *st) {
    int migrated = read_settings(&st->chosen);
    int same = same_as(MU_PATCH_PATH, k_patch, sizeof k_patch);
    st->patch = same == 1 ? 1 : same == 0 ? -1 : 0;
    st->tuning = installed_tuning(&st->chosen);
    if (migrated && st->chosen.vv && st->patch == 1) {
        // Upgrade old profile-based install to the new individual format.
        char msg[128];
        if (write_profile(&st->chosen, msg, sizeof msg)) {
            if (save_settings(&st->chosen)) st->tuning = installed_tuning(&st->chosen);
        }
    }
}

// ---- actions ----

int gfx_set_vv(int on, gfx_settings *s, char *msg, size_t cap) {
    if (on) {
        s->vv = 1;
        if (!write_patch(msg, cap)) return 0;
        if (!write_profile(s, msg, cap)) return 0;
        if (!save_settings(s)) {
            snprintf(msg, cap, "Could not save %s.", MU_CONFIG_PATH);
            return 0;
        }
        snprintf(msg, cap, "Vibrant Visuals on (%d chunks). Restart Minecraft to apply.",
                 s->default_distance);
        return 1;
    }
    s->vv = 0;
    unlink(MU_PATCH_PATH);
    rmdir(MU_PATCH_DIR);
    remove_profile(s);
    if (!save_settings(s)) {
        snprintf(msg, cap, "Could not save %s.", MU_CONFIG_PATH);
        return 0;
    }
    snprintf(msg, cap, "Vibrant Visuals off. Restart Minecraft to apply.");
    return 1;
}

int gfx_update_settings(gfx_settings *s, char *msg, size_t cap) {
    s->default_distance = snap_default(s->cap, s->default_distance);
    if (!save_settings(s)) {
        snprintf(msg, cap, "Could not save %s.", MU_CONFIG_PATH);
        return 0;
    }
    if (!s->vv) {
        snprintf(msg, cap, "Saved. Used when Vibrant Visuals is on.");
        return 1;
    }
    if (!write_patch(msg, cap)) return 0;
    if (!write_profile(s, msg, cap)) return 0;
    snprintf(msg, cap, "Saved: %d chunks, %s clouds, %s reflections, %s shadows. Restart Minecraft to apply.",
             s->default_distance, q_raw(s->clouds), e_raw(s->reflections), q_raw(s->shadows));
    return 1;
}
