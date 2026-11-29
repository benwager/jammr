/* Cartridge Deck browser, 4x10 rename modal, and Studio session lifecycle. */
#include "app_cart_internal.h"

#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Session state for Studio undo, typematic repeat, and mouse drag
 * ========================================================================= */

#define STUDIO_UNDO_MAX 8
static UserCart g_studio_undo[STUDIO_UNDO_MAX];
static CartId g_studio_undo_cart = CART_ID_NONE;
static int g_template_cursor = 0;

static void studio_reset_undo(AppState *app, CartId cid) {
    g_studio_undo_cart = cid;
    app->cart_undo_depth = 0;
}

void studio_push_undo(AppState *app) {
    const UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    if (g_studio_undo_cart != app->cart_edit_id) {
        studio_reset_undo(app, app->cart_edit_id);
    }
    if (app->cart_undo_depth > 0 &&
        memcmp(&g_studio_undo[app->cart_undo_depth - 1], u, sizeof(UserCart)) == 0) {
        return;
    }
    if (app->cart_undo_depth >= STUDIO_UNDO_MAX) {
        memmove(&g_studio_undo[0], &g_studio_undo[1], sizeof(UserCart) * (STUDIO_UNDO_MAX - 1));
        app->cart_undo_depth = STUDIO_UNDO_MAX - 1;
    }
    g_studio_undo[app->cart_undo_depth++] = *u;
}

bool studio_pop_undo(AppState *app) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u || g_studio_undo_cart != app->cart_edit_id || app->cart_undo_depth <= 0) {
        show_toast(app, "NOTHING TO UNDO");
        return false;
    }
    *u = g_studio_undo[--app->cart_undo_depth];
    studio_normalize_all_user_pats(u);
    audio_cart_notify_edited(app->cart_edit_id);
    show_toast(app, "STUDIO UNDO");
    input_rumble(0x4500, 0x4500, 50);
    return true;
}

bool studio_repeat_btn(AppState *app, const InputState *in, BtnId b, float dt) {
    return app_repeat_btn(app, in, b, dt);
}

void studio_begin_drag(AppState *app, StudioDragKind kind, int row) {
    app->studio_drag_kind = (int)kind;
    app->studio_drag_row = row;
    app->studio_drag_dirty = true;
}

StudioDragKind studio_drag_kind(const AppState *app) { return (StudioDragKind)app->studio_drag_kind; }
int studio_drag_row(const AppState *app) { return app->studio_drag_row; }
void studio_mark_drag_dirty(AppState *app) { app->studio_drag_dirty = true; }

/* =========================================================================
 * Deck & Studio lifecycle
 * ========================================================================= */

static void enter_audio_context(AppState *app) {
    if (!app->saved_backing_valid) {
        app->saved_backing = app->backing;
        app->saved_backing_valid = true;
    }
    audio_set_studio_mode(true);
    if (app->backing == BACKING_SOLO) {
        audio_set_backing(BACKING_FULL);
    }
}

void studio_stop_arp_preview(AppState *app) {
    if (app->cart_arp_preview) {
        app->cart_arp_preview = false;
        audio_set_arp_mode(app->arp_mode);
        Performance p = {.degree = -1, .arp_on = false};
        send_performance(app, &p);
    }
}

static void sanitize_user_cart_name(CartId id) {
    UserCart *u = audio_cart_user_mutable(id);
    if (!u) return;
    int len = (int)strlen(u->name);
    while (len > 0 && u->name[len - 1] == ' ') u->name[--len] = '\0';
    if (len == 0) snprintf(u->name, sizeof(u->name), "USER %s", u->code);
}

static void studio_open_rename(AppState *app, CartId id) {
    if (!audio_cart_is_user(id)) return;
    app->cart_edit_id = id;
    studio_push_undo(app);
    app->cart_rename_mode = true;
    app->cart_rename_cursor = 39; /* default focus on OK */
    studio_stop_arp_preview(app);
    input_set_text_mode(true);
    app_reset_repeat(app);
}

void studio_open_rename_current(AppState *app) {
    studio_open_rename(app, app->cart_edit_id);
}

