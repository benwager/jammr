/* Cartridge Studio workspace renderers: Beat, Harmony, Synth, Drums, Mix. */
#include "viz_internal.h"
#include "cart_studio.h"

/* =========================================================================
 * Tab 0: 1 BEAT (6-Lane x 16-Step Visual Sequencer + 4 Pattern Tools)
 * ========================================================================= */

static void draw_beat_cell(SDL_Renderer *r, CartId cid, int row, int step,
                           int cx, int cy, char ch, char sub_ch,
                           bool cursor, bool playhead, bool same_bar) {
    bool group_alt = ((step / 4) & 1) != 0;
    SDL_Color well = group_alt ? (SDL_Color){24, 24, 21, 255} : (SDL_Color){32, 31, 27, 255};
    rect(r, cx, cy, BEAT_CELL_W, BEAT_CELL_H, well, 255);

    if (playhead) {
        rect(r, cx, cy, BEAT_CELL_W, BEAT_CELL_H, C_ORANGE, same_bar ? 52 : 22);
    }

    if (ch == '.') {
        rect(r, cx + BEAT_CELL_W / 2 - 1, cy + BEAT_CELL_H / 2 - 1, 2, 2,
             (step % 4 == 0) ? C_LCD_DIM : C_LCD_FAINT, 255);
    } else if (row <= 3) {
        if (ch == 'o') {
            cap(r, cx + 2, cy + 3, BEAT_CELL_W - 4, BEAT_CELL_H - 6, C_OCHRE);
            rect(r, cx + 6, cy + 7, BEAT_CELL_W - 12, BEAT_CELL_H - 14, C_SCREEN, 255);
            text_vcenter(r, F_SILK, "O", cx + BEAT_CELL_W / 2, cy + BEAT_CELL_H / 2, C_OCHRE, 1);
        } else {
            int bh = BEAT_CELL_H - 6;
            SDL_Color fill = C_BONE;
            if (ch == 'X') { bh = BEAT_CELL_H - 4; fill = C_ORANGE; }
            else if (ch == 'x') { bh = 21; fill = C_BONE; }
            else if (ch == 'h') { bh = 14; fill = mix(C_BONE, C_LCD_DIM, 0.35f); }
            else if (ch == 'g') { bh = 8;  fill = C_LCD_DIM; }
            int by = cy + BEAT_CELL_H - 2 - bh;
            rect(r, cx + 2, by, BEAT_CELL_W - 4, bh, fill, 255);
            if (ch == 'X') hline(r, cx + 3, cx + BEAT_CELL_W - 4, by + 1, C_CHALK, 180);
        }
    } else if (row == 4) {
        bool acc = (ch >= 'A' && ch <= 'Z');
        const char *iv = "1";
        audio_bass_step_info(ch, NULL, NULL, &iv, NULL);
        SDL_Color fill = acc ? C_ORANGE : C_BONE;
        cap(r, cx + 2, cy + 3, BEAT_CELL_W - 4, BEAT_CELL_H - 6, fill);

        const char *wtag = NULL;
        switch (sub_ch) {
        case '1': wtag = "W1"; break;
        case '2': wtag = "W2"; break;
        case '3': wtag = "W3"; break;
        case '4': wtag = "W4"; break;
        case '6': wtag = "W6"; break;
        case 'h': case 'H': wtag = "HD"; break;
        default: break;
        }
        if (wtag) {
            text_vcenter(r, F_SILK, iv, cx + BEAT_CELL_W / 2, cy + 9, C_SCREEN, 1);
            rect(r, cx + 4, cy + 16, BEAT_CELL_W - 8, 10, C_SCREEN, 255);
            text_vcenter(r, F_SILK, wtag, cx + BEAT_CELL_W / 2, cy + 21,
                         (sub_ch == 'h' || sub_ch == 'H') ? C_BONE : C_ORANGE, 1);
        } else {
            text_vcenter(r, F_KEY_S, iv, cx + BEAT_CELL_W / 2, cy + BEAT_CELL_H / 2, C_SCREEN, 1);
        }
    } else {
        char rbuf[16];
        const char *clab = "CH";
        SDL_Color fill = C_OCHRE;
        if (ch == 'H' || ch == 'h') {
            clab = "+8";
            fill = C_CHALK;
        } else if (ch >= '1' && ch <= '7') {
            studio_roman_degree(cid, (int)(ch - '1'), rbuf, sizeof(rbuf));
            clab = rbuf;
            fill = C_BONE;
        }

        char eff_art = sub_ch;
        if (eff_art == '.' && (ch == 'K' || ch == 'k' || ch == 'U' || ch == 'u' ||
                               ch == 'D' || ch == 'd' || ch == 'S' || ch == 's')) {
            eff_art = (char)(ch | 0x20);
        }
        const char *atag = NULL;
        switch (eff_art | 0x20) {
        case 'k': atag = "CP"; break;
        case 'u': atag = "UP"; break;
        case 'd': atag = "DN"; break;
        case 'r': atag = "RL"; break;
        case 's': atag = "SW"; break;
        default: break;
        }

        cap(r, cx + 2, cy + 3, BEAT_CELL_W - 4, BEAT_CELL_H - 6, fill);
        if (atag) {
            text_vcenter(r, F_SILK, clab, cx + BEAT_CELL_W / 2, cy + 9, C_SCREEN, 1);
            rect(r, cx + 4, cy + 16, BEAT_CELL_W - 8, 10, C_SCREEN, 255);
            text_vcenter(r, F_SILK, atag, cx + BEAT_CELL_W / 2, cy + 21,
                         (eff_art == 'k' || eff_art == 'K') ? C_ORANGE : C_CHALK, 1);
        } else {
            FontId cf = strlen(clab) <= 2 ? F_KEY_S : F_SILK;
            text_vcenter(r, cf, clab, cx + BEAT_CELL_W / 2, cy + BEAT_CELL_H / 2, C_SCREEN, 1);
        }
    }

    if (playhead && same_bar) {
        frame(r, cx, cy, BEAT_CELL_W, BEAT_CELL_H, C_ORANGE, 200);
    }
    if (cursor) {
        frame(r, cx - 1, cy - 1, BEAT_CELL_W + 2, BEAT_CELL_H + 2, C_CHALK, 255);
        frame(r, cx, cy, BEAT_CELL_W, BEAT_CELL_H, C_ORANGE, 255);
    }
}

