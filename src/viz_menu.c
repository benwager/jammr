/* Settings and clear-loop LCD screens, plus their hit tests. */
#include "viz_internal.h"

#include <stdio.h>
#include <string.h>


int viz_hit_test_menu(const AppState *app, int mx, int my) {
    if (mx < SCR_X || mx >= SCR_X + SCR_W || my < SCR_Y || my >= SCR_Y + SCR_H) return -1;
    if (mx >= SCR_X + MENU_INDEX_W) return MENU_COUNT;
    if (my < MENU_ROW_Y) return -1;
    int vis = (my - MENU_ROW_Y) / MENU_ROW_H;
    if (vis < 0 || vis >= MENU_VISIBLE_ROWS) return -1;
    int scroll = app ? app->menu_scroll : 0;
    if (scroll < 0) scroll = 0;
    int row = scroll + vis;
    return row < MENU_COUNT ? row : -1;
}


int viz_hit_test_clear(int mx, int my) {
    if (mx < SCR_X || mx >= SCR_X + SCR_W || my < CLEAR_LIST_Y) return -1;
    int row = (my - CLEAR_LIST_Y) / CLEAR_ROW_H;
    return (row >= 0 && row < LOOPPART_COUNT) ? row : -1;
}

void draw_clear_menu_display(SDL_Renderer *r, const AppState *app) {
    draw_display_frame(r);
    const VizSnapshot *v = &app->viz;
    int x = SCR_X + 8;
    int rx = SCR_X + SCR_W - 10;

    text_vcenter(r, F_LCD_L, "CLEAR LOOP", x, SCR_Y + 14, C_BONE, 0);
    char hint[64];
    snprintf(hint, sizeof(hint), "A CLEAR   X UNDO %d   B CLOSE", v->undo_depth);
    text_vcenter(r, F_LCD_S, hint, rx, SCR_Y + 14, C_LCD_DIM, 2);
    hline(r, SCR_X + 6, SCR_X + SCR_W - 7, SCR_Y + 27, C_LCD_FAINT, 255);

    int sel = app->clear_part;
    if (sel < 0 || sel >= LOOPPART_COUNT) sel = 0;
    for (int i = 0; i < LOOPPART_COUNT; i++) {
        int y = CLEAR_LIST_Y + i * CLEAR_ROW_H;
        int cy = y + (CLEAR_ROW_H - 1) / 2;
        bool on = i == sel;
        bool has = loop_part_has(v, (LoopPart)i);
        if (on) rect(r, SCR_X + 4, y, SCR_W - 8, CLEAR_ROW_H - 1, C_ORANGE, 255);
        SDL_Color fg = on ? C_SCREEN : (has ? C_BONE : C_LCD_DIM);
        text_vcenter(r, F_LCD_S, audio_loop_part_name((LoopPart)i), x + 4, cy, fg, 0);
        if (has) text_vcenter(r, F_LCD_S, on ? "A = CLEAR" : "HAS", rx, cy, fg, 2);
    }
    draw_scanlines(r);
}

