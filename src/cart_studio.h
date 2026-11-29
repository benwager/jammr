#ifndef JAMMR_CART_STUDIO_H
#define JAMMR_CART_STUDIO_H

/* Shared Cartridge Deck & Full-Screen Studio layout and view queries. */

#include "common.h"

/* ---- Cartridge Deck (640x480) ---- */
#define DECK_COLS    4
#define DECK_ROWS    5
#define DECK_VISIBLE (DECK_COLS * DECK_ROWS)
#define DECK_X0      16
#define DECK_Y0      92
#define DECK_CW      146
#define DECK_CH      64
#define DECK_GX      8
#define DECK_GY      6

/* ---- Full-Screen Studio Chrome (640x480) ---- */
#define STU_BEZEL_X  16
#define STU_BEZEL_Y  66
#define STU_BEZEL_W  608
#define STU_BEZEL_H  368
#define STU_X        20
#define STU_Y        70
#define STU_W        600
#define STU_H        360

#define STU_HDR_Y       6
#define STU_HDR_H       26
#define STU_HDR_NAME_X  108
#define STU_HDR_NAME_W  214
#define STU_HDR_BPM_X   328
#define STU_HDR_BPM_W   114
#define STU_HDR_DECK_X  448
#define STU_HDR_DECK_W  82
#define STU_HDR_PLAY_X  536
#define STU_HDR_PLAY_W  88
#define DECK_EXIT_X     504
#define DECK_EXIT_Y     7
#define DECK_EXIT_W     120
#define DECK_EXIT_H     24

#define STU_TAB_L1_X 16
#define STU_TAB_R1_X 594
#define STU_TAB_LR_W 30
#define STU_TAB_LR_H 24
#define STU_TAB_X0   52
#define STU_TAB_Y    41
#define STU_TAB_W    104
#define STU_TAB_H    25
#define STU_TAB_GAP  4

/* ---- Tab 0: Beat Grid ---- */
#define BEAT_LANES      6
#define BEAT_LANE_X     26
#define BEAT_LANE_W     66
#define BEAT_GRID_X     96
#define BEAT_GRID_Y     110
#define BEAT_ROW_STRIDE 36
#define BEAT_CELL_W     30
#define BEAT_CELL_H     31
#define BEAT_STEP_GAP   2
#define BEAT_GROUP_GAP  2
#define BEAT_TOOLS_Y    332
#define BEAT_TOOLS_H    26
#define BEAT_TOOL_COUNT 5
#define BEAT_TOOL_W     113
#define BEAT_TOOL_DX    118

static inline int beat_step_x(int step) {
    return BEAT_GRID_X + step * (BEAT_CELL_W + BEAT_STEP_GAP) + (step / 4) * BEAT_GROUP_GAP;
}

static inline int beat_lane_y(int row) {
    return BEAT_GRID_Y + row * BEAT_ROW_STRIDE;
}

static inline int beat_tool_x(int tool) {
    return BEAT_LANE_X + tool * BEAT_TOOL_DX;
}

/* ---- Tab 1: Harmony ---- */
#define HARM_TOP_Y   75
#define HARM_TOP_H   34
#define HARM_CARD_X0 84
#define HARM_CARD_W  128
#define HARM_CARD_H  52
#define HARM_CARD_DX 133
#define HARM_SECA_Y  118
#define HARM_SECB_Y  178
#define HARM_ARP_X0  84
#define HARM_ARP_Y   274
#define HARM_ARP_W   61
#define HARM_ARP_DX  66
#define HARM_ARP_H   144
#define HARM_ARP_BAR_H 120

/* ---- Tab 2: Synth (single 12-row vertical list) ---- */
#define SYNTH_LIST_X  26
#define SYNTH_LIST_W  364
#define SYNTH_ROW_Y0  74
#define SYNTH_ROW_DY  29
#define SYNTH_ROW_H   26
#define SYNTH_ROW_N   12
#define SYNTH_INFO_X  402
#define SYNTH_INFO_W  210

/* ---- Tab 3: Drums (single 10-row vertical list) ---- */
#define DRUMS_LIST_X  26
#define DRUMS_LIST_W  364
#define DRUMS_ROW_Y0  74
#define DRUMS_ROW_DY  35
#define DRUMS_ROW_H   31
#define DRUMS_ROW_N   10
#define DRUMS_INFO_X  402
#define DRUMS_INFO_W  210

/* ---- Tab 4: Mix (single 9-row vertical list + live stem meters) ---- */
#define MIX_LIST_X    26
#define MIX_LIST_W    364
#define MIX_ROW_Y0    75
#define MIX_ROW_DY    39
#define MIX_ROW_H     34
#define MIX_ROW_N     9
#define MIX_INFO_X    402
#define MIX_INFO_W    210

/* ---- Rename 4x10 Visual Keyboard Modal ---- */
#define REN_MOD_X    60
#define REN_MOD_Y    88
#define REN_MOD_W    520
#define REN_MOD_H    304
#define REN_KEY_COLS 10
#define REN_KEY_ROWS 4
#define REN_KEY_X0   78
#define REN_KEY_Y0   176
#define REN_KEY_W    45
#define REN_KEY_H    36
#define REN_KEY_GX   4
#define REN_KEY_GY   6

/* Parameter descriptor returned to the renderer for faders/selectors */
typedef struct {
    const char *label;
    const char *hint;
    char value[32];
    float norm;       /* 0..1 fill for faders; < 0 means discrete selector pill */
    float unity_norm; /* > 0 draws a unity reference tick on fader (e.g. 0.5 = 100%) */
    bool is_choice;   /* discrete enum/toggle rather than continuous bar */
} StudioParamView;

/* Cartridge Deck helpers */
int studio_deck_total_slots(void); /* playable carts + 1 if "+ NEW CART" fits */
bool studio_deck_slot_is_new(int slot);

/* Studio view queries (implemented in app_cart_view.c) */
const char *app_cart_edit_page_name(int page);
int studio_lane_bars(CartId id, int row);
char studio_lane_step_char(CartId id, int row, int bar, int step);
char studio_bass_wob_char(CartId id, int bar, int step);
char studio_comp_art_char(CartId id, int bar, int step);
const char *studio_lane_name(int row);
void studio_step_describe(const AppState *app, char *out, int n);
int studio_palette_count(int row);
const char *studio_palette_label(int row, int idx, char *code_out);

int studio_prog_degree(CartId id, int slot8);
int studio_bars_per_chord(CartId id);
const char *studio_song_form_label(CartId id);
void studio_roman_degree(CartId id, int root, char *out, int n);
int studio_arp_step(CartId id, int step8);

void studio_query_synth_row(const AppState *app, int row, StudioParamView *out);
void studio_query_drums_row(const AppState *app, int row, StudioParamView *out);
void studio_query_mix_row(const AppState *app, int row, StudioParamView *out);
const char *studio_rename_key_label(int idx40);
int studio_hit_test_footer(int mx, int my);

#endif
