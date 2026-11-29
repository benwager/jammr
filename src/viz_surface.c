/* Chassis, note ring, shoulders, and face pads. */
#include "viz_internal.h"

/* =========================================================================
 * Chassis
 * ========================================================================= */

static void draw_screw(SDL_Renderer *r, int cx, int cy) {
    dot(r, cx, cy, 5, C_SEAM);
    dot(r, cx, cy, 4, C_CHASSIS_HI);
    set_col(r, C_INK_DIM, 255);
    SDL_RenderDrawLine(r, cx - 3, cy + 1, cx + 3, cy - 1);
}

static void draw_led(SDL_Renderer *r, int cx, int cy, bool on, SDL_Color lit) {
    dot(r, cx, cy, 4, C_SEAM);
    dot(r, cx, cy, 3, on ? lit : C_LED_OFF);
    if (on) rect(r, cx - 1, cy - 2, 2, 1, C_CHALK, 200);
}

void draw_chassis_surface(SDL_Renderer *r, int top_seam_y, int bot_seam_y) {
    rect(r, 0, 0, SCREEN_W, SCREEN_H, C_CHASSIS, 255);
    /* fine horizontal grain, like bead-blasted aluminium */
    for (int y = 1; y < SCREEN_H; y += 3) {
        hline(r, 0, SCREEN_W, y, ((y * 7) % 5 == 0) ? C_CHASSIS_LO : C_CHASSIS_HI, 60);
    }
    if (top_seam_y > 0) {
        hline(r, 0, SCREEN_W, top_seam_y, C_SEAM, 255);
        hline(r, 0, SCREEN_W, top_seam_y + 1, C_CHASSIS_HI, 255);
    }
    if (bot_seam_y > 0) {
        hline(r, 0, SCREEN_W, bot_seam_y, C_SEAM, 255);
        hline(r, 0, SCREEN_W, bot_seam_y + 1, C_CHASSIS_HI, 255);
    }

    draw_screw(r, 8, 8);
    draw_screw(r, SCREEN_W - 9, 8);
    draw_screw(r, 8, SCREEN_H - 9);
    draw_screw(r, SCREEN_W - 9, SCREEN_H - 9);
}

void draw_chassis(SDL_Renderer *r, const AppState *app) {
    draw_chassis_surface(r, 238, 448);

    /* brand strip */
    int bw = text_vcenter(r, F_BRAND, "JAMMR", 22, 20, C_INK, 0);
    text_vcenter(r, F_SILK, "POCKET JAM STATION", 22 + bw + 12, 21, C_INK_DIM, 0);

    bool loop_led = app->viz.loop_has_data;
    if (app->loop_lock_flash > 0.0f)
        loop_led = fmodf(app->loop_lock_flash * 12.0f, 1.0f) < 0.5f;
    bool rec_led = app->viz.loop_rec_live;
    if (app->loop_rec_armed) rec_led = fmodf(g_t * 6.0f, 1.0f) < 0.5f;
    struct { const char *label; bool on; SDL_Color c; } leds[4] = {
        {"PLAY", app->playing && fmodf(app->viz.beat_phase, 1.0f) < 0.25f, C_ORANGE},
        {"ARP",  app->arp_on || app->arp_latched, C_ORANGE},
        {"LOOP", loop_led, C_ORANGE},
        {"REC",  rec_led, (SDL_Color){230, 40, 30, 255}},
    };
    int x = 392;
    for (int i = 0; i < 4; i++) {
        draw_led(r, x, 20, leds[i].on, leds[i].c);
        text_vcenter(r, F_SILK, leds[i].label, x + 8, 20, C_INK, 0);
        x += 58;
    }
}

/* =========================================================================
 * Control surface
 * ========================================================================= */

