// SPDX-License-Identifier: GPL-2.0-or-later
// Mine Unlocked by RT Forge: standalone NRO UI (SDL2 + libnx).
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>
#include <switch.h>

#include "gfx.h"
#include "graphics.h"

typedef enum { ST_NONE, ST_INFO, ST_OK, ST_ERROR } status_kind;

static const gfx_color BG_TOP = {20, 25, 35, 255}, BG_BOTTOM = {9, 11, 17, 255};
static const gfx_color CARD = {23, 28, 39, 255}, CARD_EDGE = {36, 43, 58, 255};
static const gfx_color FOCUS = {35, 44, 61, 255}, CHIP = {30, 37, 50, 255};
static const gfx_color TEXT = {236, 240, 245, 255}, MUTED = {148, 160, 178, 255}, DIM = {96, 107, 126, 255};
static const gfx_color GREEN = {74, 222, 128, 255}, GREEN_DARK = {21, 128, 61, 255};
static const gfx_color RED = {248, 113, 113, 255}, YELLOW = {250, 204, 21, 255};

#define ROW_COUNT 13
#define VISIBLE_ROWS 7
#define ROW_TOP 104
#define ROW_H 58
#define ROW_GAP 6
#define ROW_STEP (ROW_H + ROW_GAP)
#define LIST_BOTTOM (ROW_TOP + VISIBLE_ROWS * ROW_STEP - ROW_GAP)

static gfx_state g_state;
static status_kind g_status_kind;
static char g_status[256];
static int g_focus;
static int g_scroll;
static SDL_Rect g_hit[ROW_COUNT], g_hit_left[ROW_COUNT], g_hit_right[ROW_COUNT];

static const char *const k_titles[ROW_COUNT] = {
    "Vibrant Visuals", "Render distance cap", "Default render distance", "Bloom",
    "Cloud range", "Block light quality", "Reflections", "Shadow quality",
    "Volumetric fog", "Upscaling mode", "Handheld resolution", "Docked resolution",
    "Mixed-res lighting",
};

static const char *const k_descs[ROW_COUNT] = {
    "Unlocks the Vibrant Visuals renderer and writes the Switch 1 patch.",
    "Highest Render Distance the in-game slider can use (chunks).",
    "Starting VV render distance (chunks), chosen from the cap levels.",
    "Bloom glow around lights. Off is faster.",
    "Cloud render distance: Low / Medium / High / Ultra.",
    "Block light quality. Low and Medium keep point lights off.",
    "Screen-space reflections. Off is fastest.",
    "Shadow quality: Low/Medium use smaller, less frequent shadows.",
    "Volumetric fog light shafts. Off is fastest.",
    "Bilinear is lighter; TAAU is sharper but costs more.",
    "Handheld internal render resolution.",
    "Docked internal render resolution.",
    "Mixed-resolution lighting. On is lighter.",
};

static void set_status(status_kind kind, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_status, sizeof g_status, fmt, ap);
    va_end(ap);
    g_status_kind = kind;
}

static void draw_card(int y, int focused) {
    if (focused) {
        gfx_round(66, y - 3, 1148, ROW_H + 6, 18, GREEN);
        gfx_round(70, y, 1140, ROW_H, 15, FOCUS);
        gfx_round(70, y + 11, 5, ROW_H - 22, 2, GREEN);
    } else {
        gfx_round(70, y, 1140, ROW_H, 15, CARD_EDGE);
        gfx_round(71, y + 1, 1138, ROW_H - 2, 14, CARD);
    }
}

static void draw_arrows(int row, int x, int y, int w, int h, const char *value) {
    gfx_color c = g_focus == row ? GREEN : DIM;
    gfx_triangle(x + 14, y + h / 2, x + 32, y + 12, x + 32, y + h - 12, c);
    gfx_triangle(x + w - 14, y + h / 2, x + w - 32, y + 12, x + w - 32, y + h - 12, c);
    gfx_round_outline(x, y, w, h, 10, 1, CARD_EDGE);
    gfx_text_fit(FONT_M, x + w / 2, y + (h - gfx_text_h(FONT_M)) / 2, w - 80, 2, TEXT, value);
    g_hit_left[row] = (SDL_Rect){x, y, 46, h};
    g_hit_right[row] = (SDL_Rect){x + w - 46, y, 46, h};
}

static void draw_toggle(int row, int x, int y, int on, int h) {
    int w = 112;
    gfx_color bg = on ? GREEN_DARK : CHIP;
    if (g_focus == row) gfx_round(x - 3, y - 3, w + 6, h + 6, h / 2 + 3, GREEN);
    gfx_round(x, y, w, h, h / 2, bg);
    gfx_circle(on ? x + w - 20 : x + 20, y + h / 2, 14, on ? TEXT : MUTED);
    gfx_text_fit(FONT_S, x + (on ? 28 : 62), y + (h - gfx_text_h(FONT_S)) / 2, 38, 2, on ? TEXT : MUTED,
                 on ? "ON" : "OFF");
    g_hit_left[row] = (SDL_Rect){x, y, w, h};
    g_hit_right[row] = (SDL_Rect){x, y, w, h};
}