void studio_export_current_wav(AppState *app) {
    CartId cid = app->cart_edit_open ? app->cart_edit_id : audio_cart_at(app->cart_menu_sel);
    if (!audio_cart_valid(cid)) return;
    char wav_p[512];
    bool ok_w = audio_cart_export_wav(cid, wav_p, (int)sizeof(wav_p));
    bool ok_c = audio_cart_export_file(cid, NULL, 0);
    if (ok_w && ok_c) {
        show_toast(app, "EXPORTED WAV + .CART");
        input_rumble(0x5000, 0x7000, 75);
    } else if (ok_w) {
        show_toast(app, "EXPORTED 4-BAR WAV");
    } else {
        show_toast(app, "EXPORT FAILED");
    }
}

static void close_rename(AppState *app, bool toast) {
    app->cart_rename_mode = false;
    input_set_text_mode(false);
    if (audio_cart_is_user(app->cart_edit_id)) {
        sanitize_user_cart_name(app->cart_edit_id);
        audio_cart_notify_edited(app->cart_edit_id);
    }
    if (toast) show_toast(app, "NAME SAVED");
    app_reset_repeat(app);
}

int studio_deck_total_slots(void) {
    int n = audio_cart_count();
    if (audio_cart_user_count() < USER_CART_MAX) n++;
    return n;
}

bool studio_deck_slot_is_new(int slot) {
    return audio_cart_user_count() < USER_CART_MAX && slot == audio_cart_count();
}

static void ensure_deck_scroll(AppState *app) {
    int total = studio_deck_total_slots();
    if (app->cart_menu_sel < 0) app->cart_menu_sel = 0;
    if (app->cart_menu_sel >= total) app->cart_menu_sel = total > 0 ? total - 1 : 0;

    int row = app->cart_menu_sel / DECK_COLS;
    int top_row = app->cart_menu_scroll / DECK_COLS;
    if (row < top_row) top_row = row;
    if (row >= top_row + DECK_ROWS) top_row = row - DECK_ROWS + 1;
    if (top_row < 0) top_row = 0;
    app->cart_menu_scroll = top_row * DECK_COLS;
}

static void studio_enter_for(AppState *app, CartId id) {
    if (!audio_cart_is_user(id)) return;
    enter_audio_context(app);
    UserCart *u = audio_cart_user_mutable(id);
    studio_normalize_all_user_pats(u);
    audio_cart_sync_live(id, false);
    if (g_studio_undo_cart != id) studio_reset_undo(app, id);

    app->cart_edit_id = id;
    app->cart_edit_open = true;
    app->cart_menu_open = false;
    app->cart_rename_mode = false;
    app->menu_open = false;
    app->cart_edit_page = CART_PAGE_BEAT;
    app->cart_edit_field = 0;
    app->cart_edit_col = 0;
    app->cart_edit_pat_row = 0;
    app->cart_edit_pat_bar = 0;
    app->cart_edit_pat_step = 0;
    app->cart_delete_arm = 0.0f;
    app->cart_arp_preview = false;
    app->cart_solo_stem = 0;
    audio_set_solo_stem(0);
    app->studio_drag_kind = DRAG_NONE;
    app->studio_drag_dirty = false;
    input_set_text_mode(false);
    app_reset_repeat(app);
    set_cart(app, id);
    if (!app->playing) audio_set_playing(true);
    audio_set_seq_paused(app->cart_paused);
    if (app->backing == BACKING_SOLO) audio_set_backing(BACKING_FULL);
}

void app_open_cart_menu(AppState *app) {
    enter_audio_context(app);
    studio_stop_arp_preview(app);
    input_set_text_mode(false);
    app->cart_paused = false;
    app->cart_solo_stem = 0;
    audio_set_solo_stem(0);
    audio_set_seq_paused(false);
    app->cart_menu_open = true;
    app->cart_edit_open = false;
    app->cart_rename_mode = false;
    app->menu_open = false;
    app->cart_delete_arm = 0.0f;
    app->cart_menu_sel = audio_cart_index(app->cart_id);
    ensure_deck_scroll(app);
    app->studio_drag_kind = DRAG_NONE;
    app_reset_repeat(app);
}

