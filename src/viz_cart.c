/* Full-screen Cartridge Deck, rename keyboard modal, and 5-tab Studio frame shell. */
#include "viz_internal.h"
#include "cart_studio.h"

/* =========================================================================
 * Shared machined-chassis & physical RG35XX button-badge primitives
 * ========================================================================= */

static void draw_oled_box(SDL_Renderer *r, int x, int y, int w, int h) {
    rect(r, x - 1, y - 1, w + 2, h + 2, C_SEAM, 255);
    rect(r, x, y, w, h, C_BEZEL, 255);
    hline(r, x, x + w - 1, y + h, C_CHASSIS_HI, 255);
    rect(r, x + 4, y + 4, w - 8, h - 8, C_SCREEN, 255);
}

static void draw_oled_scanlines(SDL_Renderer *r, int x, int y, int w, int h) {
    for (int sy = y; sy < y + h; sy += 2) {
        hline(r, x, x + w - 1, sy, (SDL_Color){0, 0, 0, 255}, 42);
    }
}

typedef struct {
    const char *btn;
    SDL_Color bc;
    SDL_Color fc;
    const char *lbl;
} FooterHint;

static SDL_Rect g_footer_rects[8];
static int g_footer_n = 0;

int studio_hit_test_footer(int mx, int my) {
    for (int i = 0; i < g_footer_n; i++) {
        const SDL_Rect *rc = &g_footer_rects[i];
        if (mx >= rc->x && my >= rc->y && mx < rc->x + rc->w && my < rc->y + rc->h) return i;
    }
    return -1;
}

static void draw_footer_hints(SDL_Renderer *r, const FooterHint *items, int n, int by) {
    const int bh = 18, gap = 16, cy = by + bh / 2;
    int bw[8], lw[8];
    int total_w = 0;
    if (n > 8) n = 8;
    g_footer_n = n;
    for (int i = 0; i < n; i++) {
        bool single = strlen(items[i].btn) == 1;
        bw[i] = single ? 20 : (text_measure_w(r, F_SILK, items[i].btn) + 12);
        lw[i] = text_measure_w(r, F_SILK, items[i].lbl);
        total_w += bw[i] + 5 + lw[i] + (i > 0 ? gap : 0);
    }
    int x = (SCREEN_W - total_w) / 2;
    if (x < 18) x = 18;
    for (int i = 0; i < n; i++) {
        int item_w = bw[i] + 5 + lw[i];
        g_footer_rects[i] = (SDL_Rect){x - 3, by - 4, item_w + 6, bh + 8};
        cap(r, x, by, bw[i], bh, items[i].bc);
        text_vcenter(r, F_SILK, items[i].btn, x + bw[i] / 2, cy, items[i].fc, 1);
        text_vcenter(r, F_SILK, items[i].lbl, x + bw[i] + 5, cy, C_INK, 0);
        x += item_w + gap;
    }
}

static void draw_chassis_btn(SDL_Renderer *r, int x, int y, int w, int h,
                             const char *tag, const char *label, bool accent, bool active) {
    SDL_Color body = accent ? C_ORANGE : (active ? C_CHALK : C_GRAPHITE);
    SDL_Color fg = accent ? C_INK : (active ? C_INK : C_BONE);
    int cy = y + h / 2;
    cap(r, x - 1, y - 1, w + 2, h + 3, C_SEAM);
    cap(r, x, y + 1, w, h, C_SHADOW);
    cap(r, x, y, w, h, body);
    hline(r, x + 2, x + w - 3, y + 1, C_CHALK, accent ? 110 : 55);
    if (tag && tag[0]) {
        int tw = text_measure_w(r, F_SILK, tag) + 8;
        cap(r, x + 4, y + 4, tw, h - 8, C_BEZEL);
        text_vcenter(r, F_SILK, tag, x + 4 + tw / 2, cy, C_BONE, 1);
        int rx = x + 4 + tw;
        text_vcenter(r, F_SILK, label, rx + (x + w - rx) / 2, cy, fg, 1);
    } else {
        text_vcenter(r, F_SILK, label, x + w / 2, cy, fg, 1);
    }
}