void viz_draw_studio_beat(SDL_Renderer *r, const AppState *app) {
    int active_lane = app->cart_edit_pat_row < BEAT_LANES ? app->cart_edit_pat_row : app->cart_edit_field;
    if (active_lane < 0 || active_lane >= BEAT_LANES) active_lane = 0;
    int bars = studio_lane_bars(app->cart_edit_id, active_lane);
    int cur_bar = app->cart_edit_pat_bar < bars ? app->cart_edit_pat_bar : 0;

    int song_bar = (app->viz.song_step >> 4) % bars;
    int play_step = app->viz.song_step & 15;
    bool playing_now = app->playing && !app->cart_paused;

    int pill_w = bars <= 8 ? 28 : 15;
    int pill_g = bars <= 8 ? 3 : 2;
    for (int b = 0; b < bars; b++) {
        int bx = 26 + b * (pill_w + pill_g);
        bool on = (b == cur_bar);
        bool live_b = playing_now && (b == song_bar);
        rect(r, bx, 74, pill_w, 20, on ? C_ORANGE : C_LCD_FAINT, 255);
        if (live_b && !on) frame(r, bx, 74, pill_w, 20, C_ORANGE, 220);
        char blab[16];
        if (bars <= 8) snprintf(blab, sizeof(blab), "B%d", b + 1);
        else snprintf(blab, sizeof(blab), "%d", b + 1);
        text_vcenter(r, F_SILK, blab, bx + pill_w / 2, 84, on ? C_SCREEN : C_BONE, 1);
    }
    text_vcenter(r, F_SILK, bars > 1 ? "L2 / R2  SWITCH BAR" : "R2  ADD 2ND BAR", 612, 84, C_LCD_DIM, 2);

    for (int s = 0; s < 16; s++) {
        int sx = beat_step_x(s);
        if (s % 4 == 0) {
            char sn[4];
            snprintf(sn, sizeof(sn), "%d", s + 1);
            text_vcenter(r, F_SILK, sn, sx + BEAT_CELL_W / 2, 102,
                         (playing_now && play_step == s) ? C_ORANGE : C_LCD_DIM, 1);
        } else if (playing_now && play_step == s) {
            dot(r, sx + BEAT_CELL_W / 2, 102, 2, C_ORANGE);
        }
    }

    float flashes[BEAT_LANES] = {
        app->viz.drums[DRUM_KICK], app->viz.drums[DRUM_SNARE],
        app->viz.drums[DRUM_HAT],  app->viz.drums[DRUM_CLAP],
        app->viz.bass_energy,      app->viz.chord_flash
    };
    for (int row = 0; row < BEAT_LANES; row++) {
        int ry = beat_lane_y(row);
        int rbars = studio_lane_bars(app->cart_edit_id, row);
        int rbar = cur_bar < rbars ? cur_bar : (cur_bar % rbars);
        bool row_sel = (app->cart_edit_pat_row == row);
        float fl = clampf(flashes[row], 0.0f, 1.0f);

        SDL_Color lbg = row_sel ? mix(C_GRAPHITE_HI, C_ORANGE, 0.35f) : C_LCD_FAINT;
        rect(r, BEAT_LANE_X, ry, BEAT_LANE_W, BEAT_CELL_H, lbg, 255);
        if (row_sel) rect(r, BEAT_LANE_X, ry, 3, BEAT_CELL_H, C_ORANGE, 255);
        if (fl > 0.1f) {
            rect(r, BEAT_LANE_X + BEAT_LANE_W - 4, ry + 3, 2, BEAT_CELL_H - 6,
                 C_ORANGE, (Uint8)(fl * 255.0f));
        }
        if (rbars > 1) {
            text_vcenter(r, F_SILK, studio_lane_name(row), BEAT_LANE_X + 7, ry + 10,
                         row_sel ? C_CHALK : C_BONE, 0);
            char btag[24];
            snprintf(btag, sizeof(btag), "%d/%dB", rbar + 1, rbars);
            text_vcenter(r, F_SILK, btag, BEAT_LANE_X + 7, ry + 22, C_ORANGE, 0);
        } else {
            text_vcenter(r, F_SILK, studio_lane_name(row), BEAT_LANE_X + 7, ry + BEAT_CELL_H / 2,
                         row_sel ? C_CHALK : C_BONE, 0);
        }

        bool same_bar = playing_now && (((app->viz.song_step >> 4) % rbars) == rbar);
        for (int s = 0; s < 16; s++) {
            int cx = beat_step_x(s);
            char ch = studio_lane_step_char(app->cart_edit_id, row, rbar, s);
            char sub = '.';
            if (row == 4) sub = studio_bass_wob_char(app->cart_edit_id, rbar, s);
            else if (row == 5) sub = studio_comp_art_char(app->cart_edit_id, rbar, s);
            bool cur = (app->cart_edit_pat_row == row && app->cart_edit_pat_step == s);
            draw_beat_cell(r, app->cart_edit_id, row, s, cx, ry, ch, sub, cur,
                           playing_now && play_step == s, same_bar);
        }
    }

    char len_lbl[24];
    snprintf(len_lbl, sizeof(len_lbl), "BARS: %dB", bars);
    const char *tools[BEAT_TOOL_COUNT] = {len_lbl, "COPY -> NEXT", "SEED GROOVE", "CLEAR BAR", "SHIFT >>"};
    int sel_tool = app->cart_edit_pat_step % BEAT_TOOL_COUNT;
    if (sel_tool < 0) sel_tool += BEAT_TOOL_COUNT;
    for (int t = 0; t < BEAT_TOOL_COUNT; t++) {
        int tx = beat_tool_x(t);
        bool sel = (app->cart_edit_pat_row == BEAT_LANES && sel_tool == t);
        cap(r, tx, BEAT_TOOLS_Y, BEAT_TOOL_W, BEAT_TOOLS_H, sel ? C_ORANGE : C_GRAPHITE);
        if (sel) frame(r, tx - 1, BEAT_TOOLS_Y - 1, BEAT_TOOL_W + 2, BEAT_TOOLS_H + 2, C_CHALK, 255);
        text_vcenter(r, F_SILK, tools[t], tx + BEAT_TOOL_W / 2, BEAT_TOOLS_Y + BEAT_TOOLS_H / 2,
                     sel ? C_SCREEN : C_BONE, 1);
    }

    rect(r, 26, 364, 586, 58, (SDL_Color){22, 22, 19, 255}, 255);
    frame(r, 26, 364, 586, 58, C_LCD_FAINT, 255);

    char desc[96];
    studio_step_describe(app, desc, sizeof(desc));
    text_vcenter(r, F_LCD_S, desc, 34, 377, C_BONE, 0);

    char cur_ch = '.';
    if (app->cart_edit_pat_row < BEAT_LANES) {
        int rbars = studio_lane_bars(app->cart_edit_id, active_lane);
        cur_ch = studio_lane_step_char(app->cart_edit_id, active_lane, cur_bar % rbars, app->cart_edit_pat_step);
    }
    const char *pal_title = (active_lane == 4) ? "X PITCH:" : (active_lane == 5 ? "X CHORD:" : "X CYCLES:");
    text_vcenter(r, F_SILK, pal_title, 34, 403, C_LCD_DIM, 0);
    int pcnt = studio_palette_count(active_lane);
    int gap = (pcnt >= 8) ? 4 : 5;
    int pw = (504 - (pcnt - 1) * gap) / pcnt;
    for (int i = 0; i < pcnt; i++) {
        char code = '.';
        const char *plab = studio_palette_label(active_lane, i, &code);
        int px = 98 + i * (pw + gap);
        bool match = (cur_ch == code) ||
                     (active_lane >= 4 && code != '.' && cur_ch != '.' && (cur_ch | 0x20) == (code | 0x20));
        rect(r, px, 392, pw, 22, match ? C_ORANGE : C_LCD_FAINT, 255);
        text_vcenter(r, F_SILK, plab, px + pw / 2, 403, match ? C_SCREEN : C_LCD_DIM, 1);
    }
}