void app_exit_cart_studio(AppState *app) {
    if (app->cart_rename_mode && audio_cart_is_user(app->cart_edit_id)) {
        sanitize_user_cart_name(app->cart_edit_id);
    }
    if (app->studio_drag_dirty && audio_cart_is_user(app->cart_edit_id)) {
        audio_cart_notify_edited(app->cart_edit_id);
    }
    app->studio_drag_kind = DRAG_NONE;
    app->studio_drag_dirty = false;
    studio_stop_arp_preview(app);
    audio_set_arp_mode(app->arp_mode);
    input_set_text_mode(false);
    app->cart_paused = false;
    audio_set_seq_paused(false);
    audio_set_studio_mode(false);
    if (!app->playing) audio_set_playing(false);
    app->cart_solo_stem = 0;
    audio_set_solo_stem(0);
    if (app->saved_backing_valid) {
        app->backing = app->saved_backing;
        audio_set_backing(app->backing);
        app->saved_backing_valid = false;
    }
    if ((app->cart_edit_open || app->cart_rename_mode) && audio_cart_is_user(app->cart_edit_id)) {
        audio_cart_notify_edited(app->cart_edit_id);
    }
    app->cart_menu_open = false;
    app->cart_edit_open = false;
    app->cart_rename_mode = false;
    app->cart_delete_arm = 0.0f;
    app->menu_open = false;
    Performance restore = {.degree = -1, .arp_on = app->arp_latched};
    send_performance(app, &restore);
    app_reset_repeat(app);
}

static void toggle_studio_transport(AppState *app) {
    app->cart_paused = !app->cart_paused;
    audio_set_seq_paused(app->cart_paused);
    show_toast(app, app->cart_paused ? "TRANSPORT PAUSED" : "PLAYING");
}

static void switch_studio_tab(AppState *app, int new_tab) {
    if (new_tab < 0) new_tab = CART_PAGE_COUNT - 1;
    if (new_tab >= CART_PAGE_COUNT) new_tab = 0;
    if (new_tab == app->cart_edit_page) return;
    app->cart_edit_page = new_tab;
    app->cart_edit_col = (new_tab == CART_PAGE_HARMONY) ? 1 : 0;
    app->cart_edit_field = 0;
    app->cart_delete_arm = 0.0f;
    app->studio_drag_kind = DRAG_NONE;
    app_reset_repeat(app);
}

/* =========================================================================
 * Rename modal input (4x10 visual keyboard + desktop typing + mouse)
 * ========================================================================= */

static void rename_append_char(UserCart *u, char ch) {
    int len = (int)strlen(u->name);
    if (len >= CART_NAME_MAX - 1) return;
    u->name[len] = ch;
    u->name[len + 1] = '\0';
}

static void rename_backspace(UserCart *u) {
    int len = (int)strlen(u->name);
    if (len > 0) u->name[len - 1] = '\0';
}

static void rename_press_keycap(AppState *app, int idx) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u || idx < 0 || idx >= 40) return;
    if (idx == 39) { /* OK */
        close_rename(app, true);
        return;
    }
    if (idx == 38) { /* DEL */
        rename_backspace(u);
    } else if (idx == 37) { /* SPC */
        rename_append_char(u, ' ');
    } else {
        const char *k = studio_rename_key_label(idx);
        if (k[0]) rename_append_char(u, k[0]);
    }
    audio_cart_sync_live(app->cart_edit_id, false);
}