static void draw_toast_banner(SDL_Renderer *r, const AppState *app, int x, int y, int w) {
    if (app->toast_timer <= 0.0f || !app->toast_text[0]) return;
    rect(r, x, y, w, 20, C_ORANGE, 245);
    text_vcenter(r, F_LCD_L, app->toast_text, x + w / 2, y + 10, C_SCREEN, 1);
}

/* =========================================================================
 * Rename modal (4x10 visual keycap matrix + live text field)
 * ========================================================================= */

static void draw_rename_modal(SDL_Renderer *r, const AppState *app) {
    rect(r, 0, 0, SCREEN_W, SCREEN_H, (SDL_Color){8, 8, 7, 255}, 244);
    draw_oled_box(r, REN_MOD_X, REN_MOD_Y, REN_MOD_W, REN_MOD_H);

    int ix = REN_MOD_X + 14;
    int iw = REN_MOD_W - 28;
    text_vcenter(r, F_LCD_L, "RENAME CARTRIDGE", ix, REN_MOD_Y + 20, C_ORANGE, 0);

    int fx = ix, fy = REN_MOD_Y + 36, fw = iw, fh = 38;
    rect(r, fx, fy, fw, fh, C_LCD_FAINT, 255);
    frame(r, fx, fy, fw, fh, C_ORANGE, 255);

    const char *nm = audio_cart_name(app->cart_edit_id);
    char disp[CART_NAME_MAX + 4];
    bool blink = fmodf(g_t * 2.4f, 1.0f) < 0.55f;
    snprintf(disp, sizeof(disp), "%s%s", nm, blink ? "_" : " ");
    text_vcenter(r, F_BRAND, disp, fx + 12, fy + fh / 2, C_BONE, 0);

    char len_tag[16];
    snprintf(len_tag, sizeof(len_tag), "%d/%d", (int)strlen(nm), CART_NAME_MAX - 1);
    text_vcenter(r, F_LCD_S, len_tag, fx + fw - 10, fy + fh / 2, C_LCD_DIM, 2);

    for (int row = 0; row < REN_KEY_ROWS; row++) {
        for (int col = 0; col < REN_KEY_COLS; col++) {
            int ki = row * REN_KEY_COLS + col;
            int kx = REN_KEY_X0 + col * (REN_KEY_W + REN_KEY_GX);
            int ky = REN_KEY_Y0 + row * (REN_KEY_H + REN_KEY_GY);
            bool sel = (ki == app->cart_rename_cursor);
            bool is_ok = (ki == 39);
            bool is_fn = (ki >= 37);
            SDL_Color bg = sel ? C_ORANGE : (is_ok ? C_OCHRE : (is_fn ? C_GRAPHITE_HI : C_GRAPHITE));
            SDL_Color fg = (sel || is_ok) ? C_SCREEN : C_BONE;
            cap(r, kx, ky, REN_KEY_W, REN_KEY_H, bg);
            if (!sel) hline(r, kx + 2, kx + REN_KEY_W - 3, ky + 1, C_CHALK, 40);
            text_vcenter(r, is_fn ? F_SILK : F_KEY, studio_rename_key_label(ki),
                         kx + REN_KEY_W / 2, ky + REN_KEY_H / 2, fg, 1);
        }
    }

    text_vcenter(r, F_LCD_S, "A TYPE   Y SPACE   X CLEAR   B BACKSPACE   START SAVE",
                 REN_MOD_X + REN_MOD_W / 2, REN_MOD_Y + REN_MOD_H - 24, C_LCD_DIM, 1);
}

/* =========================================================================
 * Screen 1: Full-Screen Cartridge Deck (Browser & Manager)
 * ========================================================================= */