/* =========================================================================
 * Tab 1: 2 HARMONY (Scale, 8-Chord Progression & 8-Step Groove Arp)
 * ========================================================================= */

void viz_draw_studio_harmony(SDL_Renderer *r, const AppState *app) {
    int sec = app->cart_edit_col;
    int fld = app->cart_edit_field;
    CartId cid = app->cart_edit_id;

    int bp = studio_bars_per_chord(cid);
    const char *top_titles[4] = {"SCALE", "CHORD PACE", "SESSION KEY", "SONG FORM"};
    char top_vals[4][24];
    snprintf(top_vals[0], sizeof(top_vals[0]), "%s", audio_cart_scale_label(cid));
    if (bp < 0) snprintf(top_vals[1], sizeof(top_vals[1]), "1/2 BAR");
    else snprintf(top_vals[1], sizeof(top_vals[1]), "%d %s", bp, bp == 1 ? "BAR" : "BARS");
    snprintf(top_vals[2], sizeof(top_vals[2]), "KEY OF %s", audio_key_name(app->key));
    snprintf(top_vals[3], sizeof(top_vals[3]), "%s", studio_song_form_label(cid));

    for (int i = 0; i < 4; i++) {
        int cx = 26 + i * 148;
        bool sel = (sec == 0 && fld == i);
        rect(r, cx, HARM_TOP_Y, 142, HARM_TOP_H, sel ? C_GRAPHITE_HI : C_LCD_FAINT, 255);
        frame(r, cx, HARM_TOP_Y, 142, HARM_TOP_H, sel ? C_ORANGE : C_LCD_DIM, 255);
        text_vcenter(r, F_SILK, top_titles[i], cx + 7, HARM_TOP_Y + 9, C_LCD_DIM, 0);
        if (i == 3) {
            text_vcenter(r, F_SILK, "X COPY", cx + 135, HARM_TOP_Y + 9, sel ? C_ORANGE : C_LCD_DIM, 2);
        }
        text_vcenter(r, F_SILK, "<", cx + 7, HARM_TOP_Y + 24, C_ORANGE, 0);
        text_vcenter(r, F_SILK, ">", cx + 135, HARM_TOP_Y + 24, C_ORANGE, 2);
        text_vcenter(r, F_KEY_S, top_vals[i], cx + 71, HARM_TOP_Y + 24, sel ? C_ORANGE : C_BONE, 1);
    }

    text_vcenter(r, F_SILK, "SEC A",   26, HARM_SECA_Y + 19, C_ORANGE, 0);
    text_vcenter(r, F_SILK, "BAR 1-4", 26, HARM_SECA_Y + 32, C_LCD_DIM, 0);
    text_vcenter(r, F_SILK, "SEC B",   26, HARM_SECB_Y + 19, C_OCHRE, 0);
    text_vcenter(r, F_SILK, "BAR 5-8", 26, HARM_SECB_Y + 32, C_LCD_DIM, 0);

    for (int row = 0; row < 2; row++) {
        int cy = (row == 0) ? HARM_SECA_Y : HARM_SECB_Y;
        for (int c = 0; c < 4; c++) {
            int slot8 = row * 4 + c;
            int cx = HARM_CARD_X0 + c * HARM_CARD_DX;
            bool sel = (sec == row + 1 && fld == c);
            bool playing_ch = app->playing && !app->cart_paused && (app->viz.chord_idx == slot8);
            int root = studio_prog_degree(cid, slot8);

            SDL_Color bg = sel ? C_GRAPHITE_HI : (playing_ch ? (SDL_Color){46, 30, 20, 255} : C_LCD_FAINT);
            rect(r, cx, cy, HARM_CARD_W, HARM_CARD_H, bg, 255);
            if (playing_ch) {
                rect(r, cx, cy + HARM_CARD_H - 4, HARM_CARD_W, 4, C_ORANGE, 255);
            }
            frame(r, cx, cy, HARM_CARD_W, HARM_CARD_H,
                  sel ? C_CHALK : (playing_ch ? C_ORANGE : C_LCD_DIM), 255);
            if (sel) frame(r, cx + 1, cy + 1, HARM_CARD_W - 2, HARM_CARD_H - 2, C_ORANGE, 255);

            char slot_lbl[8];
            snprintf(slot_lbl, sizeof(slot_lbl), "%c%d", row == 0 ? 'A' : 'B', c + 1);
            text_vcenter(r, F_SILK, slot_lbl, cx + 7, cy + 10, row == 0 ? C_ORANGE : C_OCHRE, 0);

            char roman[16];
            studio_roman_degree(cid, root, roman, sizeof(roman));
            text_vcenter(r, F_SILK, roman, cx + HARM_CARD_W - 7, cy + 10, C_LCD_DIM, 2);

            char cname[16];
            audio_format_chord_root(cid, app->key, root, cname, sizeof(cname));
            text_vcenter(r, F_LCD_L, cname, cx + HARM_CARD_W / 2, cy + 32,
                         playing_ch ? C_ORANGE : C_BONE, 1);

            if (sel) {
                text_vcenter(r, F_KEY_S, "<", cx + 10, cy + 32, C_ORANGE, 1);
                text_vcenter(r, F_KEY_S, ">", cx + HARM_CARD_W - 10, cy + 32, C_ORANGE, 1);
            }
        }
    }

    hline(r, 26, 612, 238, C_LCD_FAINT, 255);
    text_vcenter(r, F_LCD, "GROOVE ARP PHRASE", 26, 255, C_BONE, 0);
    text_vcenter(r, F_SILK, "A/B STEP PITCH  ·  X REST", 182, 255, C_LCD_DIM, 0);

    cap(r, 440, 244, 172, 22, app->cart_arp_preview ? C_ORANGE : C_GRAPHITE);
    text_vcenter(r, F_SILK, app->cart_arp_preview ? "Y · LIVE ARP: PLAYING" : "Y · AUDITION LIVE ARP",
                 440 + 86, 255, app->cart_arp_preview ? C_SCREEN : C_BONE, 1);

    text(r, F_SILK, "+11", 28, HARM_ARP_Y + 2, C_LCD_DIM, 0);
    text(r, F_SILK, "+7 OCT", 28, HARM_ARP_Y + 38, C_LCD_DIM, 0);
    text(r, F_SILK, "ROOT", 28, HARM_ARP_Y + HARM_ARP_BAR_H - 14, C_LCD_DIM, 0);
    text(r, F_SILK, "REST", 28, HARM_ARP_Y + HARM_ARP_BAR_H + 6, C_LCD_DIM, 0);

    int arp_live_step = (app->cart_arp_preview && app->playing && !app->cart_paused)
                        ? (app->viz.song_step & 7) : -1;

    for (int i = 0; i < 8; i++) {
        int ax = HARM_ARP_X0 + i * HARM_ARP_DX;
        int val = studio_arp_step(cid, i);
        bool sel = (sec == 3 && fld == i);
        bool live = (i == arp_live_step);

        rect(r, ax, HARM_ARP_Y, HARM_ARP_W, HARM_ARP_BAR_H, (SDL_Color){24, 24, 21, 255}, 255);
        rect(r, ax, HARM_ARP_Y + HARM_ARP_BAR_H + 2, HARM_ARP_W, 22,
             val < 0 ? C_GRAPHITE : C_LCD_FAINT, 255);

        if (val >= 0) {
            int bh = 14 + (val * (HARM_ARP_BAR_H - 18)) / 11;
            int by = HARM_ARP_Y + HARM_ARP_BAR_H - bh;
            SDL_Color bc = live ? C_CHALK : ((val == 0 || val == 7) ? C_ORANGE : C_BONE);
            rect(r, ax + 5, by, HARM_ARP_W - 10, bh, bc, 255);

            char deg_lbl[12];
            if (val == 0) snprintf(deg_lbl, sizeof(deg_lbl), "R");
            else if (val == 7) snprintf(deg_lbl, sizeof(deg_lbl), "+8");
            else snprintf(deg_lbl, sizeof(deg_lbl), "+%d", val + 1);
            text_vcenter(r, F_SILK, deg_lbl, ax + HARM_ARP_W / 2, by + 7, C_SCREEN, 1);

            char nn[12];
            int base_root = studio_prog_degree(cid, app->viz.chord_idx);
            audio_format_scale_note(cid, app->key, base_root + val, false, nn, sizeof(nn));
            text_vcenter(r, F_SILK, nn, ax + HARM_ARP_W / 2, HARM_ARP_Y + HARM_ARP_BAR_H + 13,
                         live ? C_ORANGE : C_BONE, 1);
        } else {
            text_vcenter(r, F_SILK, "REST", ax + HARM_ARP_W / 2, HARM_ARP_Y + HARM_ARP_BAR_H / 2, C_LCD_DIM, 1);
            text_vcenter(r, F_SILK, "--", ax + HARM_ARP_W / 2, HARM_ARP_Y + HARM_ARP_BAR_H + 13, C_LCD_DIM, 1);
        }

        if (live) frame(r, ax, HARM_ARP_Y, HARM_ARP_W, HARM_ARP_H, C_ORANGE, 220);
        if (sel) {
            frame(r, ax - 1, HARM_ARP_Y - 1, HARM_ARP_W + 2, HARM_ARP_H + 2, C_CHALK, 255);
            frame(r, ax, HARM_ARP_Y, HARM_ARP_W, HARM_ARP_H, C_ORANGE, 255);
        }
    }
}

