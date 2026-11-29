#ifndef JAMMR_APP_CART_INTERNAL_H
#define JAMMR_APP_CART_INTERNAL_H

/* Private declarations shared across Cartridge Deck & Studio modules (app_cart*.c). */

#include "app_internal.h"
#include "cart_store.h"
#include "cart_studio.h"

typedef enum {
    DRAG_NONE = 0,
    DRAG_BEAT_GRID,
    DRAG_HARM_ARP,
    DRAG_SYNTH_ROW,
    DRAG_DRUMS_ROW,
    DRAG_MIX_ROW
} StudioDragKind;

static inline float studio_clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static inline bool studio_pt_in(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && y >= ry && x < rx + rw && y < ry + rh;
}

/* Typematic button repeat, Studio undo, & desktop mouse-drag state (app_cart.c) */
bool studio_repeat_btn(AppState *app, const InputState *in, BtnId b, float dt);
void studio_begin_drag(AppState *app, StudioDragKind kind, int row);
StudioDragKind studio_drag_kind(const AppState *app);
int studio_drag_row(const AppState *app);
void studio_mark_drag_dirty(AppState *app);
void studio_push_undo(AppState *app);
bool studio_pop_undo(AppState *app);
void studio_open_rename_current(AppState *app);
void studio_export_current_wav(AppState *app);

/* Session & modal helpers (app_cart.c) */
void studio_stop_arp_preview(AppState *app);

/* Pattern buffer helpers (app_cart_seq.c) */
const char *studio_cart_pat_ptr(const Cartridge *c, int row);
int studio_clean_pat_bars(const char *p);
void studio_normalize_all_user_pats(UserCart *u);
void studio_rotate_active_bar(AppState *app, int dir);

/* Voice/kit mode helpers shared between view queries and mutators (app_cart_view.c) */
int studio_chord_voice_mode(const UserCart *u);
int studio_drum_kit_mode(const UserCart *u);
int studio_snare_ghost_mode(const UserCart *u);

/* Per-workspace input controllers */
void studio_update_tab_beat(AppState *app, const InputState *in, float dt);
void studio_update_tab_harmony(AppState *app, const InputState *in, float dt);
void studio_update_tab_synth(AppState *app, const InputState *in, float dt);
void studio_update_tab_drums(AppState *app, const InputState *in, float dt);
void studio_update_tab_mix(AppState *app, const InputState *in, float dt);

#endif
