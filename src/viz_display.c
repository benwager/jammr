/* Play-mode LCD: scope, right panel, toasts, and effects overlays. */
#include "viz_internal.h"

static void draw_scope(SDL_Renderer *r, const AppState *app, int x, int y, int w, int h) {
    const VizSnapshot *v = &app->viz;
    set_col(r, C_LCD_FAINT, 255);
    for (int gy = y; gy <= y + h; gy += h / 4) {
        for (int gx = x; gx <= x + w; gx += 8) SDL_RenderDrawPoint(r, gx, gy);
    }
    for (int gx = x; gx <= x + w; gx += w / 6) {
        for (int gy = y; gy <= y + h; gy += 4) SDL_RenderDrawPoint(r, gx, gy);
    }

    SDL_Point pts[SCOPE_SAMPLES];
    int mid = y + h / 2;
    float amp = (float)h * 0.46f;
    int n = SCOPE_SAMPLES;
    for (int i = 0; i < n; i++) {
        float s = clampf((v->scope_l[i] + v->scope_r[i]) * 0.5f * 0.9f, -1.0f, 1.0f);
        pts[i].x = x + (i * w) / (n - 1);
        pts[i].y = mid - (int)roundf(s * amp);
    }
    hline(r, x, x + w, mid, C_LCD_FAINT, 255);
    float one = 0.0f;
    if ((v->step32 & 15) == 0 && v->beat_phase < 0.35f)
        one = 1.0f - v->beat_phase / 0.35f;
    SDL_Color wave = v->tape_speed < 0.98f ? C_ORANGE : mix(C_BONE, C_ORANGE, one * 0.9f);
    set_col(r, wave, 255);
    SDL_RenderDrawLines(r, pts, n);
    for (int i = 0; i < n; i++) pts[i].y += 1;
    set_col(r, wave, 150);
    SDL_RenderDrawLines(r, pts, n);
    for (int i = 0; i < n; i++) pts[i].y += 1;
    set_col(r, C_ORANGE, 70);
    SDL_RenderDrawLines(r, pts, n);

    text(r, F_LCD_S, "OUT", x + 2, y + 1, C_LCD_DIM, 0);

    /* R2 filter meter along the top of the scope */
    float fc = clampf((v->filter_cutoff - 0.15f) / 0.85f, 0.0f, 1.0f);
    if (fc > 0.02f) {
        int mw = (int)(fc * (float)(w - 40));
        rect(r, x + 28, y + 2, mw, 3, C_ORANGE, 220);
        text(r, F_LCD_S, "FLT", x + w - 18, y + 1, C_ORANGE, 0);
    }

    bool pending = v->drop_in >= 0.0f;
    if (v->riser_amt > 0.01f && !pending) {
        char buf[32];
        snprintf(buf, sizeof(buf), "BUILD %d%%", (int)(v->riser_amt * 100.0f));
        int bw = (int)((float)w * v->riser_amt);
        rect(r, x, y + h - 4, bw, 4, C_ORANGE, 255);
        rect(r, x + w - 132, y, 132, 34, C_SCREEN, 255);
        rect(r, x + w - 128, y + 2, 124, 18, C_ORANGE, 255);
        text_vcenter(r, F_LCD_L, buf, x + w - 66, y + 11, C_SCREEN, 1);
        text_vcenter(r, F_LCD_S, "LET GO TO DROP", x + w - 66, y + 27, C_BONE, 1);
    }
    if (pending) {
        /* drop is locked to the next bar: count the beats down */
        char buf[32];
        int beats = (int)ceilf(v->drop_in - 0.001f);
        if (beats < 1) beats = 1;
        snprintf(buf, sizeof(buf), "DROP IN %d", beats);
        bool flash = fmodf(v->drop_in, 1.0f) > 0.75f;
        rect(r, x + w - 132, y, 132, 34, C_SCREEN, 255);
        rect(r, x + w - 128, y + 2, 124, 18, flash ? C_BONE : C_ORANGE, 255);
        text_vcenter(r, F_LCD_L, buf, x + w - 66, y + 11, C_SCREEN, 1);
        text_vcenter(r, F_LCD_S, "LOCKED TO THE BAR", x + w - 66, y + 27, C_BONE, 1);
        rect(r, x, y + h - 4, (int)((float)w * clampf(1.0f - v->drop_in / 4.0f, 0.0f, 1.0f)), 4, C_ORANGE, 255);
    }
    if (v->rec_in >= 0.0f && !pending) {
        char buf[32];
        int beats = (int)ceilf(v->rec_in - 0.001f);
        if (beats < 1) beats = 1;
        snprintf(buf, sizeof(buf), "REC IN %d", beats);
        bool flash = fmodf(v->rec_in, 1.0f) > 0.75f;
        rect(r, x + w - 132, y, 132, 34, C_SCREEN, 255);
        rect(r, x + w - 128, y + 2, 124, 18, flash ? C_BONE : (SDL_Color){230, 40, 30, 255}, 255);
        text_vcenter(r, F_LCD_L, buf, x + w - 66, y + 11, C_SCREEN, 1);
        text_vcenter(r, F_LCD_S, "STARTS ON THE ONE", x + w - 66, y + 27, C_BONE, 1);
        rect(r, x, y + h - 4, (int)((float)w * clampf(1.0f - v->rec_in / 4.0f, 0.0f, 1.0f)), 4,
             (SDL_Color){230, 40, 30, 255}, 255);
    }
    if (v->rewinding) {
        rect(r, x + w / 2 - 70, y + h / 2 - 11, 140, 22, C_ORANGE, 255);
        text_vcenter(r, F_LCD_L, "<< REWIND", x + w / 2, y + h / 2, C_SCREEN, 1);
    }
    if (v->roll_div > 0 || v->breakdown_amt > 0.05f) {
        char buf[32];
        const char *hint;
        if (v->roll_div > 0) {
            snprintf(buf, sizeof(buf), "ROLL 1/%d", v->roll_div);
            hint = pending ? "DROPS ON THE ONE" : "LET GO TO DROP";
            if (!pending) rect(r, x, y + h - 4, (int)((float)w * v->roll_amt), 4, C_ORANGE, 255);
        } else {
            snprintf(buf, sizeof(buf), "BREAKDOWN");
            hint = pending ? "SLAMS ON THE ONE" : "LET GO TO SLAM IN";
        }
        rect(r, x, y, 132, 34, C_SCREEN, 255);
        rect(r, x + 4, y + 2, 124, 18, C_ORANGE, 255);
        text_vcenter(r, F_LCD_L, buf, x + 66, y + 11, C_SCREEN, 1);
        text_vcenter(r, F_LCD_S, hint, x + 66, y + 27, C_BONE, 1);
    }
    if (v->tape_speed < 0.98f) {
        char buf[32];
        snprintf(buf, sizeof(buf), "TAPE STOP %d%%", (int)(v->tape_speed * 100.0f));
        rect(r, x + w / 2 - 70, y + h / 2 - 11, 140, 22, C_ORANGE, 255);
        text_vcenter(r, F_LCD_L, buf, x + w / 2, y + h / 2, C_SCREEN, 1);
    }
}