/* =========================================================================
 * Single-List Hardware Slider Row + Tabs 2–4 (SYNTH, DRUMS, MIX)
 * ========================================================================= */

static void draw_single_list_row(SDL_Renderer *r, int x, int y, int w, int h,
                                 const StudioParamView *pv, bool sel) {
    int cy = y + h / 2;
    rect(r, x, y, w, h, sel ? (SDL_Color){38, 35, 30, 255} : (SDL_Color){22, 22, 19, 255}, 255);
    if (sel) {
        frame(r, x, y, w, h, C_ORANGE, 255);
        rect(r, x, y, 3, h, C_ORANGE, 255);
    }

    text_vcenter(r, F_SILK, pv->label ? pv->label : "", x + 9, cy, sel ? C_CHALK : C_BONE, 0);

    int bx = x + 144, bw = w - 152;
    if (pv->is_choice) {
        rect(r, bx, cy - 9, bw, 18, sel ? C_GRAPHITE_HI : C_GRAPHITE, 255);
        text_vcenter(r, F_SILK, "<", bx + 6, cy, C_ORANGE, 0);
        text_vcenter(r, F_SILK, ">", bx + bw - 6, cy, C_ORANGE, 2);
        text_vcenter(r, F_SILK, pv->value, bx + bw / 2, cy, sel ? C_ORANGE : C_BONE, 1);
    } else {
        int bar_w = bw - 80;
        int ty = cy - 5, th = 10;
        rect(r, bx, ty, bar_w, th, C_LCD_FAINT, 255);
        if (pv->unity_norm > 0.0f) {
            int ux = bx + (int)roundf(pv->unity_norm * (float)bar_w);
            rect(r, ux, ty - 3, 1, th + 6, C_LCD_DIM, 255);
        }
        int fill_w = (int)roundf(clampf(pv->norm, 0.0f, 1.0f) * (float)bar_w);
        if (fill_w > 0) rect(r, bx, ty, fill_w, th, sel ? C_ORANGE : C_BONE, 255);
        if (pv->unity_norm > 0.0f) {
            int ux = bx + (int)roundf(pv->unity_norm * (float)bar_w);
            rect(r, ux, ty, 1, th, C_SCREEN, 180);
        }
        int kx = bx + fill_w - 2;
        if (kx < bx) kx = bx;
        if (kx > bx + bar_w - 4) kx = bx + bar_w - 4;
        rect(r, kx, ty - 2, 4, th + 4, C_CHALK, 255);
        text_vcenter(r, F_SILK, pv->value, x + w - 7, cy, sel ? C_ORANGE : C_BONE, 2);
    }
}