static void draw_key(SDL_Renderer *r, const SDL_Rect *rc, bool pressed, bool lit_led, float glow,
                     const char *label, FontId f, SDL_Color body, SDL_Color ink, SDL_Color press_col) {
    int dy = pressed ? 2 : 0;
    cap(r, rc->x - 1, rc->y - 1, rc->w + 2, rc->h + 4, C_SEAM);
    if (!pressed) cap(r, rc->x, rc->y + 2, rc->w, rc->h, C_SHADOW);
    SDL_Color b = pressed ? press_col : mix(body, press_col, glow * 0.48f);
    cap(r, rc->x, rc->y + dy, rc->w, rc->h, b);
    if (!pressed) hline(r, rc->x + 2, rc->x + rc->w - 3, rc->y + 1, C_CHALK, 145);
    SDL_Color tc = pressed ? C_SCREEN : ink;
    text_vcenter(r, f, label, rc->x + rc->w / 2, rc->y + dy + rc->h / 2, tc, 1);
    (void)lit_led;
}

static void ring_band(SDL_Renderer *r, int cx, int cy, int r0, int r1, SDL_Color c) {
    set_col(r, c, 255);
    float ro2 = ((float)r1 + 0.42f) * ((float)r1 + 0.42f);
    float ri2 = ((float)r0 + 0.42f) * ((float)r0 + 0.42f);
    for (int dy = -r1; dy <= r1; dy++) {
        float d2 = (float)(dy * dy);
        if (d2 >= ro2) continue;
        int outer = (int)floorf(sqrtf(ro2 - d2));
        if (d2 >= ri2) {
            /* Top and bottom caps of the ring have no inner hole: draw the full chord */
            SDL_RenderDrawLine(r, cx - outer, cy + dy, cx + outer, cy + dy);
        } else {
            int inner = (int)floorf(sqrtf(ri2 - d2)) + 1;
            if (inner <= outer) {
                SDL_RenderDrawLine(r, cx - outer, cy + dy, cx - inner, cy + dy);
                SDL_RenderDrawLine(r, cx + inner, cy + dy, cx + outer, cy + dy);
            }
        }
    }
}

static void draw_circle_well(SDL_Renderer *r, int cx, int cy, int rad) {
    dot(r, cx, cy, rad, C_SEAM);
    dot(r, cx, cy, rad - 1, C_CHASSIS_LO);
}

static void draw_well(SDL_Renderer *r, int x, int y, int w, int h) {
    rect(r, x, y, w, h, C_CHASSIS_LO, 255);
    frame(r, x, y, w, h, C_SEAM, 255);
    hline(r, x + 1, x + w - 2, y + 1, C_SHADOW, 90);
    hline(r, x + 1, x + w - 2, y + h - 2, C_CHASSIS_HI, 120);
}

