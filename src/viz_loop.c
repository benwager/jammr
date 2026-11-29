/* Looper compact strip and expanded multi-track roll. */
#include "viz_internal.h"

static int viz_loop_steps(const VizSnapshot *v) {
    return (v && (v->loop_steps == 32 || v->loop_steps == 64 || v->loop_steps == 128))
           ? v->loop_steps : LOOP_STEPS;
}

/* Draw a note/pad bar that may wrap past the end of the loop. */
static void draw_loop_bar(SDL_Renderer *r, int lsteps, int sx, float stw, int grid_y, int row, int row_h,
                          int bar_h, int start, int len, SDL_Color col) {
    if (len < 1) len = 1;
    int drawn = 0;
    while (drawn < len) {
        int s = (start + drawn) & (lsteps - 1);
        int run = len - drawn;
        if (s + run > lsteps) run = lsteps - s;
        int cx = sx + (int)((float)s * stw);
        int bw = (int)((float)run * stw) - 2;
        if (bw < 2) bw = 2;
        rect(r, cx, grid_y + row * row_h, bw, bar_h, col, 255);
        drawn += run;
    }
}

/* True if any recorded note on this track covers step s (including holds). */
static bool compact_note_at(const VizSnapshot *v, int lsteps, int track, int s) {
    for (int b = 0; b < lsteps; b++) {
        int start = (s - b) & (lsteps - 1);
        if (v->loop_notes[track][start] < 0) continue;
        int len = v->loop_lens[track][start] < 1 ? 1 : v->loop_lens[track][start];
        if (b < len) return true;
    }
    return false;
}