static void update_rename_modal(AppState *app, const InputState *in, float dt) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) {
        close_rename(app, false);
        return;
    }

    for (int i = 0; in->typed[i]; i++) {
        rename_append_char(u, in->typed[i]);
        audio_cart_sync_live(app->cart_edit_id, false);
    }
    if (in->key_backspace) {
        rename_backspace(u);
        audio_cart_sync_live(app->cart_edit_id, false);
    }
    if (in->key_return || in->key_escape) {
        close_rename(app, true);
        return;
    }

    int col = app->cart_rename_cursor % REN_KEY_COLS;
    int row = app->cart_rename_cursor / REN_KEY_COLS;
    if (studio_repeat_btn(app, in, BTN_LEFT, dt))  col = app_step(col, REN_KEY_COLS, -1);
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt)) col = app_step(col, REN_KEY_COLS, 1);
    if (studio_repeat_btn(app, in, BTN_UP, dt))    row = app_step(row, REN_KEY_ROWS, -1);
    if (studio_repeat_btn(app, in, BTN_DOWN, dt))  row = app_step(row, REN_KEY_ROWS, 1);
    app->cart_rename_cursor = row * REN_KEY_COLS + col;

    if (in->pressed[BTN_A]) {
        rename_press_keycap(app, app->cart_rename_cursor);
        return;
    }
    if (in->pressed[BTN_B]) {
        rename_backspace(u);
        audio_cart_sync_live(app->cart_edit_id, false);
    }
    if (in->pressed[BTN_Y]) {
        rename_append_char(u, ' ');
        audio_cart_sync_live(app->cart_edit_id, false);
    }
    if (in->pressed[BTN_X]) {
        u->name[0] = '\0';
        audio_cart_sync_live(app->cart_edit_id, false);
    }
    if (in->pressed[BTN_START]) {
        close_rename(app, true);
        return;
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (!studio_pt_in(mx, my, REN_MOD_X, REN_MOD_Y, REN_MOD_W, REN_MOD_H)) {
            close_rename(app, true);
            return;
        }
        for (int r = 0; r < REN_KEY_ROWS; r++) {
            for (int c = 0; c < REN_KEY_COLS; c++) {
                int kx = REN_KEY_X0 + c * (REN_KEY_W + REN_KEY_GX);
                int ky = REN_KEY_Y0 + r * (REN_KEY_H + REN_KEY_GY);
                if (studio_pt_in(mx, my, kx, ky, REN_KEY_W, REN_KEY_H)) {
                    int ki = r * REN_KEY_COLS + c;
                    app->cart_rename_cursor = ki;
                    rename_press_keycap(app, ki);
                    return;
                }
            }
        }
    }
}

/* =========================================================================
 * Cartridge Deck controller
 * ========================================================================= */

static void deck_audition_sel(AppState *app) {
    if (!studio_deck_slot_is_new(app->cart_menu_sel)) {
        CartId id = audio_cart_at(app->cart_menu_sel);
        if (id != app->cart_id) {
            set_cart(app, id);
            if (app->backing == BACKING_SOLO) audio_set_backing(BACKING_FULL);
        }
    }
}

static void deck_activate_sel(AppState *app) {
    if (studio_deck_slot_is_new(app->cart_menu_sel)) {
        CartId created = audio_cart_create_blank();
        if (created < 0) {
            show_toast(app, "USER BANK FULL");
            return;
        }
        studio_enter_for(app, created);
        show_toast(app, "NEW BLANK CART READY");
        return;
    }

    CartId id = audio_cart_at(app->cart_menu_sel);
    if (audio_cart_is_user(id)) {
        studio_enter_for(app, id);
        return;
    }
    CartId copy = audio_cart_duplicate(id);
    if (copy < 0) {
        show_toast(app, "USER BANK FULL (24 MAX)");
        return;
    }
    studio_enter_for(app, copy);
    show_toast(app, "FORKED TO USER CART");
}

static void deck_duplicate_sel(AppState *app) {
    if (studio_deck_slot_is_new(app->cart_menu_sel)) {
        deck_activate_sel(app);
        return;
    }
    CartId id = audio_cart_at(app->cart_menu_sel);
    CartId copy = audio_cart_duplicate(id);
    if (copy < 0) {
        show_toast(app, "USER BANK FULL (24 MAX)");
        return;
    }
    app->cart_menu_sel = audio_cart_index(copy);
    ensure_deck_scroll(app);
    deck_audition_sel(app);
    show_toast(app, "CLONED TO USER SLOT");
}

static void deck_rename_sel(AppState *app) {
    if (studio_deck_slot_is_new(app->cart_menu_sel)) {
        deck_activate_sel(app);
        return;
    }
    CartId id = audio_cart_at(app->cart_menu_sel);
    if (!audio_cart_is_user(id)) {
        CartId copy = audio_cart_duplicate(id);
        if (copy < 0) {
            show_toast(app, "USER BANK FULL");
            return;
        }
        app->cart_menu_sel = audio_cart_index(copy);
        ensure_deck_scroll(app);
        deck_audition_sel(app);
        id = copy;
    }
    studio_open_rename(app, id);
}