static void draw_mini_scope(SDL_Renderer *r, const AppState *app, int x, int y, int w, int h) {
    const VizSnapshot *v = &app->viz;
    rect(r, x, y, w, h, (SDL_Color){12, 13, 11, 255}, 255);
    frame(r, x, y, w, h, C_LCD_DIM, 255);
    text(r, F_SILK, "LIVE OUTPUT SCOPE", x + 8, y + 6, C_LCD_DIM, 0);

    int mid = y + h / 2 + 2;
    hline(r, x + 6, x + w - 7, mid, C_LCD_FAINT, 255);
    SDL_Point pts[SCOPE_SAMPLES];
    float amp = (float)(h - 32) * 0.45f;
    for (int i = 0; i < SCOPE_SAMPLES; i++) {
        float s = clampf((v->scope_l[i] + v->scope_r[i]) * 0.5f, -1.0f, 1.0f);
        pts[i].x = x + 6 + (i * (w - 13)) / (SCOPE_SAMPLES - 1);
        pts[i].y = mid - (int)roundf(s * amp);
    }
    set_col(r, C_ORANGE, 235);
    SDL_RenderDrawLines(r, pts, SCOPE_SAMPLES);

    float vul = clampf(v->vu_l, 0.0f, 1.0f);
    float vur = clampf(v->vu_r, 0.0f, 1.0f);
    rect(r, x + 8, y + h - 14, w - 16, 4, C_LCD_FAINT, 255);
    rect(r, x + 8, y + h - 8,  w - 16, 4, C_LCD_FAINT, 255);
    rect(r, x + 8, y + h - 14, (int)((float)(w - 16) * vul), 4, vul > 0.8f ? C_ORANGE : C_BONE, 255);
    rect(r, x + 8, y + h - 8,  (int)((float)(w - 16) * vur), 4, vur > 0.8f ? C_ORANGE : C_BONE, 255);
}