void draw_note_ring(SDL_Renderer *r, const AppState *app, const InputState *in, int held_deg) {
    const VizSnapshot *v = &app->viz;
    static const char *RING_TITLE[DPAD_COUNT] = {"D-PAD  ·  LEAD", "D-PAD  ·  BASSLINE", "D-PAD  ·  CHORDS"};
    static const char *RING_SUB[DPAD_COUNT]   = {"8-WAY SCALE", "YOU PLAY BASS", "8 DIATONIC CHORDS"};
    text_vcenter(r, F_SILK, RING_TITLE[app->dpad_mode], RING_CX, 249, C_INK, 1);
    text_vcenter(r, F_SILK, RING_SUB[app->dpad_mode],   RING_CX, 260, C_INK_DIM, 1);

    /* Clean circular machined well (y=270..438, matching Shoulder bay) + compass groove */
    draw_circle_well(r, RING_CX, RING_CY, 84);
    ring_band(r, RING_CX, RING_CY, RING_R - 1, RING_R, C_SEAM);

    static const float ANG[8] = {90.0f, 135.0f, 180.0f, 225.0f, 270.0f, 315.0f, 0.0f, 45.0f};
    for (int d = 0; d < 8; d++) {
        SDL_Rect rc;
        key_rect(d, &rc);
        char name[12];
        audio_dpad_label_cart_ex(app->dpad_mode, app->cart_id, app->synth_engine, app->key, d, app->octave_up, name);
        bool pressed = (d == held_deg);
        float glow = clampf(v->notes[d], 0.0f, 1.0f);
        bool chord_tone = (v->chord_tone_mask >> d) & 1u;
        if (chord_tone) glow = fmaxf(glow, 0.25f + 0.20f * (0.5f + 0.5f * sinf(g_t * 6.0f + (float)d)));
        bool cardinal = (d % 2) == 0;
        int nlen = (int)strlen(name);
        FontId kf = nlen >= 5 ? F_SILK : ((cardinal && nlen <= 2) ? F_KEY : F_KEY_S);
        SDL_Color body = cardinal ? C_CHALK : C_KEYCAP;
        draw_key(r, &rc, pressed, chord_tone, glow, name, kf, body, C_INK, C_ORANGE);

        /* Recessed hardware LED on the outer circular rim */
        float rad_a = ANG[d] * (PI_F / 180.0f);
        int lx = RING_CX + (int)roundf(cosf(rad_a) * 76.5f);
        int ly = RING_CY + (int)roundf(sinf(rad_a) * 76.5f);
        bool lit = pressed || chord_tone || glow > 0.30f;
        dot(r, lx, ly, 3, C_SEAM);
        dot(r, lx, ly, 2, lit ? C_ORANGE : C_LED_OFF);
        if (pressed || glow > 0.45f) rect(r, lx - 1, ly - 1, 2, 1, C_CHALK, 200);
    }

    int sw = 46, sh = 26;
    int sx = RING_CX - sw / 2, sy = RING_CY - sh / 2;
    cap(r, sx - 2, sy - 2, sw + 4, sh + 4, C_BEZEL);
    rect(r, sx, sy, sw, sh, C_SCREEN, 255);
    if (v->active_note >= 0)
        frame(r, sx - 1, sy - 1, sw + 2, sh + 2, C_ORANGE, 220);
    char nn[12] = "--";
    if (app->dpad_mode == DPAD_CHORDS) {
        if (v->active_note >= 0) {
            audio_dpad_label_cart_ex(DPAD_CHORDS, app->cart_id, app->synth_engine, app->key, v->active_note, false, nn);
        }
    } else if (v->active_note >= 0 && v->active_midi > 0) {
        audio_midi_note_name_key(app->key, v->active_midi, nn);
    }
    FontId nf = strlen(nn) >= 5 ? F_SILK : F_KEY;
    text_vcenter(r, nf, nn, RING_CX, RING_CY - 5, v->active_note >= 0 ? C_ORANGE : C_LCD_DIM, 1);
    static const char *MODE_SUB[DPAD_COUNT] = {"LEAD", "BASS", "CHORD"};
    const char *sub = app->octave_up ? "OCT+" : MODE_SUB[app->dpad_mode];
    if (app->arp_on || app->arp_latched) sub = audio_arp_name(app->arp_mode);
    text_vcenter(r, F_SILK, sub, RING_CX, RING_CY + 7, (app->arp_on || app->arp_latched) ? C_ORANGE : C_LCD_DIM, 1);

    (void)in;
}