static void deck_delete_sel(AppState *app) {
    if (studio_deck_slot_is_new(app->cart_menu_sel)) return;
    CartId id = audio_cart_at(app->cart_menu_sel);
    if (!audio_cart_is_user(id)) return;
    if (app->cart_delete_arm > 0.0f) {
        audio_cart_delete(id);
        app->cart_delete_arm = 0.0f;
        ensure_deck_scroll(app);
        deck_audition_sel(app);
        show_toast(app, "USER CART DELETED");
    } else {
        app->cart_delete_arm = 2.6f;
        show_toast(app, "PRESS START AGAIN");
    }
}

static void deck_move_sel(AppState *app, int dir) {
    if (studio_deck_slot_is_new(app->cart_menu_sel)) return;
    CartId id = audio_cart_at(app->cart_menu_sel);
    if (!audio_cart_is_user(id)) {
        show_toast(app, "CORE ROM SLOTS ARE FIXED");
        return;
    }
    CartId new_id = id;
    if (!audio_cart_move(id, dir, &new_id)) return;
    app->cart_menu_sel = audio_cart_index(new_id);
    ensure_deck_scroll(app);
    char msg[48];
    snprintf(msg, sizeof(msg), "MOVED TO %s", audio_cart_code(new_id));
    show_toast(app, msg);
}

static void deck_import_scan(AppState *app) {
    char nm[32] = "";
    int n = audio_cart_import_dir_scan(nm, (int)sizeof(nm));
    if (n > 0) {
        int total = audio_cart_count();
        app->cart_menu_sel = total - 1;
        ensure_deck_scroll(app);
        deck_audition_sel(app);
        char msg[64];
        snprintf(msg, sizeof(msg), "IMPORTED %d CART (%s)", n, nm);
        show_toast(app, msg);
    } else if (audio_cart_user_count() >= USER_CART_MAX) {
        show_toast(app, "USER BANK FULL (24 MAX)");
    } else {
        show_toast(app, "NO NEW .CART IN EXPORTS/");
    }
}

static void update_cart_deck(AppState *app, const InputState *in, float dt) {
    int total = studio_deck_total_slots();
    int prev_sel = app->cart_menu_sel;

    if (studio_repeat_btn(app, in, BTN_LEFT, dt))  app->cart_menu_sel = app_step(app->cart_menu_sel, total, -1);
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt)) app->cart_menu_sel = app_step(app->cart_menu_sel, total, 1);
    if (studio_repeat_btn(app, in, BTN_UP, dt)) {
        int next = app->cart_menu_sel - DECK_COLS;
        if (next >= 0) app->cart_menu_sel = next;
    }
    if (studio_repeat_btn(app, in, BTN_DOWN, dt)) {
        int next = app->cart_menu_sel + DECK_COLS;
        if (next < total) app->cart_menu_sel = next;
        else if (app->cart_menu_sel / DECK_COLS < (total - 1) / DECK_COLS) app->cart_menu_sel = total - 1;
    }
    if (in->wheel_y != 0) {
        int delta = (in->wheel_y > 0 ? -DECK_COLS : DECK_COLS);
        int next = app->cart_menu_sel + delta;
        if (next < 0) next = 0;
        if (next >= total) next = total - 1;
        app->cart_menu_sel = next;
    }
    if (app->cart_menu_sel != prev_sel) {
        app->cart_delete_arm = 0.0f;
        ensure_deck_scroll(app);
        deck_audition_sel(app);
    }

    if (in->pressed[BTN_L1]) { deck_move_sel(app, -1); return; }
    if (in->pressed[BTN_R1]) { deck_move_sel(app, 1); return; }
    if (in->pressed[BTN_L2] && !studio_deck_slot_is_new(app->cart_menu_sel)) {
        studio_export_current_wav(app);
        return;
    }
    if (in->pressed[BTN_R2]) { deck_import_scan(app); return; }

    if (in->pressed[BTN_A]) { deck_activate_sel(app); return; }
    if (in->pressed[BTN_X]) { deck_duplicate_sel(app); return; }
    if (in->pressed[BTN_Y]) { deck_rename_sel(app); return; }
    if (in->pressed[BTN_START]) { deck_delete_sel(app); return; }
    if (in->pressed[BTN_B] || in->pressed[BTN_SELECT]) {
        app_exit_cart_studio(app);
        return;
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (studio_pt_in(mx, my, DECK_EXIT_X, DECK_EXIT_Y, DECK_EXIT_W, DECK_EXIT_H)) {
            app_exit_cart_studio(app);
            return;
        }
        for (int vis = 0; vis < DECK_VISIBLE; vis++) {
            int slot = app->cart_menu_scroll + vis;
            if (slot >= total) break;
            int col = vis % DECK_COLS;
            int row = vis / DECK_COLS;
            int cx = DECK_X0 + col * (DECK_CW + DECK_GX);
            int cy = DECK_Y0 + row * (DECK_CH + DECK_GY);
            if (studio_pt_in(mx, my, cx, cy, DECK_CW, DECK_CH)) {
                app->cart_delete_arm = 0.0f;
                if (app->cart_menu_sel == slot || studio_deck_slot_is_new(slot)) {
                    app->cart_menu_sel = slot;
                    deck_activate_sel(app);
                } else {
                    app->cart_menu_sel = slot;
                    deck_audition_sel(app);
                }
                return;
            }
        }
        int fhit = studio_hit_test_footer(mx, my);
        if (fhit >= 0) {
            if (fhit == 0) deck_activate_sel(app);
            else if (fhit == 1) deck_duplicate_sel(app);
            else if (fhit == 2) deck_rename_sel(app);
            else if (fhit == 3) deck_delete_sel(app);
            else if (fhit == 4) app_exit_cart_studio(app);
            return;
        }
    }
}