static void draw_mini_pat_matrix(SDL_Renderer *r, CartId id, int x, int y, int play_step) {
    char row16[17];
    for (int lane = 0; lane < 6; lane++) {
        audio_cart_step_preview(id, lane, row16);
        int ly = y + lane * 5;
        for (int s = 0; s < 16; s++) {
            int sx = x + s * 7;
            bool on = row16[s] != '.' && row16[s] != '\0';
            bool acc = (row16[s] >= 'A' && row16[s] <= 'Z') || row16[s] == 'o';
            SDL_Color c = C_LCD_FAINT;
            if (on) c = acc ? C_ORANGE : C_BONE;
            else if (s == play_step) c = C_LCD_DIM;
            rect(r, sx, ly, 5, 4, c, 255);
        }
    }
    if (play_step >= 0 && play_step < 16) {
        int px = x + play_step * 7;
        rect(r, px, y - 2, 5, 1, C_ORANGE, 255);
    }
}

void draw_cart_deck(SDL_Renderer *r, const AppState *app, const InputState *in) {
    (void)in;
    draw_chassis_surface(r, 0, 444);

    /* Top chassis bar */
    text_vcenter(r, F_BRAND, "CART DECK", 20, 19, C_INK, 0);
    char bank_info[80];
    snprintf(bank_info, sizeof(bank_info), "%d ROM · %d/%d USER   L1/R1 MOVE · L2 WAV · R2 IMPORT",
             VIBE_COUNT, audio_cart_user_count(), USER_CART_MAX);
    text_vcenter(r, F_SILK, bank_info, 166, 20, C_INK_DIM, 0);

    draw_chassis_btn(r, DECK_EXIT_X, DECK_EXIT_Y, DECK_EXIT_W, DECK_EXIT_H, "B", "PLAY & EXIT", true, false);

    /* Live OLED Preview Strip (y = 36..86) */
    draw_oled_box(r, 16, 36, 608, 50);
    int px = 28;
    if (studio_deck_slot_is_new(app->cart_menu_sel)) {
        rect(r, px, 44, 46, 16, C_ORANGE, 255);
        text_vcenter(r, F_SILK, "CREATE", px + 23, 52, C_SCREEN, 1);
        text_vcenter(r, F_LCD_L, "NEW BLANK USER CARTRIDGE", px + 54, 52, C_BONE, 0);
        text_vcenter(r, F_LCD_S, "PRESS A TO START A FRESH 120 BPM GROOVE IN STUDIO", px + 54, 70, C_LCD_DIM, 0);
    } else {
        CartId cid = audio_cart_at(app->cart_menu_sel);
        bool is_usr = audio_cart_is_user(cid);
        rect(r, px, 43, 50, 17, is_usr ? C_ORANGE : C_BONE, 255);
        char badge[16];
        snprintf(badge, sizeof(badge), "%s %s", is_usr ? "USR" : "ROM", audio_cart_code(cid));
        text_vcenter(r, F_SILK, badge, px + 25, 51, C_SCREEN, 1);
        text_vcenter(r, F_LCD_L, audio_cart_name(cid), px + 58, 51, C_BONE, 0);

        char meta[80];
        snprintf(meta, sizeof(meta), "%d BPM  ·  SW %d%%  ·  %s  ·  %s",
                 (int)roundf(audio_cart_bpm(cid)),
                 (int)roundf(audio_cart_swing(cid) * 100.0f),
                 audio_cart_scale_label(cid),
                 audio_synth_name(audio_cart_default_synth(cid)));
        text_vcenter(r, F_LCD_S, meta, px, 70, is_usr ? C_ORANGE : C_LCD_DIM, 0);

        int pstep = (cid == app->cart_id && app->playing) ? (app->viz.song_step & 15) : -1;
        draw_mini_pat_matrix(r, cid, 496, 47, pstep);
    }
    draw_toast_banner(r, app, 20, 40, 600);
    draw_oled_scanlines(r, 20, 40, 600, 42);

    /* 4x5 Cartridge Card Grid */
    int total = studio_deck_total_slots();
    for (int vis = 0; vis < DECK_VISIBLE; vis++) {
        int slot = app->cart_menu_scroll + vis;
        if (slot >= total) break;
        int col = vis % DECK_COLS;
        int row = vis / DECK_COLS;
        int cx = DECK_X0 + col * (DECK_CW + DECK_GX);
        int cy = DECK_Y0 + row * (DECK_CH + DECK_GY);
        bool sel = (slot == app->cart_menu_sel);

        if (studio_deck_slot_is_new(slot)) {
            rect(r, cx, cy, DECK_CW, DECK_CH, C_CHASSIS_LO, 255);
            frame(r, cx, cy, DECK_CW, DECK_CH, sel ? C_ORANGE : C_SEAM, 255);
            if (sel) frame(r, cx + 1, cy + 1, DECK_CW - 2, DECK_CH - 2, C_ORANGE, 255);
            text_vcenter(r, F_KEY, "+ NEW CART", cx + DECK_CW / 2, cy + 24, sel ? C_ORANGE : C_INK, 1);
            text_vcenter(r, F_SILK, "PRESS A TO CREATE", cx + DECK_CW / 2, cy + 44, C_INK_DIM, 1);
            continue;
        }

        CartId cid = audio_cart_at(slot);
        bool is_usr = audio_cart_is_user(cid);
        bool active = (cid == app->cart_id);

        if (sel) {
            cap(r, cx - 2, cy - 2, DECK_CW + 4, DECK_CH + 4, C_ORANGE);
        } else {
            cap(r, cx - 1, cy - 1, DECK_CW + 2, DECK_CH + 3, C_SEAM);
            cap(r, cx, cy + 2, DECK_CW, DECK_CH, C_SHADOW);
        }

        SDL_Color body = is_usr ? C_KEYCAP : C_GRAPHITE;
        SDL_Color ink  = is_usr ? C_INK : C_BONE;
        SDL_Color subc = is_usr ? C_INK_DIM : mix(C_BONE, C_GRAPHITE, 0.38f);
        cap(r, cx, cy, DECK_CW, DECK_CH, body);

        SDL_Color stripe = is_usr ? C_ORANGE : C_BEZEL;
        rect(r, cx + 3, cy + 3, DECK_CW - 6, 15, stripe, 255);
        char tag[20];
        snprintf(tag, sizeof(tag), "%s %s", is_usr ? "USER" : "CORE", audio_cart_code(cid));
        text_vcenter(r, F_SILK, tag, cx + 8, cy + 10, is_usr ? C_SCREEN : C_LCD_DIM, 0);

        if (active) {
            bool pulse = app->playing && fmodf(app->viz.beat_phase, 1.0f) < 0.35f;
            dot(r, cx + DECK_CW - 11, cy + 10, 3, pulse ? C_CHALK : (is_usr ? C_SCREEN : C_ORANGE));
        }

        const char *raw_title = audio_cart_name(cid);
        char title[24];
        snprintf(title, sizeof(title), "%.21s", raw_title);
        FontId tf = strlen(title) > 18 ? F_SILK : F_KEY_S;
        text_vcenter(r, tf, title, cx + 8, cy + 32, ink, 0);

        char foot[32];
        snprintf(foot, sizeof(foot), "%d BPM  %s",
                 (int)roundf(audio_cart_bpm(cid)),
                 audio_synth_name(audio_cart_default_synth(cid)));
        text_vcenter(r, F_SILK, foot, cx + 8, cy + 51, subc, 0);
    }

    int total_rows = (total + DECK_COLS - 1) / DECK_COLS;
    if (total_rows > DECK_ROWS) {
        int track_x = SCREEN_W - 10, track_y = DECK_Y0, track_h = 340;
        rect(r, track_x, track_y, 4, track_h, C_SEAM, 255);
        int top_row = app->cart_menu_scroll / DECK_COLS;
        int th = (track_h * DECK_ROWS) / total_rows;
        if (th < 24) th = 24;
        int ty = track_y + ((track_h - th) * top_row) / (total_rows - DECK_ROWS);
        rect(r, track_x, ty, 4, th, C_ORANGE, 255);
    }

    /* Horizontally centered RG35XX button legend */
    bool sel_new = studio_deck_slot_is_new(app->cart_menu_sel);
    bool sel_is_usr = !sel_new && audio_cart_is_user(audio_cart_at(app->cart_menu_sel));
    bool sel_locked = !sel_new && !sel_is_usr;
    const char *del_lbl = sel_locked ? "LOCKED" : (app->cart_delete_arm > 0.0f ? "CONFIRM!" : "DELETE");
    SDL_Color del_bg = (!sel_locked && app->cart_delete_arm > 0.0f) ? C_ORANGE : C_GRAPHITE;
    SDL_Color del_fg = (!sel_locked && app->cart_delete_arm > 0.0f) ? C_INK : C_BONE;
    FooterHint deck_hints[5] = {
        {"A",     C_CHALK,    C_INK,  sel_is_usr ? "EDIT CART" : "FORK & EDIT"},
        {"X",     C_GRAPHITE, C_BONE, "CLONE"},
        {"Y",     C_OCHRE,    C_INK,  "RENAME"},
        {"START", del_bg,     del_fg, del_lbl},
        {"B",     C_ORANGE,   C_INK,  "PLAY & EXIT"},
    };
    draw_footer_hints(r, deck_hints, 5, 453);

    if (app->cart_rename_mode) draw_rename_modal(r, app);
}