void viz_draw_studio_synth(SDL_Renderer *r, const AppState *app) {
    int cur = app->cart_edit_field;
    if (cur < 0 || cur >= SYNTH_ROW_N) cur = 0;

    StudioParamView active_pv;
    studio_query_synth_row(app, cur, &active_pv);

    for (int row = 0; row < SYNTH_ROW_N; row++) {
        StudioParamView pv;
        studio_query_synth_row(app, row, &pv);
        draw_single_list_row(r, SYNTH_LIST_X, SYNTH_ROW_Y0 + row * SYNTH_ROW_DY,
                             SYNTH_LIST_W, SYNTH_ROW_H, &pv, row == cur);
    }

    rect(r, SYNTH_INFO_X, 75, SYNTH_INFO_W, 118, (SDL_Color){22, 22, 19, 255}, 255);
    frame(r, SYNTH_INFO_X, 75, SYNTH_INFO_W, 118, C_LCD_DIM, 255);

    const char *sec_name = (cur <= 2) ? "GROOVE & LEAD" : (cur <= 7 ? "BASS SYNTH" : "HARMONIC BED");
    text_vcenter(r, F_SILK, sec_name, SYNTH_INFO_X + 10, 88, C_ORANGE, 0);
    text_vcenter(r, F_KEY_S, active_pv.label ? active_pv.label : "", SYNTH_INFO_X + 10, 106, C_BONE, 0);
    text_vcenter(r, F_LCD_L, active_pv.value, SYNTH_INFO_X + 10, 128, C_ORANGE, 0);
    if (active_pv.hint) {
        text_vcenter(r, F_SILK, active_pv.hint, SYNTH_INFO_X + 10, 150, C_LCD_DIM, 0);
    }
    cap(r, SYNTH_INFO_X + 10, 165, SYNTH_INFO_W - 20, 20, C_GRAPHITE);
    text_vcenter(r, F_SILK, active_pv.is_choice ? "PRESS A TO CHANGE" : "PRESS A TO AUDITION",
                 SYNTH_INFO_X + SYNTH_INFO_W / 2, 175, C_BONE, 1);

    draw_mini_scope(r, app, SYNTH_INFO_X, 202, SYNTH_INFO_W, 220);
}