/* =========================================================================
 * Main entry point per frame
 * ========================================================================= */

static void studio_cycle_preset_template(AppState *app, int dir) {
    if (!audio_cart_is_user(app->cart_edit_id)) return;
    g_template_cursor = app_step(g_template_cursor, VIBE_COUNT, dir);
    studio_push_undo(app);
    if (audio_cart_copy_into(app->cart_edit_id, (CartId)g_template_cursor)) {
        UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
        studio_normalize_all_user_pats(u);
        audio_cart_notify_edited(app->cart_edit_id);
        char msg[64];
        snprintf(msg, sizeof(msg), "LOADED %s (SEL+B UNDO)", audio_vibe_name((Vibe)g_template_cursor));
        show_toast(app, msg);
    }
}

void app_update_cart_menu(AppState *app, InputState *in, float dt) {
    if (app->cart_delete_arm > 0.0f) {
        app->cart_delete_arm -= dt;
        if (app->cart_delete_arm < 0.0f) app->cart_delete_arm = 0.0f;
    }

    if (in->mouse_released) {
        if (app->studio_drag_dirty && audio_cart_is_user(app->cart_edit_id)) {
            audio_cart_notify_edited(app->cart_edit_id);
        }
        app->studio_drag_kind = DRAG_NONE;
        app->studio_drag_dirty = false;
    }

    if (app->cart_rename_mode) {
        update_rename_modal(app, in, dt);
        return;
    }

    if (!app->cart_edit_open) {
        update_cart_deck(app, in, dt);
        return;
    }

    if (app->cart_arp_preview && !app->cart_paused) {
        audio_set_arp_mode(ARP_GROOVE);
        Performance p = {.degree = -1, .arp_on = true};
        send_performance(app, &p);
    }

    /* SELECT inside Studio: tap = back to Cart Deck; hold + button = Undo / Rename / Export / Preset / Rotate */
    if (in->pressed[BTN_SELECT]) app->studio_sel_used = false;
    if (in->down[BTN_SELECT] && !in->down[BTN_MENU]) {
        if (in->pressed[BTN_B]) {
            studio_pop_undo(app);
            app->studio_sel_used = true;
            return;
        }
        if (in->pressed[BTN_Y]) {
            studio_open_rename(app, app->cart_edit_id);
            app->studio_sel_used = true;
            return;
        }
        if (in->pressed[BTN_X]) {
            studio_export_current_wav(app);
            app->studio_sel_used = true;
            return;
        }
        if (in->pressed[BTN_L1]) {
            studio_cycle_preset_template(app, -1);
            app->studio_sel_used = true;
            return;
        }
        if (in->pressed[BTN_R1]) {
            studio_cycle_preset_template(app, 1);
            app->studio_sel_used = true;
            return;
        }
        if (app->cart_edit_page == CART_PAGE_BEAT &&
            (in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT])) {
            studio_rotate_active_bar(app, in->pressed[BTN_RIGHT] ? 1 : -1);
            app->studio_sel_used = true;
            return;
        }
        return;
    }
    if (in->released[BTN_SELECT] && !app->studio_sel_used && !in->down[BTN_MENU]) {
        if (app->studio_drag_dirty) {
            audio_cart_notify_edited(app->cart_edit_id);
            app->studio_drag_dirty = false;
        }
        app_open_cart_menu(app);
        return;
    }

    if (in->pressed[BTN_L1]) { switch_studio_tab(app, app->cart_edit_page - 1); return; }
    if (in->pressed[BTN_R1]) { switch_studio_tab(app, app->cart_edit_page + 1); return; }
    if (in->pressed[BTN_START]) { toggle_studio_transport(app); return; }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (studio_pt_in(mx, my, STU_HDR_NAME_X, STU_HDR_Y, STU_HDR_NAME_W, STU_HDR_H)) {
            studio_open_rename(app, app->cart_edit_id);
            return;
        }
        if (studio_pt_in(mx, my, STU_HDR_BPM_X, STU_HDR_Y, STU_HDR_BPM_W, STU_HDR_H)) {
            toggle_studio_transport(app);
            return;
        }
        if (studio_pt_in(mx, my, STU_HDR_DECK_X, STU_HDR_Y, STU_HDR_DECK_W, STU_HDR_H)) {
            app_open_cart_menu(app);
            return;
        }
        if (studio_pt_in(mx, my, STU_HDR_PLAY_X, STU_HDR_Y, STU_HDR_PLAY_W, STU_HDR_H)) {
            app_exit_cart_studio(app);
            show_toast(app, "CART SAVED");
            return;
        }
        if (studio_pt_in(mx, my, STU_TAB_L1_X, STU_TAB_Y, STU_TAB_LR_W, STU_TAB_LR_H)) {
            switch_studio_tab(app, app->cart_edit_page - 1);
            return;
        }
        if (studio_pt_in(mx, my, STU_TAB_R1_X, STU_TAB_Y, STU_TAB_LR_W, STU_TAB_LR_H)) {
            switch_studio_tab(app, app->cart_edit_page + 1);
            return;
        }
        for (int t = 0; t < CART_PAGE_COUNT; t++) {
            int tx = STU_TAB_X0 + t * (STU_TAB_W + STU_TAB_GAP);
            if (studio_pt_in(mx, my, tx, STU_TAB_Y, STU_TAB_W, STU_TAB_H)) {
                switch_studio_tab(app, t);
                return;
            }
        }
        int fhit = studio_hit_test_footer(mx, my);
        if (fhit >= 0) {
            static const BtnId FBTN[CART_PAGE_COUNT][6] = {
                {BTN_COUNT, BTN_A,     BTN_B, BTN_X, BTN_Y, BTN_START},
                {BTN_COUNT, BTN_A,     BTN_B, BTN_X, BTN_Y, BTN_START},
                {BTN_COUNT, BTN_COUNT, BTN_A, BTN_Y, BTN_B, BTN_START},
                {BTN_COUNT, BTN_A,     BTN_X, BTN_Y, BTN_B, BTN_START},
                {BTN_COUNT, BTN_A,     BTN_X, BTN_Y, BTN_B, BTN_START},
            };
            int pg = app->cart_edit_page;
            if (pg >= 0 && pg < CART_PAGE_COUNT && fhit < 6) {
                BtnId mb = FBTN[pg][fhit];
                if (mb == BTN_START) {
                    toggle_studio_transport(app);
                    return;
                }
                if (mb < BTN_COUNT) {
                    in->pressed[mb] = in->down[mb] = true;
                    in->mouse_pressed = false;
                }
            }
        }
    }

    switch (app->cart_edit_page) {
    case CART_PAGE_BEAT:    studio_update_tab_beat(app, in, dt); break;
    case CART_PAGE_HARMONY: studio_update_tab_harmony(app, in, dt); break;
    case CART_PAGE_SYNTH:   studio_update_tab_synth(app, in, dt); break;
    case CART_PAGE_DRUMS:   studio_update_tab_drums(app, in, dt); break;
    case CART_PAGE_MIX:     studio_update_tab_mix(app, in, dt); break;
    default:                studio_update_tab_beat(app, in, dt); break;
    }
}