/* =========================================================================
 * Full-Screen Cartridge Studio Orchestrator
 * ========================================================================= */

void draw_cart_studio(SDL_Renderer *r, const AppState *app, const InputState *in) {
    (void)in;
    draw_chassis_surface(r, 0, 442);

    /* Top Header Bar */
    text_vcenter(r, F_BRAND, "STUDIO", 20, 19, C_INK, 0);

    cap(r, STU_HDR_NAME_X, STU_HDR_Y, STU_HDR_NAME_W, STU_HDR_H, C_SCREEN);
    frame(r, STU_HDR_NAME_X, STU_HDR_Y, STU_HDR_NAME_W, STU_HDR_H, C_SEAM, 255);
    rect(r, STU_HDR_NAME_X + 4, STU_HDR_Y + 4, 28, 18, C_ORANGE, 255);
    text_vcenter(r, F_SILK, audio_cart_code(app->cart_edit_id), STU_HDR_NAME_X + 18, 19, C_SCREEN, 1);
    char cname[24];
    snprintf(cname, sizeof(cname), "%.15s", audio_cart_name(app->cart_edit_id));
    text_vcenter(r, F_KEY_S, cname, STU_HDR_NAME_X + 38, 19, C_BONE, 0);
    if (app->cart_undo_depth > 0) {
        char ubuf[12];
        snprintf(ubuf, sizeof(ubuf), "U%d", app->cart_undo_depth);
        text_vcenter(r, F_SILK, ubuf, STU_HDR_NAME_X + STU_HDR_NAME_W - 6, 19, C_ORANGE, 2);
    }

    bool live_play = app->playing && !app->cart_paused;
    cap(r, STU_HDR_BPM_X, STU_HDR_Y, STU_HDR_BPM_W, STU_HDR_H, C_GRAPHITE);
    bool beat_on = live_play && fmodf(app->viz.beat_phase, 1.0f) < 0.30f;
    dot(r, STU_HDR_BPM_X + 12, 19, 3, live_play ? (beat_on ? C_ORANGE : C_BONE) : C_LED_OFF);
    char tbuf[24];
    if (app->cart_paused) snprintf(tbuf, sizeof(tbuf), "PAUSED");
    else snprintf(tbuf, sizeof(tbuf), "%d BPM", (int)roundf(app->bpm));
    text_vcenter(r, F_KEY_S, tbuf, STU_HDR_BPM_X + 62, 19, app->cart_paused ? C_OCHRE : C_BONE, 1);

    draw_chassis_btn(r, STU_HDR_DECK_X, STU_HDR_Y, STU_HDR_DECK_W, STU_HDR_H, "SEL", "DECK", false, false);
    draw_chassis_btn(r, STU_HDR_PLAY_X, STU_HDR_Y, STU_HDR_PLAY_W, STU_HDR_H, "MENU", "PLAY", true, false);

    /* 5-Tab Workspace Bar */
    draw_chassis_btn(r, STU_TAB_L1_X, STU_TAB_Y, STU_TAB_LR_W, STU_TAB_LR_H, "", "L1", false, false);
    draw_chassis_btn(r, STU_TAB_R1_X, STU_TAB_Y, STU_TAB_LR_W, STU_TAB_LR_H, "", "R1", false, false);
    for (int t = 0; t < CART_PAGE_COUNT; t++) {
        int tx = STU_TAB_X0 + t * (STU_TAB_W + STU_TAB_GAP);
        bool on = (t == app->cart_edit_page);
        if (on) {
            rect(r, tx - 1, STU_TAB_Y - 1, STU_TAB_W + 2, STU_TAB_H + 3, C_BEZEL, 255);
            rect(r, tx + 1, STU_TAB_Y + 1, STU_TAB_W - 2, STU_TAB_H + 4, C_SCREEN, 255);
            rect(r, tx + 2, STU_TAB_Y + 1, STU_TAB_W - 4, 3, C_ORANGE, 255);
            text_vcenter(r, F_SILK, app_cart_edit_page_name(t), tx + STU_TAB_W / 2, STU_TAB_Y + 14, C_ORANGE, 1);
        } else {
            cap(r, tx, STU_TAB_Y + 1, STU_TAB_W, STU_TAB_H - 2, C_GRAPHITE);
            text_vcenter(r, F_SILK, app_cart_edit_page_name(t), tx + STU_TAB_W / 2, STU_TAB_Y + 13, C_BONE, 1);
        }
    }

    /* Main OLED Studio Surface */
    draw_oled_box(r, STU_BEZEL_X, STU_BEZEL_Y, STU_BEZEL_W, STU_BEZEL_H);

    switch (app->cart_edit_page) {
    case CART_PAGE_BEAT:    viz_draw_studio_beat(r, app); break;
    case CART_PAGE_HARMONY: viz_draw_studio_harmony(r, app); break;
    case CART_PAGE_SYNTH:   viz_draw_studio_synth(r, app); break;
    case CART_PAGE_DRUMS:   viz_draw_studio_drums(r, app); break;
    case CART_PAGE_MIX:     viz_draw_studio_mix(r, app); break;
    default:                viz_draw_studio_beat(r, app); break;
    }

    draw_toast_banner(r, app, STU_X + 4, STU_Y + 4, STU_W - 8);
    draw_oled_scanlines(r, STU_X, STU_Y, STU_W, STU_H);

    /* Horizontally centered RG35XX Button-Cap Legend */
    switch (app->cart_edit_page) {
    case CART_PAGE_BEAT: {
        int prow = app->cart_edit_pat_row;
        const char *albl = "ON/OFF", *blbl = "ERASE", *xlbl = "TYPE", *ylbl = "ACCENT";
        if (prow == 4) { xlbl = "PITCH"; ylbl = "WOBBLE"; }
        else if (prow == 5) { xlbl = "CHORD"; ylbl = "STRUM"; }
        else if (prow >= BEAT_LANES) {
            albl = "APPLY";
            blbl = "UNDO";
            xlbl = (app->cart_edit_pat_step == 4) ? "SHIFT <<" : "ALL LANES";
            ylbl = "UNDO";
        }
        FooterHint h[6] = {
            {"DPAD",  C_GRAPHITE, C_BONE, "MOVE"},
            {"A",     C_CHALK,    C_INK,  albl},
            {"B",     C_ORANGE,   C_INK,  blbl},
            {"X",     C_GRAPHITE, C_BONE, xlbl},
            {"Y",     C_OCHRE,    C_INK,  ylbl},
            {"START", C_GRAPHITE, C_BONE, "PAUSE"},
        };
        draw_footer_hints(r, h, 6, 452);
        break;
    }
    case CART_PAGE_HARMONY: {
        bool form_sel = (app->cart_edit_col == 0 && app->cart_edit_field == 3);
        FooterHint h[6] = {
            {"DPAD",  C_GRAPHITE, C_BONE, "SELECT"},
            {"A",     C_CHALK,    C_INK,  "NEXT +"},
            {"B",     C_ORANGE,   C_INK,  "PREV -"},
            {"X",     C_GRAPHITE, C_BONE, form_sel ? "COPY A->B" : "OCT/REST"},
            {"Y",     C_OCHRE,    C_INK,  "LIVE ARP"},
            {"START", C_GRAPHITE, C_BONE, "PAUSE"},
        };
        draw_footer_hints(r, h, 6, 452);
        break;
    }
    case CART_PAGE_SYNTH: {
        StudioParamView spv;
        int cur = app->cart_edit_field;
        if (cur < 0 || cur >= SYNTH_ROW_N) cur = 0;
        studio_query_synth_row(app, cur, &spv);
        FooterHint h[6] = {
            {"UP/DN", C_GRAPHITE, C_BONE, "ROW"},
            {"L/R",   C_GRAPHITE, C_BONE, "ADJUST"},
            {"A",     C_CHALK,    C_INK,  spv.is_choice ? "CHANGE" : "AUDITION"},
            {"Y",     C_OCHRE,    C_INK,  "HOLD=FAST"},
            {"B",     C_ORANGE,   C_INK,  "DECK"},
            {"START", C_GRAPHITE, C_BONE, "PAUSE"},
        };
        draw_footer_hints(r, h, 6, 452);
        break;
    }
    case CART_PAGE_DRUMS: {
        StudioParamView dpv;
        int cur = app->cart_edit_field;
        if (cur < 0 || cur >= DRUMS_ROW_N) cur = 0;
        studio_query_drums_row(app, cur, &dpv);
        bool fill_row = (cur == 1 || cur == 2);
        bool drop_row = (cur == 3);
        const char *xlbl = fill_row ? "TEST FILL" : (drop_row ? "TEST DROP" : "FAST");
        FooterHint h[6] = {
            {"L/R",   C_GRAPHITE, C_BONE, "ADJUST"},
            {"A",     C_CHALK,    C_INK,  dpv.is_choice ? "CHANGE" : "HIT"},
            {"X",     C_GRAPHITE, C_BONE, xlbl},
            {"Y",     C_OCHRE,    C_INK,  "SOLO KIT"},
            {"B",     C_ORANGE,   C_INK,  "DECK"},
            {"START", C_GRAPHITE, C_BONE, "PAUSE"},
        };
        draw_footer_hints(r, h, 6, 452);
        break;
    }
    default: {
        FooterHint h[6] = {
            {"L/R",   C_GRAPHITE, C_BONE, "LEVEL"},
            {"A",     C_CHALK,    C_INK,  "AUDITION"},
            {"X",     C_GRAPHITE, C_BONE, "RESET"},
            {"Y",     C_OCHRE,    C_INK,  "SOLO"},
            {"B",     C_ORANGE,   C_INK,  "DECK"},
            {"START", C_GRAPHITE, C_BONE, "PAUSE"},
        };
        draw_footer_hints(r, h, 6, 452);
        break;
    }
    }

    if (app->cart_rename_mode) draw_rename_modal(r, app);
}