static void draw(void) {
    gfx_gradient(0, 0, GFX_W, GFX_H, BG_TOP, BG_BOTTOM);

    // Header
    gfx_text(FONT_XL, 70, 22, TEXT, "Mine Unlocked");
    gfx_text(FONT_M, 72 + gfx_text_w(FONT_XL, "Mine Unlocked") + 20, 38, MUTED,
             "by RT Forge  -  Minecraft " MU_GAME_VERSION);

    // Status chip
    const char *chip_text;
    gfx_color chip_fg = MUTED, chip_bg = CHIP;
    if (!g_state.chosen.vv) {
        chip_text = "OFF";
    } else if (g_state.patch == 1 && g_state.tuning == 1) {
        chip_text = "ON - RESTART MINECRAFT";
        chip_fg = GREEN;
        chip_bg = GREEN_DARK;
    } else if (g_state.patch == -1 || g_state.tuning == -1) {
        chip_text = "FILES NEED ATTENTION";
        chip_fg = YELLOW;
    } else {
        chip_text = "ON - NOT APPLIED";
        chip_fg = YELLOW;
    }
    int cw = gfx_text_w(FONT_S, chip_text) + 32;
    gfx_round(GFX_W - 70 - cw, 30, cw, 36, 18, chip_bg);
    gfx_text(FONT_S, GFX_W - 70 - cw + 16, 30 + (36 - gfx_text_h(FONT_S)) / 2, chip_fg, chip_text);

    // Lazy clamp (also keeps variable g_scroll consistent).
    if (g_scroll < 0) g_scroll = 0;
    if (g_scroll > ROW_COUNT - VISIBLE_ROWS) g_scroll = ROW_COUNT - VISIBLE_ROWS;
    if (g_focus < g_scroll) g_scroll = g_focus;
    if (g_focus >= g_scroll + VISIBLE_ROWS) g_scroll = g_focus - VISIBLE_ROWS + 1;

    memset(g_hit, 0, sizeof g_hit);
    memset(g_hit_left, 0, sizeof g_hit_left);
    memset(g_hit_right, 0, sizeof g_hit_right);

    for (int vis = 0; vis < VISIBLE_ROWS; vis++) {
        int i = g_scroll + vis;
        if (i >= ROW_COUNT) break;
        int y = ROW_TOP + vis * ROW_STEP;
        draw_card(y, g_focus == i);
        gfx_text(FONT_M, 104, y + 5, TEXT, k_titles[i]);
        gfx_text_fit(FONT_S, 104, y + 31, 680, 0, MUTED, k_descs[i]);
        g_hit[i] = (SDL_Rect){70, y, 1140, ROW_H};
        int cx = 70 + 1140 - 350;
        if (i == 0) {
            draw_toggle(i, cx + 208, y + 9, g_state.chosen.vv, 40);
        } else {
            char value[40];
            if (i == 1) {
                snprintf(value, sizeof value, "%d chunks", g_state.chosen.cap);
            } else if (i == 2) {
                snprintf(value, sizeof value, "%d chunks", g_state.chosen.default_distance);
            } else {
                int id = i - 3;
                snprintf(value, sizeof value, "%s",
                         gfx_setting_value_name(id, gfx_setting_get(&g_state.chosen, id)));
            }
            draw_arrows(i, cx, y + 9, 320, 40, value);
        }
    }

    // Scroll bar
    int track_h = LIST_BOTTOM - ROW_TOP;
    gfx_round(1222, ROW_TOP, 6, track_h, 3, CARD);
    int thumb_h = track_h * VISIBLE_ROWS / ROW_COUNT;
    int max_scroll = ROW_COUNT - VISIBLE_ROWS;
    int thumb_y = ROW_TOP + (max_scroll > 0 ? (track_h - thumb_h) * g_scroll / max_scroll : 0);
    gfx_round(1222, thumb_y, 6, thumb_h, 3, MUTED);

    // Footer status and hints
    gfx_color sc = g_status_kind == ST_OK ? GREEN : g_status_kind == ST_ERROR ? RED : g_status_kind == ST_INFO ? TEXT : MUTED;
    if (g_state.chosen.vv && g_state.patch != 1)
        gfx_text_fit(FONT_S, 70, 562, 1140, 0, YELLOW,
                     "Patch not installed where expected. Toggle VV off and on to rewrite it.");
    else if (!g_state.chosen.vv && (g_state.patch != 0 || g_state.tuning != 0))
        gfx_text_fit(FONT_S, 70, 562, 1140, 0, YELLOW,
                     "Leftover patch/profile files found. Toggle VV on and off to clean our files.");
    else
        gfx_text_fit(FONT_M, 70, 558, 1140, 0, sc, g_status[0] ? g_status : "Ready.");

    gfx_round(70, 600, 1140, 82, 16, CARD_EDGE);
    gfx_round(71, 601, 1138, 80, 15, CARD);
    gfx_text(FONT_S, 94, 612, MUTED,
             "D-Pad Up/Down: select / scroll    Left/Right: change value    A: toggle / next    +: exit");
    gfx_text(FONT_S, 94, 642, DIM,
             "Everything is saved on the SD card. Start Minecraft again after changing these settings.");
    gfx_present();
}