void draw_fkeys(SDL_Renderer *r, const AppState *app, const InputState *in) {
    const Performance *p = &app->perf;
    char l1_tap[20];
    if (app->dpad_mode == DPAD_BASS) {
        snprintf(l1_tap, sizeof(l1_tap), "TAP: %s", audio_bass_style_name_for(app->viz.pbass_style));
    } else if (app->dpad_mode == DPAD_CHORDS) {
        snprintf(l1_tap, sizeof(l1_tap), "TAP: %s", audio_chord_style_name_for(app->viz.chord_style));
    } else {
        snprintf(l1_tap, sizeof(l1_tap), "TAP: SYNTH");
    }
    struct {
        const char *tag; const char *name; const char *sub; bool held; bool led; bool right_side;
    } keys[4] = {
        {"L1", "OCTAVE", l1_tap,     in->down[BTN_L1], p->octave_up, false},
        {"L2", "BUILD",  "GO: DROP", in->down[BTN_L2], p->build || p->tape_stop, false},
        {"R1", "ARP",    app->arp_latched ? audio_arp_name(app->arp_mode) : "TAP: LATCH", in->down[BTN_R1],
            p->arp_on || app->arp_latched, true},
        {"R2", "FILTER", "HOLD: OPEN", in->down[BTN_R2], p->filter_open || p->tape_stop, true},
    };
    const char *title = "SHOULDERS  ·  FX";
    const char *sub_hdr = "L2 + R2 = TAPE STOP";
    if (app->shoulder_mode == SHOULDER_DJ) {
        title = "SHOULDERS  ·  DJ";
        keys[0].name = "KILL LO"; keys[0].sub = l1_tap; keys[0].led = p->kill_low;
        keys[2].name = "ECHO";    keys[2].sub = app->arp_latched ? audio_arp_name(app->arp_mode) : "TAP: ARP"; keys[2].led = p->echo_throw;
        keys[3].name = "SWEEP";   keys[3].sub = "LOW-PASS";   keys[3].led = p->lowpass || p->tape_stop;
    } else if (app->shoulder_mode == SHOULDER_EXPRESS) {
        title = "SHOULDERS  ·  EXPRESS";
        sub_hdr = "HOLD FOR EXPRESSION";
        keys[0].name = "BEND";    keys[0].sub = l1_tap;      keys[0].led = p->bend;
        if (app->dpad_mode == DPAD_BASS) {
            keys[1].name = "OCTAVE+"; keys[1].sub = "THICKEN";
        } else if (app->dpad_mode == DPAD_CHORDS) {
            keys[1].name = "ADD 9TH"; keys[1].sub = "LUSH AIR";
        } else {
            keys[1].name = "HARMONY"; keys[1].sub = "3RD ABOVE";
        }
        keys[1].led = p->harmony;
        keys[2].name = "VIBRATO"; keys[2].sub = app->arp_latched ? audio_arp_name(app->arp_mode) : "TAP: ARP"; keys[2].led = p->vibrato || app->arp_latched;
        keys[3].name = "GATE";    keys[3].sub = "16TH CHOP"; keys[3].led = p->gate;
    }

    text_vcenter(r, F_SILK, title,   320, 249, C_INK, 1);
    text_vcenter(r, F_SILK, sub_hdr, 320, 260, p->tape_stop ? C_ORANGE : C_INK_DIM, 1);
    draw_well(r, 220, 270, 200, 168);

    for (int i = 0; i < 4; i++) {
        SDL_Rect rc;
        fkey_rect(i, &rc);
        int dy = keys[i].held ? 2 : 0;
        cap(r, rc.x - 1, rc.y - 1, rc.w + 2, rc.h + 4, C_SEAM);
        if (!keys[i].held) cap(r, rc.x, rc.y + 3, rc.w, rc.h, (SDL_Color){30, 29, 27, 255});
        SDL_Color body = keys[i].held ? C_GRAPHITE_HI : C_GRAPHITE;
        cap(r, rc.x, rc.y + dy, rc.w, rc.h, body);
        if (!keys[i].held) hline(r, rc.x + 3, rc.x + rc.w - 4, rc.y + dy + 2, C_GRAPHITE_HI, 255);

        int yy = rc.y + dy;
        hline(r, rc.x + 6, rc.x + rc.w - 7, yy + 19, (SDL_Color){42, 41, 38, 255}, 255);
        if (keys[i].right_side) {
            text_vcenter(r, F_SILK, keys[i].tag, rc.x + rc.w - 8, yy + 10, keys[i].led ? C_ORANGE : C_BONE, 2);
            dot(r, rc.x + 11, yy + 10, 3, keys[i].led ? C_ORANGE : (SDL_Color){30, 29, 27, 255});
        } else {
            text_vcenter(r, F_SILK, keys[i].tag, rc.x + 8, yy + 10, keys[i].led ? C_ORANGE : C_BONE, 0);
            dot(r, rc.x + rc.w - 11, yy + 10, 3, keys[i].led ? C_ORANGE : (SDL_Color){30, 29, 27, 255});
        }

        text_vcenter(r, F_KEY, keys[i].name, rc.x + rc.w / 2, yy + 35, C_BONE, 1);
        text_vcenter(r, F_SILK, keys[i].sub, rc.x + rc.w / 2, yy + 54,
                     keys[i].led ? C_ORANGE : mix(C_BONE, C_GRAPHITE, 0.38f), 1);
        if (keys[i].led)
            rect(r, rc.x + 6, yy + rc.h - 4, rc.w - 12, 2, C_ORANGE, 255);
    }
}