void viz_draw_studio_drums(SDL_Renderer *r, const AppState *app) {
    int cur = app->cart_edit_field;
    if (cur < 0 || cur >= DRUMS_ROW_N) cur = 0;

    StudioParamView active_pv;
    studio_query_drums_row(app, cur, &active_pv);

    for (int row = 0; row < DRUMS_ROW_N; row++) {
        StudioParamView pv;
        studio_query_drums_row(app, row, &pv);
        draw_single_list_row(r, DRUMS_LIST_X, DRUMS_ROW_Y0 + row * DRUMS_ROW_DY,
                             DRUMS_LIST_W, DRUMS_ROW_H, &pv, row == cur);
    }

    bool solo_d = (app->cart_solo_stem == 3);
    cap(r, DRUMS_INFO_X, 78, DRUMS_INFO_W, 38, solo_d ? C_ORANGE : C_GRAPHITE);
    text_vcenter(r, F_KEY_S, solo_d ? "SOLO DRUMS: ON" : "FULL BAND PLAYING",
                 DRUMS_INFO_X + DRUMS_INFO_W / 2, 90, solo_d ? C_SCREEN : C_BONE, 1);
    text_vcenter(r, F_SILK, "PRESS Y TO TOGGLE DRUM SOLO",
                 DRUMS_INFO_X + DRUMS_INFO_W / 2, 105, solo_d ? C_SCREEN : mix(C_BONE, C_GRAPHITE, 0.38f), 1);

    rect(r, DRUMS_INFO_X, 124, DRUMS_INFO_W, 156, (SDL_Color){22, 22, 19, 255}, 255);
    frame(r, DRUMS_INFO_X, 124, DRUMS_INFO_W, 156, C_LCD_DIM, 255);
    text_vcenter(r, F_SILK, "LIVE KIT ACTIVITY", DRUMS_INFO_X + 10, 137, C_LCD_DIM, 0);

    static const char *DN[4] = {"KICK", "SNARE", "HI-HAT", "CLAP"};
    for (int d = 0; d < 4; d++) {
        int my = 152 + d * 31;
        float lvl = clampf(app->viz.drums[d], 0.0f, 1.0f);
        text_vcenter(r, F_SILK, DN[d], DRUMS_INFO_X + 10, my + 9, lvl > 0.25f ? C_ORANGE : C_BONE, 0);
        int mx = DRUMS_INFO_X + 62, mw = DRUMS_INFO_W - 72;
        rect(r, mx, my + 2, mw, 14, C_LCD_FAINT, 255);
        int fw = (int)roundf(lvl * (float)mw);
        if (fw > 0) rect(r, mx, my + 2, fw, 14, d == 0 ? C_ORANGE : C_BONE, 255);
    }

    rect(r, DRUMS_INFO_X, 290, DRUMS_INFO_W, 130, (SDL_Color){22, 22, 19, 255}, 255);
    frame(r, DRUMS_INFO_X, 290, DRUMS_INFO_W, 130, C_LCD_DIM, 255);
    text_vcenter(r, F_SILK, "SELECTED PARAMETER", DRUMS_INFO_X + 10, 303, C_ORANGE, 0);
    text_vcenter(r, F_KEY_S, active_pv.label ? active_pv.label : "", DRUMS_INFO_X + 10, 322, C_BONE, 0);
    text_vcenter(r, F_LCD_L, active_pv.value, DRUMS_INFO_X + 10, 345, C_ORANGE, 0);
    if (active_pv.hint) {
        text_vcenter(r, F_SILK, active_pv.hint, DRUMS_INFO_X + 10, 368, C_LCD_DIM, 0);
    }
    cap(r, DRUMS_INFO_X + 10, 388, DRUMS_INFO_W - 20, 22, C_GRAPHITE);
    const char *act_lbl = (cur == 1 || cur == 2) ? "PRESS X TO TEST TURNAROUND"
                        : (cur == 3 ? "PRESS X TO TEST DROP IMPACT"
                        : (active_pv.is_choice ? "PRESS A TO CHANGE" : "PRESS A TO HIT DRUM"));
    text_vcenter(r, F_SILK, act_lbl, DRUMS_INFO_X + DRUMS_INFO_W / 2, 399, C_BONE, 1);
}