static void menu_words(const AppState *app, int item, char *value, int vn, char *detail, int dn) {
    value[0] = detail[0] = '\0';
    switch (item) {
    case MENU_PADS:
        if (app->pad_mode == PADMODE_DRUMKIT) {
            snprintf(value, vn, "DRUM KIT");
            snprintf(detail, dn, "HAT    SNARE    CLAP    KICK");
        } else if (app->pad_mode == PADMODE_FX) {
            snprintf(value, vn, "FX");
            snprintf(detail, dn, "SIREN    REWIND    HORN    LASER");
        } else {
            snprintf(value, vn, "PERFORM");
            snprintf(detail, dn, "ROLL    BREAK    CHORD    808");
        }
        break;
    case MENU_DPAD:
        if (app->dpad_mode == DPAD_BASS) {
            snprintf(value, vn, "BASS");
            snprintf(detail, dn, "YOU PLAY IT");
        } else if (app->dpad_mode == DPAD_CHORDS) {
            snprintf(value, vn, "CHORDS");
            snprintf(detail, dn, "ONE EACH WAY");
        } else {
            snprintf(value, vn, "LEAD");
            snprintf(detail, dn, "THE MELODY");
        }
        break;
    case MENU_SHOULDERS:
        if (app->shoulder_mode == SHOULDER_DJ) {
            snprintf(value, vn, "DJ");
            snprintf(detail, dn, "KILL    ECHO    BUILD    SWEEP");
        } else if (app->shoulder_mode == SHOULDER_EXPRESS) {
            snprintf(value, vn, "EXPRESS");
            if (app->dpad_mode == DPAD_BASS)
                snprintf(detail, dn, "BEND    VIBRATO    OCTAVE+    GATE");
            else if (app->dpad_mode == DPAD_CHORDS)
                snprintf(detail, dn, "BEND    VIBRATO    ADD 9TH    GATE");
            else
                snprintf(detail, dn, "BEND    VIBRATO    HARMONY    GATE");
        } else {
            snprintf(value, vn, "FX");
            snprintf(detail, dn, "OCTAVE    ARP    BUILD    FILTER");
        }
        break;
    case MENU_BACKING:
        if (app->backing == BACKING_DRUMS) {
            snprintf(value, vn, "BEAT");
            snprintf(detail, dn, "DRUMS");
        } else if (app->backing == BACKING_SOLO) {
            snprintf(value, vn, "SOLO");
            snprintf(detail, dn, "JUST YOU");
        } else {
            snprintf(value, vn, "BAND");
            snprintf(detail, dn, "DRUMS    BASS    CHORDS");
        }
        break;
    case MENU_KEY:
        snprintf(value, vn, "%s", audio_key_name(app->key));
        snprintf(detail, dn, "12 CHROMATIC SEMITONES");
        break;
    case MENU_TEMPO: {
        float def_bpm = audio_cart_bpm(app->cart_id);
        snprintf(value, vn, "%d BPM", (int)roundf(app->bpm));
        if (fabsf(app->bpm - def_bpm) < 0.4f) snprintf(detail, dn, "A TAP TEMPO    CART DEFAULT");
        else snprintf(detail, dn, "A TAP TEMPO    X RESET (%d)", (int)roundf(def_bpm));
        break;
    }
    case MENU_VOLUME: {
        float vol = app->master_muted ? 0.0f : (app->master_vol > 0.0f ? app->master_vol : 1.0f);
        if (app->master_muted) snprintf(value, vn, "MUTE");
        else snprintf(value, vn, "%d%%", (int)roundf(vol * 100.0f));
        snprintf(detail, dn, "MASTER OUTPUT    X = 100%%");
        break;
    }
    case MENU_CART:
        snprintf(value, vn, "%s %s", audio_cart_tag(app->cart_id), audio_cart_code(app->cart_id));
        snprintf(detail, dn, "%s     %d BPM", audio_cart_name(app->cart_id), (int)roundf(app->bpm));
        break;
    case MENU_SYNTH:
        if (app->dpad_mode == DPAD_BASS) {
            snprintf(value, vn, "%s", audio_bass_style_name_for(app->viz.pbass_style));
            snprintf(detail, dn, "D-PAD BASS ENGINE   (L1 TAP)");
        } else if (app->dpad_mode == DPAD_CHORDS) {
            snprintf(value, vn, "%s", audio_chord_style_name_for(app->viz.chord_style));
            snprintf(detail, dn, "D-PAD CHORD COLOUR   (L1 TAP)");
        } else {
            snprintf(value, vn, "%s", audio_synth_name(app->synth_engine));
            snprintf(detail, dn, "%s", audio_synth_desc(app->synth_engine));
        }
        break;
    case MENU_LOOP_LEN: {
        int lb = (app->loop_bars == 2 || app->loop_bars == 8) ? app->loop_bars : 4;
        snprintf(value, vn, "%d BARS", lb);
        snprintf(detail, dn, "%d STEPS    TILES WHEN GROWN", lb * 16);
        break;
    }
    case MENU_LOOP_SYNC:
        snprintf(value, vn, app->loop_count_in ? "COUNT-IN" : "INSTANT");
        snprintf(detail, dn, app->loop_count_in ? "ARMS FOR NEXT BARLINE" : "RECORDS IMMEDIATELY");
        break;
    case MENU_METRONOME:
        snprintf(value, vn, "%s", audio_metronome_name(app->metronome));
        if (app->metronome == METRO_SOLO) snprintf(detail, dn, "CLICKS IN SOLO BACKING");
        else if (app->metronome == METRO_REC) snprintf(detail, dn, "CLICKS WHILE RECORDING");
        else if (app->metronome == METRO_ON) snprintf(detail, dn, "QUARTER-NOTE WOODBLOCK");
        else snprintf(detail, dn, "SILENT");
        break;
    case MENU_CLEAR:
        snprintf(value, vn, "LANES");
        snprintf(detail, dn, "A OPENS THE LIST");
        break;
    case MENU_MANAGE_CARTS:
        snprintf(value, vn, "DECK");
        snprintf(detail, dn, "A OPENS THE DECK");
        break;
    case MENU_QUIT:
        if (app->quit_arm > 0.0f) {
            snprintf(value, vn, "SURE?");
            snprintf(detail, dn, "A EXITS");
        } else {
            snprintf(value, vn, "QUIT");
            snprintf(detail, dn, "A ASKS FIRST");
        }
        break;
    default:
        snprintf(value, vn, "CLOSE");
        snprintf(detail, dn, "B LEAVES");
        break;
    }
}