void draw_pads(SDL_Renderer *r, const AppState *app, const InputState *in) {
    bool kit = app->pad_mode == PADMODE_DRUMKIT;
    bool fx = app->pad_mode == PADMODE_FX;
    const char *ptitle = kit ? "PADS  ·  DRUM KIT" : (fx ? "PADS  ·  FX" : "PADS  ·  PERFORM");
    const char *psub   = kit ? "HOLD = AUTO-REPEAT" : "TAP HIT  ·  HOLD MOVE";
    text_vcenter(r, F_SILK, ptitle, PAD_CX, 249, C_INK, 1);
    text_vcenter(r, F_SILK, psub,   PAD_CX, 260, C_INK_DIM, 1);

    /* Symmetric circular well matching the D-pad & Shoulder wells (y=270..438) */
    draw_circle_well(r, PAD_CX, PAD_CY, 84);

    /* Silkscreened X / Y / A / B button letters inside the diamond hub */
    dot(r, PAD_CX, PAD_CY, 2, C_SEAM);
    text_vcenter(r, F_SILK, "X", PAD_CX,      PAD_CY - 16, in->down[BTN_X] ? C_ORANGE : C_INK_DIM, 1);
    text_vcenter(r, F_SILK, "B", PAD_CX,      PAD_CY + 16, in->down[BTN_B] ? C_ORANGE : C_INK_DIM, 1);
    text_vcenter(r, F_SILK, "Y", PAD_CX - 15, PAD_CY,      in->down[BTN_Y] ? C_ORANGE : C_INK_DIM, 1);
    text_vcenter(r, F_SILK, "A", PAD_CX + 15, PAD_CY,      in->down[BTN_A] ? C_ORANGE : C_INK_DIM, 1);

    struct { PadId id; DrumId drum; const char *name; const char *hold; const char *kit_name;
             const char *fx_name; const char *fx_hold;
             SDL_Color body; SDL_Color ink; BtnId b; } pads[4] = {
        {PAD_ROLL,  DRUM_HAT,   "SNARE", "ROLL",  "HAT",   "SIREN",  "HOLD", C_GRAPHITE, C_BONE, BTN_X},
        {PAD_BREAK, DRUM_SNARE, "CLAP",  "BREAK", "SNARE", "REWIND", "DROP", C_OCHRE,    C_INK,  BTN_Y},
        {PAD_STAB,  DRUM_CLAP,  "CHORD", "PAD",   "CLAP",  "HORN",   "HOLD", C_CHALK,    C_INK,  BTN_A},
        {PAD_BOOM,  DRUM_KICK,  "808",   "RING",  "KICK",  "LASER",  "8THS", C_ORANGE,   C_INK,  BTN_B},
    };
    for (int i = 0; i < 4; i++) {
        SDL_Rect rc;
        pad_rect(pads[i].id, &rc);
        bool held = in->down[pads[i].b];
        float hit = clampf(kit ? app->viz.drums[pads[i].drum] : app->viz.pads[pads[i].id], 0.0f, 1.0f);
        if (kit) {
            pads[i].name = pads[i].kit_name;
            pads[i].hold = "REPEAT";
        } else if (fx) {
            pads[i].name = pads[i].fx_name;
            pads[i].hold = pads[i].fx_hold;
        }
        int dy = held ? 2 : 0;
        cap(r, rc.x - 1, rc.y - 1, rc.w + 2, rc.h + 4, C_SEAM);
        if (!held) cap(r, rc.x, rc.y + 3, rc.w, rc.h, mix(pads[i].body, C_INK, 0.45f));
        SDL_Color body = mix(pads[i].body, C_CHALK, hit * 0.55f);
        cap(r, rc.x, rc.y + dy, rc.w, rc.h, body);
        if (!held) {
            hline(r, rc.x + 3, rc.x + rc.w - 4, rc.y + dy + 2, C_CHALK, 95);
            hline(r, rc.x + 4, rc.x + rc.w - 5, rc.y + dy + rc.h - 4, mix(body, C_INK, 0.26f), 255);
        }

        int yy = rc.y + dy;
        text_vcenter(r, F_KEY_S, pads[i].name, rc.x + rc.w / 2, yy + 14, pads[i].ink, 1);
        if (pads[i].hold[0]) {
            text_vcenter(r, F_SILK, pads[i].hold, rc.x + rc.w / 2, yy + 29,
                         mix(pads[i].ink, body, 0.30f), 1);
        }
        if (hit > 0.2f) {
            int g = 2 + (int)(hit * 3.0f);
            frame(r, rc.x - g, yy - g, rc.w + g * 2, rc.h + g * 2,
                  C_CHALK, (Uint8)(hit * 200.0f));
        }
    }
}