/* Idle strip: status badge + 1px overview of what's in the loop. */
static void draw_loop_compact(SDL_Renderer *r, const AppState *app, int y, int h) {
    const VizSnapshot *v = &app->viz;
    int lsteps = viz_loop_steps(v);
    int lbars = lsteps / 16;
    int x0 = SCR_X + 6;
    int x1 = SCR_X + SCR_W - 8;
    bool has = v->loop_has_data;

    char loop_lbl[16];
    if (lbars != 4) snprintf(loop_lbl, sizeof(loop_lbl), "LOOP %dB", lbars);
    else snprintf(loop_lbl, sizeof(loop_lbl), "LOOP");
    int lw = text_vcenter(r, F_LCD_S, loop_lbl, x0, y + 7, C_LCD_DIM, 0);
    int bx0 = x0 + lw + 8;
    if (app->loop_rec_armed) {
        bool blink = fmodf(g_t * 6.0f, 1.0f) < 0.5f;
        rect(r, bx0, y + 1, 32, 12, blink ? (SDL_Color){230, 40, 30, 255} : C_LCD_FAINT, 255);
        text_vcenter(r, F_LCD_S, "ARM", bx0 + 16, y + 7, blink ? C_SCREEN : C_ORANGE, 1);
    } else if (app->loop_rec) {
        bool blink = fmodf(g_t * 2.0f, 1.0f) < 0.55f;
        rect(r, bx0, y + 1, 32, 12, blink ? C_ORANGE : C_LCD_FAINT, 255);
        text_vcenter(r, F_LCD_S, "REC", bx0 + 16, y + 7, blink ? C_SCREEN : C_ORANGE, 1);
    } else if (has) {
        text_vcenter(r, F_LCD_S, "PLAY", bx0 + 2, y + 7, C_BONE, 0);
    } else {
        text_vcenter(r, F_LCD_S, "EMPTY", bx0 + 2, y + 7, C_LCD_DIM, 0);
    }
    text_vcenter(r, F_LCD_S, "SELECT  LOOPER", x1, y + 7, C_LCD_DIM, 2);

    /* Five micro-lanes: LEAD / ARP / BASS / CHORD / HITS (drums+pads) */
    enum { LANES = 5 };
    int strip_y = y + 15;
    int strip_h = h - 18;
    if (strip_h < LANES * 2 + 2) strip_h = LANES * 2 + 2;
    int lane_h = strip_h / LANES;
    if (lane_h < 2) lane_h = 2;

    int sx = x0 + 4;
    int total = x1 - sx;
    float stw = (float)total / (float)lsteps;

    static const int COMPACT_TRK[4] = {LOOPTRK_LEAD, LOOPTRK_ARP, LOOPTRK_BASS, LOOPTRK_CHORDS};
    rect(r, sx, strip_y, total, lane_h * LANES, C_LCD_FAINT, 255);
    for (int s = 0; s < lsteps; s++) {
        int cx = sx + (int)((float)s * stw);
        int cw = (int)stw - 1;
        if (cw < 1) cw = 1;
        bool hot = s == v->step32;

        for (int m_lane = 0; m_lane < 4; m_lane++) {
            int ly = strip_y + m_lane * lane_h;
            if (compact_note_at(v, lsteps, COMPACT_TRK[m_lane], s)) {
                rect(r, cx, ly, cw, lane_h - 1, hot ? C_ORANGE : C_BONE, 255);
            }
        }
        bool hit = v->loop_drums[s] != 0;
        if (!hit) {
            /* also treat held pad lengths spanning this step */
            for (int b = 0; b < lsteps && !hit; b++) {
                int start = (s - b) & (lsteps - 1);
                if ((v->loop_drums[start] & (1u << LOOP_STAB_BIT)) &&
                    b < (v->loop_stab_len[start] < 1 ? 1 : v->loop_stab_len[start])) hit = true;
                if ((v->loop_drums[start] & (1u << LOOP_BOOM_BIT)) &&
                    b < (v->loop_boom_len[start] < 1 ? 1 : v->loop_boom_len[start])) hit = true;
            }
        }
        if (hit) {
            rect(r, cx, strip_y + 4 * lane_h, cw, lane_h - 1, hot ? C_ORANGE : C_BONE, 255);
        }

        if (s % 4 == 0) rect(r, cx, strip_y, 1, lane_h * LANES, C_LCD_DIM, 120);
        if (s % 16 == 0 && s != 0) rect(r, cx, strip_y, 1, lane_h * LANES, C_LCD_DIM, 200);
    }

    /* Playhead caret on top so empty loops still show position */
    int px = sx + (int)((float)v->step32 * stw);
    for (int k = 4; k >= 1; k--) {
        int ps = (v->step32 - k) & (lsteps - 1);
        rect(r, sx + (int)((float)ps * stw), strip_y - 1, 2, lane_h * LANES + 2,
             C_ORANGE, (Uint8)(22 * (5 - k)));
    }
    rect(r, px, strip_y - 1, 2, lane_h * LANES + 2, C_ORANGE, 255);
}

/*
 * Full multi-track roll while REC or a loop is loaded.
 * Lanes: LEAD BASS CHORD | KICK SNR HAT CLAP | A 808
 */