static void draw_right_panel(SDL_Renderer *r, const AppState *app, int x, int y) {
    const VizSnapshot *v = &app->viz;
    int w = SCR_X + SCR_W - 8 - x;

    text(r, F_LCD_S, "CHORD", x, y, C_LCD_DIM, 0);
    bool yours = v->player_chord >= 0;
    char tag[32];
    snprintf(tag, sizeof(tag), "%s%s", yours ? "YOUR CHORDS" : (v->chord_idx >= 4 ? "PROG B" : "PROG A"),
             v->band_bass_replaced ? "  YOUR BASS" : "");
    text(r, F_LCD_S, tag, x + w, y, (yours || v->band_bass_replaced) ? C_ORANGE : C_LCD_DIM, 2);
    int base = (v->chord_idx / 4) * 4;
    int cw = (w - 9) / 4;
    if (yours) {
        /* you're driving the harmony: the band's progression steps aside */
        SDL_Color bg = mix(C_ORANGE, C_BONE, v->chord_flash * 0.35f);
        rect(r, x, y + 13, w, 22, bg, 255);
        text_vcenter(r, F_LCD_L, v->player_chord_name, x + w / 2, y + 24, C_SCREEN, 1);
    }
    for (int i = 0; i < 4 && !yours; i++) {
        int cx = x + i * (cw + 3);
        bool on = (base + i) == v->chord_idx;
        if (on) {
            SDL_Color bg = mix(C_ORANGE, C_BONE, v->chord_flash * 0.35f);
            rect(r, cx, y + 13, cw, 22, bg, 255);
        } else {
            frame(r, cx, y + 13, cw, 22, C_LCD_DIM, 255);
        }
        text_vcenter(r, F_LCD_L, audio_chord_name_cart(app->cart_id, app->key, base + i),
                     cx + cw / 2, y + 24, on ? C_SCREEN : C_BONE, 1);
    }

    int by = y + 42;
    text(r, F_LCD_S, "BAR", x, by - 2, C_LCD_DIM, 0);
    int bx = x + 30;
    int bw = (x + w - bx - 7 * 3) / 8;
    for (int i = 0; i < 8; i++) {
        int cx = bx + i * (bw + 3);
        bool fill_bar = ((v->fill_bar_mask >> i) & 1u) != 0;
        bool big_bar  = ((v->fill_big_mask >> i) & 1u) != 0;
        if (i == v->bar_in_phrase) {
            bool flash = v->in_fill && fmodf(g_t * 8.0f, 1.0f) < 0.5f;
            rect(r, cx, by, bw, 10, flash ? C_BONE : C_ORANGE, 255);
        } else if (i < v->bar_in_phrase) {
            rect(r, cx, by, bw, 10, C_LCD_DIM, 255);
        } else {
            frame(r, cx, by, bw, 10, C_LCD_DIM, 255);
        }
        if (big_bar) rect(r, cx + bw - 6, by + 12, 6, 2, C_ORANGE, 200);
        else if (fill_bar) rect(r, cx + bw - 4, by + 12, 4, 2, C_LCD_DIM, 255);
    }

    int vy = by + 16;
    float lv[2] = {v->vu_l, v->vu_r};
    text(r, F_LCD_S, "VU", x, vy - 1, C_LCD_DIM, 0);
    for (int c = 0; c < 2; c++) {
        int yy = vy + c * 7;
        int segs = 20;
        int sw = (x + w - bx - (segs - 1) * 2) / segs;
        int lit = (int)roundf(clampf(lv[c], 0.0f, 1.0f) * (float)segs);
        for (int s = 0; s < segs; s++) {
            SDL_Color sc = s >= 16 ? C_ORANGE : C_BONE;
            rect(r, bx + s * (sw + 2), yy, sw, 5, s < lit ? sc : C_LCD_FAINT, 255);
        }
    }
}