static SDL_Rect g_play_footer_rects[3];

int viz_hit_test_play_footer(int mx, int my) {
    for (int i = 0; i < 3; i++) {
        const SDL_Rect *rc = &g_play_footer_rects[i];
        if (rc->w > 0 && mx >= rc->x && my >= rc->y && mx < rc->x + rc->w && my < rc->y + rc->h)
            return i;
    }
    return -1;
}

void draw_footer(SDL_Renderer *r, const AppState *app) {
    bool rec = app->playing && (app->viz.loop_rec_live || app->loop_rec_armed);
    struct { const char *btn; const char *desc; bool lit; SDL_Color lc; } sys[3] = {
        {"SELECT", "LOOPER · HOLD+BTN=MODE", app->playing && app->loop_ui, C_ORANGE},
        {"START",  "REC · HOLD=CLEAR",    rec, (SDL_Color){230, 40, 30, 255}},
        {"MENU",   "SETTINGS & STUDIO",   app->playing && app->menu_open, C_ORANGE},
    };
    const int bw = 54, bh = 18, gap = 26, by = 455, cy = by + bh / 2;
    int total_w = 0;
    int item_w[3];
    for (int i = 0; i < 3; i++) {
        item_w[i] = bw + 6 + text_measure_w(r, F_SILK, sys[i].desc);
        total_w += item_w[i] + (i > 0 ? gap : 0);
    }
    int bx = (SCREEN_W - total_w) / 2;
    for (int i = 0; i < 3; i++) {
        g_play_footer_rects[i] = (SDL_Rect){bx - 3, by - 4, item_w[i] + 6, bh + 8};
        SDL_Color bg = sys[i].lit ? sys[i].lc : C_GRAPHITE;
        SDL_Color fg = sys[i].lit ? C_SCREEN : C_BONE;
        cap(r, bx, by, bw, bh, bg);
        text_vcenter(r, F_SILK, sys[i].btn, bx + bw / 2, cy, fg, 1);
        text_vcenter(r, F_SILK, sys[i].desc, bx + bw + 6, cy, C_INK_DIM, 0);
        bx += item_w[i] + gap;
    }
}