void draw_menu_display(SDL_Renderer *r, const AppState *app) {
    draw_display_frame(r);
    int x = SCR_X + 10;
    int sel = app->menu_sel;
    if (sel < 0 || sel >= MENU_COUNT) sel = 0;

    int scroll = app->menu_scroll;
    if (scroll > sel) scroll = sel;
    if (sel >= scroll + MENU_VISIBLE_ROWS) scroll = sel - MENU_VISIBLE_ROWS + 1;
    int max_sc = MENU_COUNT - MENU_VISIBLE_ROWS;
    if (max_sc < 0) max_sc = 0;
    if (scroll > max_sc) scroll = max_sc;
    if (scroll < 0) scroll = 0;

    text_vcenter(r, F_LCD_L, "MENU", x, SCR_Y + 11, C_BONE, 0);
    const char *hint = "LEFT/RIGHT OR A CHANGES   B CLOSE";
    if (sel == MENU_CLEAR) hint = "A OPENS THE LIST   B CLOSE";
    else if (sel == MENU_MANAGE_CARTS) hint = "A OPENS THE DECK   B CLOSE";
    else if (sel == MENU_TEMPO) hint = "L/R NUDGE   A TAP   X RESET   B CLOSE";
    else if (sel == MENU_VOLUME) hint = "L/R LEVEL   X 100%   B CLOSE";
    else if (sel == MENU_QUIT) hint = app->quit_arm > 0.0f ? "A EXITS   B CANCELS" : "A ASKS FIRST   B CLOSE";
    else if (sel == MENU_CLOSE) hint = "A OR B CLOSES";
    text_vcenter(r, F_LCD_S, hint, SCR_X + SCR_W - 10, SCR_Y + 11, C_LCD_DIM, 2);
    hline(r, SCR_X + 6, SCR_X + SCR_W - 7, SCR_Y + 20, C_LCD_FAINT, 255);
    rect(r, SCR_X + MENU_INDEX_W, SCR_Y + 22, 1, SCR_H - 25, C_LCD_FAINT, 255);

    static const char *LABELS[MENU_COUNT] = {
        "CARTRIDGE", "CART EDIT", "SYNTH", "KEY", "TEMPO", "BACKING", "VOLUME",
        "D-PAD", "PADS", "SHOULDERS", "CLEAR", "LOOP LEN", "REC MODE", "CLICK",
        "QUIT", "CLOSE"
    };
    for (int vis = 0; vis < MENU_VISIBLE_ROWS; vis++) {
        int i = scroll + vis;
        if (i >= MENU_COUNT) break;
        int y = MENU_ROW_Y + vis * MENU_ROW_H;
        int cy = y + (MENU_ROW_H - 1) / 2;
        bool on = i == sel;
        const char *lbl = LABELS[i];
        if (i == MENU_SYNTH) {
            if (app->dpad_mode == DPAD_BASS) lbl = "BASS TONE";
            else if (app->dpad_mode == DPAD_CHORDS) lbl = "CHORD TONE";
        }
        if (on) rect(r, SCR_X + 5, y, MENU_INDEX_W - 14, MENU_ROW_H - 1, C_ORANGE, 255);
        text_vcenter(r, F_LCD, lbl, x + 2, cy, on ? C_SCREEN : C_BONE, 0);
    }
    if (MENU_COUNT > MENU_VISIBLE_ROWS) {
        int trk_x = SCR_X + MENU_INDEX_W - 5;
        int trk_y = MENU_ROW_Y;
        int trk_h = MENU_VISIBLE_ROWS * MENU_ROW_H - 2;
        rect(r, trk_x, trk_y, 2, trk_h, C_LCD_FAINT, 255);
        int th = (trk_h * MENU_VISIBLE_ROWS) / MENU_COUNT;
        if (th < 18) th = 18;
        int ty = trk_y + ((trk_h - th) * scroll) / max_sc;
        rect(r, trk_x, ty, 2, th, C_ORANGE, 220);
    }

    char value[48], detail[64];
    menu_words(app, sel, value, sizeof(value), detail, sizeof(detail));
    int cx = SCR_X + MENU_INDEX_W + (SCR_W - MENU_INDEX_W) / 2;
    int cy = SCR_Y + 90;
    bool cycle = sel != MENU_CLOSE && sel != MENU_QUIT && sel != MENU_MANAGE_CARTS && sel != MENU_CLEAR;
    if (cycle) {
        text_vcenter(r, F_LCD_L, "<", SCR_X + MENU_INDEX_W + 20, cy, C_ORANGE, 1);
        text_vcenter(r, F_LCD_L, ">", SCR_X + SCR_W - 22, cy, C_ORANGE, 1);
    }
    FontId face = strlen(value) <= 2 ? F_HERO : F_VALUE;
    text_vcenter(r, face, value, cx, cy, C_BONE, 1);
    if (detail[0]) text_vcenter(r, F_LCD, detail, cx, cy + 32, C_BONE, 1);

    draw_scanlines(r);
}