void draw_display(SDL_Renderer *r, const AppState *app) {
    draw_display_frame(r);
    int x = SCR_X + 6;
    int rx = SCR_X + SCR_W - 8;
    char buf[64];

    /* row 1: cartridge badge + name + BPM */
    bool is_usr = audio_cart_is_user(app->cart_id);
    int r1_cy = SCR_Y + 14;
    rect(r, x, SCR_Y + 5, 30, 18, is_usr ? C_ORANGE : C_BONE, 255);
    text_vcenter(r, F_LCD_L, audio_cart_code(app->cart_id), x + 15, r1_cy, C_SCREEN, 1);
    int nw = text_vcenter(r, F_LCD_L, audio_cart_name(app->cart_id), x + 38, r1_cy, C_BONE, 0);
    if (is_usr) {
        text_vcenter(r, F_LCD_S, "USER", x + 38 + nw + 10, r1_cy, C_ORANGE, 0);
    }

    snprintf(buf, sizeof(buf), "%d BPM", (int)roundf(app->bpm));
    text_vcenter(r, F_LCD_L, buf, rx, r1_cy, C_BONE, 2);

    /* row 2: synth engine + key, or a toast */
    int ry = SCR_Y + 28;
    int r2_cy = SCR_Y + 36;
    if (app->toast_timer > 0.0f && app->toast_text[0]) {
        rect(r, SCR_X + 2, ry - 2, SCR_W - 4, 20, C_ORANGE, 255);
        text_vcenter(r, F_LCD_L, app->toast_text, SCR_X + SCR_W / 2, r2_cy, C_SCREEN, 1);
    } else {
        char vname[28];
        const char *vdesc = "";
        if (app->dpad_mode == DPAD_BASS) {
            snprintf(vname, sizeof(vname), "BASS  %s", audio_bass_style_name_for(app->viz.pbass_style));
            vdesc = "tap L1 for bass";
        } else if (app->dpad_mode == DPAD_CHORDS) {
            snprintf(vname, sizeof(vname), "CHORDS  %s", audio_chord_style_name_for(app->viz.chord_style));
            vdesc = "tap L1 for tone";
        } else {
            snprintf(vname, sizeof(vname), "%s", audio_synth_name(app->synth_engine));
            vdesc = audio_synth_desc(app->synth_engine);
        }
        int w = text_vcenter(r, F_LCD, vname, x, r2_cy, C_ORANGE, 0);
        text_vcenter(r, F_LCD_S, vdesc, x + w + 10, r2_cy, C_LCD_DIM, 0);
        /* Separate words so a click lands on key or backing, never on swing or BPM. */
        char keyb[16], swb[16];
        snprintf(keyb, sizeof(keyb), "KEY %s", audio_key_name(app->key));
        snprintf(swb, sizeof(swb), "SW %d%%", (int)roundf(app->swing_pct * 100.0f));
        text_vcenter(r, F_LCD, keyb, PLAY_KEY_ANCHOR, r2_cy, C_BONE, 2);
        text_vcenter(r, F_LCD, swb, PLAY_SW_ANCHOR, r2_cy, C_LCD_DIM, 2);
        text_vcenter(r, F_LCD, audio_backing_name(app->backing), PLAY_BAND_ANCHOR, r2_cy, C_BONE, 2);
    }
    hline(r, SCR_X + 4, SCR_X + SCR_W - 5, SCR_Y + 48, C_LCD_FAINT, 255);

    /* SELECT opens the full roll; REC keeps it open. Otherwise scope + compact strip. */
    bool loop_view = app->loop_ui || app->loop_rec || app->loop_rec_armed;
    if (loop_view) {
        draw_loop_strip(r, app, SCR_Y + 50, SCR_H - 52);
    } else {
        draw_scope(r, app, x, SCR_Y + 54, 300, 66);
        draw_right_panel(r, app, x + 316, SCR_Y + 53);
        hline(r, SCR_X + 4, SCR_X + SCR_W - 5, SCR_Y + 126, C_LCD_FAINT, 255);
        draw_loop_strip(r, app, SCR_Y + 131, 44);
    }

    /* Kick lamp: a thin tick on the bottom edge, only on the hit itself. */
    float kick = app->viz.drums[DRUM_KICK];
    if (app->playing && kick > 0.35f) {
        rect(r, SCR_X, SCR_Y + SCR_H - 1, SCR_W, 1, C_ORANGE, (Uint8)(kick * 80.0f));
    }

    /* Record punch, then the lock celebration. Both are short and rare. */
    if (app->rec_flash > 0.02f) {
        rect(r, SCR_X, SCR_Y, SCR_W, SCR_H,
             (SDL_Color){230, 40, 30, 255}, (Uint8)(app->rec_flash * 120.0f));
    }
    if (app->loop_lock_flash > 0.92f) {
        float amt = (app->loop_lock_flash - 0.92f) / 0.28f;
        rect(r, SCR_X, SCR_Y, SCR_W, SCR_H, C_ORANGE, (Uint8)(amt * 110.0f));
    }

    /* Drop punch: white hit, then an orange rim that blooms as it falls off. */
    if (app->viz.drop_flash > 0.02f) {
        float f = app->viz.drop_flash;
        rect(r, SCR_X, SCR_Y, SCR_W, SCR_H, C_BONE, (Uint8)(f * 160.0f));
        Uint8 rim = (Uint8)(f * 230.0f);
        frame(r, SCR_X + 1, SCR_Y + 1, SCR_W - 2, SCR_H - 2, C_ORANGE, rim);
        frame(r, SCR_X + 4, SCR_Y + 4, SCR_W - 8, SCR_H - 8, C_ORANGE, rim / 2);
    }

    draw_scanlines(r);
}