static void refresh(void) {
    gfx_query(&g_state);
}

static void apply_settings(void) {
    char msg[220];
    int ok = gfx_update_settings(&g_state.chosen, msg, sizeof msg);
    set_status(ok ? ST_OK : ST_ERROR, "%s", msg);
    refresh();
}

static void toggle_vv(int dir) {
    char msg[200];
    int want = dir < 0 ? 0 : dir > 0 ? 1 : !g_state.chosen.vv;
    int ok = gfx_set_vv(want, &g_state.chosen, msg, sizeof msg);
    set_status(ok ? ST_OK : ST_ERROR, "%s", msg);
    refresh();
}

static void cycle_cap(int dir) {
    if (!dir) dir = 1;
    int n = gfx_cap_count(), idx = 0;
    for (int i = 0; i < n; i++)
        if (gfx_cap_at(i) == g_state.chosen.cap) idx = i;
    idx = (idx + dir + n) % n;
    g_state.chosen.cap = gfx_cap_at(idx);
    int levels[8], count = gfx_levels_for_cap(g_state.chosen.cap, levels, 8);
    int best = levels[0], diff = abs(levels[0] - g_state.chosen.default_distance);
    for (int i = 1; i < count; i++) {
        int d = abs(levels[i] - g_state.chosen.default_distance);
        if (d < diff) {
            best = levels[i];
            diff = d;
        }
    }
    g_state.chosen.default_distance = best;
    apply_settings();
}

static void cycle_default(int dir) {
    if (!dir) dir = 1;
    int levels[8], count = gfx_levels_for_cap(g_state.chosen.cap, levels, 8);
    int idx = 0;
    for (int i = 0; i < count; i++)
        if (levels[i] == g_state.chosen.default_distance) idx = i;
    idx = (idx + dir + count) % count;
    g_state.chosen.default_distance = levels[idx];
    apply_settings();
}

static void cycle_setting(int row, int dir) {
    int id = row - 3;
    int n = gfx_setting_value_count(id);
    if (n <= 0) return;
    if (!dir) dir = 1;
    int idx = gfx_setting_get(&g_state.chosen, id);
    idx = (idx + dir + n) % n;
    gfx_setting_set(&g_state.chosen, id, idx);
    apply_settings();
}

static void activate(int row, int dir) {
    if (row == 0)
        toggle_vv(dir);
    else if (row == 1)
        cycle_cap(dir);
    else if (row == 2)
        cycle_default(dir);
    else
        cycle_setting(row, dir);
}

static bool inside(SDL_Rect r, int x, int y) {
    return r.w > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static void on_touch(int x, int y) {
    for (int i = 0; i < ROW_COUNT; i++) {
        if (!inside(g_hit[i], x, y)) continue;
        g_focus = i;
        if (i == 0) {
            toggle_vv(0);
        } else if (inside(g_hit_left[i], x, y)) {
            activate(i, -1);
        } else if (inside(g_hit_right[i], x, y)) {
            activate(i, 1);
        } else {
            activate(i, 1);
        }
        return;
    }
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    romfsInit();
    fsdevMountSdmc();
    plInitialize(PlServiceType_User);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    refresh();
    set_status(ST_NONE, "");

    if (!gfx_init()) {
        plExit();
        return 1;
    }

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad);
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_FINGERDOWN) on_touch((int)(e.tfinger.x * GFX_W), (int)(e.tfinger.y * GFX_H));
        if (down & HidNpadButton_Plus) break;
        if (down & (HidNpadButton_AnyUp | HidNpadButton_AnyDown)) {
            int dir = (down & HidNpadButton_AnyDown) ? 1 : -1;
            g_focus = (g_focus + dir + ROW_COUNT) % ROW_COUNT;
        } else if (down & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight)) {
            activate(g_focus, (down & HidNpadButton_AnyRight) ? 1 : -1);
        } else if (down & HidNpadButton_A) {
            activate(g_focus, 0);
        }
        draw();
    }

    gfx_exit();
    plExit();
    return 0;
}