void viz_draw_studio_mix(SDL_Renderer *r, const AppState *app) {
    int cur = app->cart_edit_field;
    if (cur < 0 || cur >= MIX_ROW_N) cur = 0;

    StudioParamView active_pv;
    studio_query_mix_row(app, cur, &active_pv);

    for (int row = 0; row < MIX_ROW_N; row++) {
        StudioParamView pv;
        studio_query_mix_row(app, row, &pv);
        draw_single_list_row(r, MIX_LIST_X, MIX_ROW_Y0 + row * MIX_ROW_DY,
                             MIX_LIST_W, MIX_ROW_H, &pv, row == cur);
    }

    int solo = app->cart_solo_stem;
    static const char *SOLO_LBL[5] = {
        "FULL MIX PLAYING", "SOLO: CHORDS / PAD", "SOLO: BASSLINE", "SOLO: DRUM KIT", "SOLO: LEAD SYNTH"
    };
    cap(r, MIX_INFO_X, 78, MIX_INFO_W, 38, solo > 0 ? C_ORANGE : C_GRAPHITE);
    text_vcenter(r, F_KEY_S, SOLO_LBL[(solo >= 0 && solo <= 4) ? solo : 0],
                 MIX_INFO_X + MIX_INFO_W / 2, 90, solo > 0 ? C_SCREEN : C_BONE, 1);
    text_vcenter(r, F_SILK, solo > 0 ? "PRESS Y FOR FULL MIX" : "PRESS Y TO SOLO STEM",
                 MIX_INFO_X + MIX_INFO_W / 2, 105, solo > 0 ? C_SCREEN : mix(C_BONE, C_GRAPHITE, 0.38f), 1);

    rect(r, MIX_INFO_X, 124, MIX_INFO_W, 156, (SDL_Color){22, 22, 19, 255}, 255);
    frame(r, MIX_INFO_X, 124, MIX_INFO_W, 156, C_LCD_DIM, 255);
    text_vcenter(r, F_SILK, "LIVE STEM BALANCE", MIX_INFO_X + 10, 137, C_LCD_DIM, 0);

    static const char *SN[4] = {"CHORDS", "BASS", "DRUMS", "LEAD"};
    for (int s = 0; s < 4; s++) {
        int my = 152 + s * 31;
        float lvl = clampf(app->viz.stem_vu[s], 0.0f, 1.0f);
        bool muted = (solo > 0 && solo != s + 1);
        bool focus = (cur == s);
        SDL_Color lc = muted ? C_LCD_DIM : (focus ? C_ORANGE : C_BONE);
        text_vcenter(r, F_SILK, SN[s], MIX_INFO_X + 10, my + 9, lc, 0);
        int mx = MIX_INFO_X + 62, mw = MIX_INFO_W - 72;
        rect(r, mx, my + 2, mw, 14, C_LCD_FAINT, 255);
        int fw = (int)roundf(lvl * (float)mw);
        if (fw > 0 && !muted) {
            rect(r, mx, my + 2, fw, 14, (s == 0 || focus) ? C_ORANGE : C_BONE, 255);
        }
    }

    rect(r, MIX_INFO_X, 290, MIX_INFO_W, 130, (SDL_Color){22, 22, 19, 255}, 255);
    frame(r, MIX_INFO_X, 290, MIX_INFO_W, 130, C_LCD_DIM, 255);
    text_vcenter(r, F_SILK, cur <= 3 ? "100% = UNITY  ·  200% = +6DB" : "MASTER BUS",
                 MIX_INFO_X + 10, 303, C_ORANGE, 0);
    text_vcenter(r, F_KEY_S, active_pv.label ? active_pv.label : "", MIX_INFO_X + 10, 322, C_BONE, 0);
    text_vcenter(r, F_LCD_L, active_pv.value, MIX_INFO_X + 10, 345, C_ORANGE, 0);
    if (active_pv.hint) {
        text_vcenter(r, F_SILK, active_pv.hint, MIX_INFO_X + 10, 368, C_LCD_DIM, 0);
    }
    cap(r, MIX_INFO_X + 10, 388, MIX_INFO_W - 20, 22, C_GRAPHITE);
    text_vcenter(r, F_SILK, cur <= 3 ? "X RESET 100%  ·  A AUDITION" : "X RESET DEFAULT  ·  A AUDITION",
                 MIX_INFO_X + MIX_INFO_W / 2, 399, C_BONE, 1);
}