static void draw_loop_roll(SDL_Renderer *r, const AppState *app, int y, int h) {
    const VizSnapshot *v = &app->viz;
    int lsteps = viz_loop_steps(v);
    int lbars = lsteps / 16;
    int x0 = SCR_X + 6;
    int x1 = SCR_X + SCR_W - 8;

    enum {
        L_LEAD = 0, L_ARP, L_BASS, L_CHORD,
        L_KICK, L_SNARE, L_HAT, L_CLAP,
        L_STAB, L_BOOM,
        L_COUNT
    };
    static const char *LABELS[L_COUNT] = {
        "LEAD", "ARP", "BASS", "CHORD", "KICK", "SNR", "HAT", "CLAP", "STAB", "808"
    };
    static const uint8_t HIT_BIT[L_COUNT] = {
        0, 0, 0, 0,
        (1u << DRUM_KICK), (1u << DRUM_SNARE), (1u << DRUM_HAT), (1u << DRUM_CLAP),
        (1u << LOOP_STAB_BIT), (1u << LOOP_BOOM_BIT)
    };

    /* Header row — status lives here, never on top of labels */
    const int head_h = 14;
    char loop_lbl[16];
    snprintf(loop_lbl, sizeof(loop_lbl), "LOOP %dB", lbars);
    int lw = text_vcenter(r, F_LCD_S, loop_lbl, x0, y + 6, C_LCD_DIM, 0);
    int pill_x = x0 + lw + 8;
    if (app->loop_rec_armed) {
        bool blink = fmodf(g_t * 6.0f, 1.0f) < 0.5f;
        rect(r, pill_x, y, 40, 12, blink ? (SDL_Color){230, 40, 30, 255} : C_LCD_FAINT, 255);
        text_vcenter(r, F_LCD_S, "ARM", pill_x + 20, y + 6, blink ? C_SCREEN : C_ORANGE, 1);
    } else if (app->loop_rec) {
        bool blink = fmodf(g_t * 2.0f, 1.0f) < 0.55f;
        rect(r, pill_x, y, 32, 12, blink ? C_ORANGE : C_LCD_FAINT, 255);
        text_vcenter(r, F_LCD_S, "REC", pill_x + 16, y + 6, blink ? C_SCREEN : C_ORANGE, 1);
    } else {
        text_vcenter(r, F_LCD_S, "PLAY", pill_x, y + 6, C_BONE, 0);
    }

    bool arp_active = app->arp_on || app->arp_latched;
    char hint[64];
    if (app->loop_rec_armed && v->rec_in >= 0.0f) {
        int beats = (int)ceilf(v->rec_in - 0.001f);
        if (beats < 1) beats = 1;
        snprintf(hint, sizeof(hint), "REC IN %d", beats);
    } else if (app->loop_rec) {
        static const char *ARM[DPAD_COUNT] = {"→ LEAD  ·  START LOCKS", "→ BASS  ·  START LOCKS", "→ CHORD  ·  START LOCKS"};
        snprintf(hint, sizeof(hint), "%s", arp_active ? "→ ARP  ·  START LOCKS" : ARM[app->dpad_mode]);
    } else if (v->player_chord_name[0]) {
        snprintf(hint, sizeof(hint), "%s  ·  HOLD START CLEAR/UNDO", v->player_chord_name);
    } else {
        snprintf(hint, sizeof(hint), "HOLD START CLEAR/UNDO  ·  SELECT CLOSES");
    }
    text_vcenter(r, F_LCD_S, hint, x1, y + 6, (app->loop_rec || app->loop_rec_armed) ? C_ORANGE : C_LCD_DIM, 2);
    hline(r, x0, x1, y + head_h, C_LCD_FAINT, 255);

    const int lab_w = 40;
    int grid_y = y + head_h + 2;
    int grid_h = h - head_h - 3;
    int row_h = grid_h / L_COUNT;
    if (row_h < 10) row_h = 10;
    int bar_h = row_h - 3;
    if (bar_h < 6) bar_h = 6;

    int sx = x0 + lab_w;
    int total = x1 - sx;
    float stw = (float)total / (float)lsteps;

    for (int row = 0; row < L_COUNT; row++) {
        int ry = grid_y + row * row_h;
        bool armed = app->loop_rec && (
            (row == L_ARP   && arp_active) ||
            (row == L_LEAD  && !arp_active && app->dpad_mode == DPAD_LEAD) ||
            (row == L_BASS  && !arp_active && app->dpad_mode == DPAD_BASS) ||
            (row == L_CHORD && !arp_active && app->dpad_mode == DPAD_CHORDS) ||
            (row >= L_KICK));
        if (row == L_KICK || row == L_STAB) hline(r, x0, x1, ry - 1, C_LCD_FAINT, 255);
        text_vcenter(r, F_LCD_S, LABELS[row], x0, ry + bar_h / 2, armed ? C_ORANGE : C_LCD_DIM, 0);
        if (armed) rect(r, sx - 3, ry + 1, 2, bar_h - 1, C_ORANGE, 255);
    }

    /* Playhead + beat grid behind notes */
    for (int s = 0; s < lsteps; s++) {
        int cx = sx + (int)((float)s * stw);
        int cw = (int)stw - 1;
        if (cw < 1) cw = 1;
        if (s == v->step32) rect(r, cx, grid_y, cw, row_h * L_COUNT - 1, C_LCD_FAINT, 255);
        if (s % 16 == 0 && s != 0) rect(r, cx, grid_y, 1, row_h * L_COUNT - 1, C_LCD_DIM, 255);
    }

    /* Note lanes: LEAD, ARP, BASS, CHORD (with wrap) */
    static const int TRK_FOR_ROW[4] = {LOOPTRK_LEAD, LOOPTRK_ARP, LOOPTRK_BASS, LOOPTRK_CHORDS};
    for (int r_idx = 0; r_idx < 4; r_idx++) {
        int t = TRK_FOR_ROW[r_idx];
        for (int s = 0; s < lsteps; s++) {
            if (v->loop_notes[t][s] < 0) continue;
            int len = v->loop_lens[t][s] < 1 ? 1 : v->loop_lens[t][s];
            bool hot = false;
            for (int k = 0; k < len; k++) {
                if (((s + k) & (lsteps - 1)) == v->step32) { hot = true; break; }
            }
            bool focus = (t == LOOPTRK_ARP && arp_active) ||
                         (t != LOOPTRK_ARP && !arp_active && t == (int)app->dpad_mode) ||
                         (t == LOOPTRK_CHORDS);
            SDL_Color nc = hot ? C_ORANGE : (focus || t == LOOPTRK_ARP ? C_BONE : C_LCD_DIM);
            draw_loop_bar(r, lsteps, sx, stw, grid_y, r_idx, row_h, bar_h, s, len, nc);
        }
    }

    /* Drum hits (single cells) */
    for (int row = L_KICK; row <= L_CLAP; row++) {
        for (int s = 0; s < lsteps; s++) {
            int cx = sx + (int)((float)s * stw);
            int cw = (int)stw - 2;
            if (cw < 1) cw = 1;
            int ry = grid_y + row * row_h;
            if (v->loop_drums[s] & HIT_BIT[row]) {
                rect(r, cx, ry, cw, bar_h, s == v->step32 ? C_ORANGE : C_BONE, 255);
            }
        }
    }

    /* A stab + 808: held bars from recorded pad length */
    for (int s = 0; s < lsteps; s++) {
        if (v->loop_drums[s] & (1u << LOOP_STAB_BIT)) {
            int len = v->loop_stab_len[s] < 1 ? 1 : v->loop_stab_len[s];
            bool hot = false;
            for (int k = 0; k < len; k++) {
                if (((s + k) & (lsteps - 1)) == v->step32) { hot = true; break; }
            }
            draw_loop_bar(r, lsteps, sx, stw, grid_y, L_STAB, row_h, bar_h, s, len,
                          hot ? C_ORANGE : C_BONE);
        }
        if (v->loop_drums[s] & (1u << LOOP_BOOM_BIT)) {
            int len = v->loop_boom_len[s] < 1 ? 1 : v->loop_boom_len[s];
            bool hot = false;
            for (int k = 0; k < len; k++) {
                if (((s + k) & (lsteps - 1)) == v->step32) { hot = true; break; }
            }
            draw_loop_bar(r, lsteps, sx, stw, grid_y, L_BOOM, row_h, bar_h, s, len,
                          hot ? C_ORANGE : C_BONE);
        }
    }

    int hx = sx + (int)((float)v->step32 * stw);
    rect(r, hx, grid_y, 2, row_h * (L_BOOM + 1), C_ORANGE, 230);
}

void draw_loop_strip(SDL_Renderer *r, const AppState *app, int y, int h) {
    if (h >= 70) draw_loop_roll(r, app, y, h);
    else draw_loop_compact(r, app, y, h);
}
