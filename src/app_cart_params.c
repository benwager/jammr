/* Cartridge Studio parameter tabs: Synth, Drums, and Stem Mix. */
#include "app_cart_internal.h"

#include <math.h>
#include <stdio.h>

static void apply_chord_voice_mode(UserCart *u, int m) {
    u->chord_timbre = CHORD_TIMBRE_DEFAULT;
    switch (m) {
    case 0: u->rhodes = false; u->pulse_beats = 0.0f; break;
    case 1: u->rhodes = true;  u->pulse_beats = 0.0f; break;
    case 2: u->rhodes = false; u->pulse_beats = 0.0f; u->chord_timbre = CHORD_TIMBRE_ORGAN; break;
    case 3: u->rhodes = false; u->pulse_beats = 0.0f; u->chord_timbre = CHORD_TIMBRE_STRINGS; break;
    case 4: u->rhodes = true;  u->pulse_beats = 4.0f; if (u->pulse_depth < 0.1f) u->pulse_depth = 1.0f; break;
    case 5: u->rhodes = true;  u->pulse_beats = 2.0f; if (u->pulse_depth < 0.1f) u->pulse_depth = 1.0f; break;
    case 6: u->rhodes = true;  u->pulse_beats = 8.0f; if (u->pulse_depth < 0.1f) u->pulse_depth = 1.0f; break;
    case 7: u->rhodes = false; u->pulse_beats = 0.0f; u->chord_timbre = CHORD_TIMBRE_WURLI; break;
    default: u->rhodes = false; u->pulse_beats = 0.0f; u->chord_timbre = CHORD_TIMBRE_CLAV; break;
    }
}

static float slider_norm_at_x(int mx, int list_x, int list_w) {
    int bx = list_x + 144;
    int bar_w = (list_w - 152) - 80;
    if (bar_w < 16) bar_w = 16;
    return studio_clamp01((float)(mx - bx) / (float)bar_w);
}

/* =========================================================================
 * Tab 2: Synth
 * ========================================================================= */

static void set_synth_row_norm(AppState *app, int row, float norm, bool save_disk) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    norm = studio_clamp01(norm);
    bool is_wob = (u->bass_style == BASS_WOBBLE || u->bass_style == BASS_REESE || u->bass_style == BASS_GROWLER);
    bool is_pad = (u->pulse_beats > 0.01f);

    switch (row) {
    case 0: u->bpm = roundf(60.0f + norm * 140.0f); break;
    case 1: u->swing = roundf((0.50f + norm * 0.20f) * 100.0f) * 0.01f; break;
    case 4: u->bass_decay = 0.2f + (1.0f - norm) * 7.8f; break;
    case 5: u->bass_env = roundf((50.0f + norm * 2450.0f) / 25.0f) * 25.0f; break;
    case 6: u->bass_res = 0.05f + norm * 0.85f; break;
    case 7:
        if (is_wob) u->wobble_rate = roundf(norm * 32.0f) * 0.25f;
        else u->bass_glide = 2.0f + (1.0f - norm) * 62.0f;
        break;
    case 10:
        if (is_pad) {
            u->bed_thick = 0.50f + roundf(norm * 30.0f) * 0.05f;
            u->bed_detune = norm * 0.0035f;
        } else {
            u->chord_bright = 0.10f + norm * 0.90f;
        }
        break;
    case 11:
        if (is_pad) u->pulse_depth = roundf(norm * 20.0f) * 0.05f;
        else u->chord_decay = 0.2f + (1.0f - norm) * 7.8f;
        break;
    default: break;
    }
    audio_cart_sync_live(app->cart_edit_id, save_disk);
}

static void nudge_synth_row(AppState *app, int row, int dir, bool coarse) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    float mul = coarse ? 4.0f : 1.0f;

    if (row == 2) {
        u->synth = (SynthEngine)app_step((int)u->synth, SYNTH_COUNT, dir);
        audio_cart_notify_edited(app->cart_edit_id);
        audio_preview_note(0);
        return;
    }
    if (row == 3) {
        u->bass_style = app_step(u->bass_style, BASS_STYLE_COUNT, dir);
        if (u->bass_style == BASS_WOBBLE || u->bass_style == BASS_REESE || u->bass_style == BASS_GROWLER) {
            if (u->wobble_rate < 0.5f) u->wobble_rate = 2.0f;
            if (u->bass_decay > 1.8f) u->bass_decay = 1.1f;
        }
        audio_cart_notify_edited(app->cart_edit_id);
        audio_preview_bass();
        return;
    }
    if (row == 8) {
        int m = app_step(studio_chord_voice_mode(u), 9, dir);
        apply_chord_voice_mode(u, m);
        audio_cart_notify_edited(app->cart_edit_id);
        if (u->pulse_beats <= 0.01f) audio_preview_chord(studio_prog_degree(app->cart_edit_id, 0));
        return;
    }
    if (row == 9) {
        static const uint8_t ORDER[CHORD_FEEL_COUNT] = {
            CHORD_FEEL_STRAIGHT, CHORD_FEEL_CHOP, CHORD_FEEL_STRUM_UP,
            CHORD_FEEL_STRUM_DOWN, CHORD_FEEL_STRUM_ALT, CHORD_FEEL_ROLL, CHORD_FEEL_SWELL
        };
        int cur = 0;
        for (int i = 0; i < CHORD_FEEL_COUNT; i++) if (ORDER[i] == u->chord_feel) cur = i;
        u->chord_feel = ORDER[app_step(cur, CHORD_FEEL_COUNT, dir)];
        audio_cart_notify_edited(app->cart_edit_id);
        audio_preview_chord(studio_prog_degree(app->cart_edit_id, 0));
        return;
    }

    StudioParamView pv;
    studio_query_synth_row(app, row, &pv);
    float step = 0.04f;
    if (row == 0) step = 1.0f / 140.0f;
    else if (row == 1) step = 0.05f;
    else if (row == 7 && (u->bass_style == BASS_WOBBLE || u->bass_style == BASS_REESE || u->bass_style == BASS_GROWLER)) step = 1.0f / 32.0f;
    set_synth_row_norm(app, row, pv.norm + (float)dir * step * mul, true);
}

static void audition_synth_row(const AppState *app, int row) {
    if (row <= 2) audio_preview_note(0);
    else if (row <= 7) audio_preview_bass();
    else audio_preview_chord(studio_prog_degree(app->cart_edit_id, 0));
}

void studio_update_tab_synth(AppState *app, const InputState *in, float dt) {
    if (app->cart_edit_field < 0 || app->cart_edit_field >= SYNTH_ROW_N) app->cart_edit_field = 0;

    if (studio_repeat_btn(app, in, BTN_UP, dt))   app->cart_edit_field = app_step(app->cart_edit_field, SYNTH_ROW_N, -1);
    if (studio_repeat_btn(app, in, BTN_DOWN, dt)) app->cart_edit_field = app_step(app->cart_edit_field, SYNTH_ROW_N, 1);

    int row = app->cart_edit_field;
    bool coarse = in->down[BTN_Y] || in->down[BTN_X];
    if (in->pressed[BTN_LEFT] || in->pressed[BTN_L2] || in->pressed[BTN_RIGHT] || in->pressed[BTN_R2]) {
        studio_push_undo(app);
    }
    if (studio_repeat_btn(app, in, BTN_LEFT, dt) || studio_repeat_btn(app, in, BTN_L2, dt)) {
        nudge_synth_row(app, row, -1, coarse);
    }
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt) || studio_repeat_btn(app, in, BTN_R2, dt)) {
        nudge_synth_row(app, row, 1, coarse);
    }
    if (in->wheel_y != 0) {
        studio_push_undo(app);
        nudge_synth_row(app, row, in->wheel_y > 0 ? 1 : -1, coarse);
    }
    if (in->pressed[BTN_B]) {
        app_open_cart_menu(app);
        return;
    }
    if (in->pressed[BTN_A]) {
        StudioParamView pv;
        studio_query_synth_row(app, row, &pv);
        if (pv.is_choice) {
            studio_push_undo(app);
            nudge_synth_row(app, row, 1, false);
        } else {
            audition_synth_row(app, row);
        }
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (studio_pt_in(mx, my, SYNTH_INFO_X + 10, 165, SYNTH_INFO_W - 20, 20)) {
            StudioParamView pv;
            studio_query_synth_row(app, row, &pv);
            if (pv.is_choice) { studio_push_undo(app); nudge_synth_row(app, row, 1, false); }
            else audition_synth_row(app, row);
            return;
        }
        if (mx >= SYNTH_LIST_X && mx < SYNTH_LIST_X + SYNTH_LIST_W) {
            for (int r = 0; r < SYNTH_ROW_N; r++) {
                int ry = SYNTH_ROW_Y0 + r * SYNTH_ROW_DY;
                if (studio_pt_in(mx, my, SYNTH_LIST_X, ry, SYNTH_LIST_W, SYNTH_ROW_H)) {
                    studio_push_undo(app);
                    app->cart_edit_field = r;
                    StudioParamView pv;
                    studio_query_synth_row(app, r, &pv);
                    if (pv.is_choice) {
                        nudge_synth_row(app, r, mx < SYNTH_LIST_X + SYNTH_LIST_W / 2 ? -1 : 1, false);
                    } else {
                        set_synth_row_norm(app, r, slider_norm_at_x(mx, SYNTH_LIST_X, SYNTH_LIST_W), false);
                        studio_begin_drag(app, DRAG_SYNTH_ROW, r);
                    }
                    return;
                }
            }
        }
    } else if (in->mouse_down && studio_drag_kind(app) == DRAG_SYNTH_ROW) {
        set_synth_row_norm(app, studio_drag_row(app), slider_norm_at_x(in->mouse_x, SYNTH_LIST_X, SYNTH_LIST_W), false);
        studio_mark_drag_dirty(app);
    }
}

/* =========================================================================
 * Tab 3: Drums & Tab 4: Stem Mix
 * ========================================================================= */

static void set_drums_row_norm(AppState *app, int row, float norm, bool save_disk) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    norm = studio_clamp01(norm);
    switch (row) {
    case 4: u->kick_life = 0.10f + norm * 0.50f; break;
    case 5: u->kick_fsub = roundf(30.0f + norm * 30.0f); break;
    case 6: u->snare_life = 0.10f + norm * 0.40f; break;
    case 7: u->snare_cut = roundf((1000.0f + norm * 4000.0f) / 100.0f) * 100.0f; break;
    case 9:
        u->hat_closed_life = 0.04f + norm * 0.26f;
        if (u->soft_hats) u->hat_soft_gain = 0.12f + norm * 0.30f;
        break;
    default: break;
    }
    audio_cart_sync_live(app->cart_edit_id, save_disk);
}

static void nudge_drums_row(AppState *app, int row, int dir, bool coarse) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;

    if (row == 0) {
        int km = app_step(studio_drum_kit_mode(u), 8, dir);
        u->break_drums = (km == 1);
        u->soft_hats = (km == 2);
        switch (km) {
        case 3:  u->kit_extra = KIT_EXTRA_808; break;
        case 4:  u->kit_extra = KIT_EXTRA_CRUNCH; break;
        case 5:  u->kit_extra = KIT_EXTRA_LINN; break;
        case 6:  u->kit_extra = KIT_EXTRA_INDUS; break;
        case 7:  u->kit_extra = KIT_EXTRA_ACOUSTIC; break;
        default: u->kit_extra = KIT_EXTRA_NONE; break;
        }
        if (u->soft_hats && u->hat_soft_gain < 0.08f) u->hat_soft_gain = 0.26f;
        audio_cart_notify_edited(app->cart_edit_id);
        audio_trigger_drum(DRUM_KICK, 0.9f, false);
        audio_trigger_drum(km == 2 ? DRUM_HAT : (km == 7 ? DRUM_CLAP : DRUM_SNARE), 0.85f, false);
        return;
    }
    if (row == 1) {
        u->fill_mode = (uint8_t)app_step((int)u->fill_mode, FILL_MODE_COUNT, dir);
        audio_cart_notify_edited(app->cart_edit_id);
        if (app->playing && !app->cart_paused && u->fill_mode != FILL_OFF) {
            audio_cue_turnaround_preview();
        } else {
            audio_trigger_drum(DRUM_SNARE, 0.85f, false);
        }
        return;
    }
    if (row == 2) {
        u->fill_interval = (uint8_t)app_step((int)u->fill_interval, FILL_INT_COUNT, dir);
        audio_cart_notify_edited(app->cart_edit_id);
        return;
    }
    if (row == 3) {
        int cur = u->drop_style < IMPACT_COUNT ? u->drop_style : 0;
        if (cur == IMPACT_AUTO && u->soft_drop) cur = IMPACT_808_BLOOM;
        u->drop_style = (uint8_t)app_step(cur, IMPACT_COUNT, dir);
        u->soft_drop = (u->drop_style == IMPACT_808_BLOOM);
        audio_cart_notify_edited(app->cart_edit_id);
        audio_preview_drop_impact();
        return;
    }
    if (row == 8) {
        int gm = app_step(studio_snare_ghost_mode(u), 4, dir);
        u->short_soft_snare = (gm == 1);
        u->ghost_snares = (gm >= 2);
        u->ghost_busy = (gm == 3) ? 1 : 0;
        audio_cart_notify_edited(app->cart_edit_id);
        audio_trigger_drum(DRUM_SNARE, gm == 0 ? 0.8f : 0.45f, false);
        return;
    }

    StudioParamView pv;
    studio_query_drums_row(app, row, &pv);
    float step = (row == 5) ? (1.0f / 30.0f) : 0.04f;
    set_drums_row_norm(app, row, pv.norm + (float)dir * step * (coarse ? 4.0f : 1.0f), true);
}

static void audition_drums_row(int row) {
    if (row == 3) audio_preview_drop_impact();
    else if (row == 4 || row == 5) audio_trigger_drum(DRUM_KICK, 0.95f, false);
    else if (row == 6 || row == 7 || row == 8) audio_trigger_drum(DRUM_SNARE, 0.9f, false);
    else if (row == 9) audio_trigger_drum(DRUM_HAT, 0.85f, false);
    else audio_trigger_drum(DRUM_CLAP, 0.85f, false);
}

static void toggle_solo_stem(AppState *app, int target_stem) {
    if (target_stem < 1 || target_stem > 4) target_stem = 3;
    app->cart_solo_stem = (app->cart_solo_stem == target_stem) ? 0 : target_stem;
    audio_set_solo_stem(app->cart_solo_stem);
    static const char *SM[5] = {"FULL MIX ON", "SOLOING CHORDS / PAD", "SOLOING BASS", "SOLOING DRUMS", "SOLOING LEAD"};
    show_toast(app, SM[app->cart_solo_stem]);
}

void studio_update_tab_drums(AppState *app, const InputState *in, float dt) {
    if (app->cart_edit_field < 0 || app->cart_edit_field >= DRUMS_ROW_N) app->cart_edit_field = 0;

    if (studio_repeat_btn(app, in, BTN_UP, dt))   app->cart_edit_field = app_step(app->cart_edit_field, DRUMS_ROW_N, -1);
    if (studio_repeat_btn(app, in, BTN_DOWN, dt)) app->cart_edit_field = app_step(app->cart_edit_field, DRUMS_ROW_N, 1);

    int row = app->cart_edit_field;
    bool coarse = in->down[BTN_X];
    if (in->pressed[BTN_LEFT] || in->pressed[BTN_L2] || in->pressed[BTN_RIGHT] || in->pressed[BTN_R2]) {
        studio_push_undo(app);
    }
    if (studio_repeat_btn(app, in, BTN_LEFT, dt) || studio_repeat_btn(app, in, BTN_L2, dt)) {
        nudge_drums_row(app, row, -1, coarse);
    }
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt) || studio_repeat_btn(app, in, BTN_R2, dt)) {
        nudge_drums_row(app, row, 1, coarse);
    }
    if (in->wheel_y != 0) {
        studio_push_undo(app);
        nudge_drums_row(app, row, in->wheel_y > 0 ? 1 : -1, coarse);
    }
    if (in->pressed[BTN_B]) {
        app_open_cart_menu(app);
        return;
    }
    if (in->pressed[BTN_A]) {
        StudioParamView pv;
        studio_query_drums_row(app, row, &pv);
        if (pv.is_choice) {
            studio_push_undo(app);
            nudge_drums_row(app, row, 1, false);
        } else {
            audition_drums_row(row);
        }
    }
    if ((row == 1 || row == 2) && in->pressed[BTN_X]) {
        if (app->playing && !app->cart_paused) {
            audio_cue_turnaround_preview();
            show_toast(app, "AUDITIONING TURNAROUND");
        } else {
            audio_trigger_drum(DRUM_SNARE, 0.9f, false);
        }
    } else if (row == 3 && in->pressed[BTN_X]) {
        audio_preview_drop_impact();
        show_toast(app, "TESTING DROP IMPACT");
    }
    if (in->pressed[BTN_Y]) {
        toggle_solo_stem(app, 3);
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (studio_pt_in(mx, my, DRUMS_INFO_X, 76, DRUMS_INFO_W, 38)) {
            toggle_solo_stem(app, 3);
            return;
        }
        if (studio_pt_in(mx, my, DRUMS_INFO_X + 10, 388, DRUMS_INFO_W - 20, 22)) {
            if (row == 1 || row == 2) {
                if (app->playing && !app->cart_paused) {
                    audio_cue_turnaround_preview();
                    show_toast(app, "AUDITIONING TURNAROUND");
                } else {
                    audio_trigger_drum(DRUM_SNARE, 0.9f, false);
                }
            } else if (row == 3) {
                audio_preview_drop_impact();
                show_toast(app, "TESTING DROP IMPACT");
            } else {
                StudioParamView pv;
                studio_query_drums_row(app, row, &pv);
                if (pv.is_choice) { studio_push_undo(app); nudge_drums_row(app, row, 1, false); }
                else audition_drums_row(row);
            }
            return;
        }
        if (mx >= DRUMS_LIST_X && mx < DRUMS_LIST_X + DRUMS_LIST_W) {
            for (int r = 0; r < DRUMS_ROW_N; r++) {
                int ry = DRUMS_ROW_Y0 + r * DRUMS_ROW_DY;
                if (studio_pt_in(mx, my, DRUMS_LIST_X, ry, DRUMS_LIST_W, DRUMS_ROW_H)) {
                    studio_push_undo(app);
                    app->cart_edit_field = r;
                    StudioParamView pv;
                    studio_query_drums_row(app, r, &pv);
                    if (pv.is_choice) {
                        nudge_drums_row(app, r, mx < DRUMS_LIST_X + DRUMS_LIST_W / 2 ? -1 : 1, false);
                    } else {
                        set_drums_row_norm(app, r, slider_norm_at_x(mx, DRUMS_LIST_X, DRUMS_LIST_W), false);
                        audition_drums_row(r);
                        studio_begin_drag(app, DRAG_DRUMS_ROW, r);
                    }
                    return;
                }
            }
        }
    } else if (in->mouse_down && studio_drag_kind(app) == DRAG_DRUMS_ROW) {
        set_drums_row_norm(app, studio_drag_row(app), slider_norm_at_x(in->mouse_x, DRUMS_LIST_X, DRUMS_LIST_W), false);
        studio_mark_drag_dirty(app);
    }
}

static void set_mix_row_norm(AppState *app, int row, float norm, bool save_disk) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    norm = studio_clamp01(norm);
    float g200 = roundf(norm * 40.0f) * 0.05f;
    switch (row) {
    case 0: u->mix_chords = g200; break;
    case 1: u->mix_bass   = g200; break;
    case 2: u->mix_drums  = g200; break;
    case 3: u->mix_lead   = g200; break;
    case 4: u->kick_duck  = roundf(norm * 20.0f) * 0.05f; break;
    case 5: u->space      = roundf(norm * 20.0f) * 0.05f; break;
    case 6: u->echo_send  = roundf(norm * 20.0f) * 0.05f; break;
    case 7: u->master_drive = roundf(norm * 20.0f) * 0.05f; break;
    case 8:
        if (norm < 0.03f) {
            u->vinyl = false;
            u->vinyl_dust = 0.0f;
            u->vinyl_hiss = 0.0f;
            u->vinyl_rate = 0.0f;
        } else {
            u->vinyl = true;
            u->vinyl_dust = norm * 0.30f;
            u->vinyl_hiss = norm * 0.006f;
            u->vinyl_rate = 0.00008f + norm * 0.00032f;
        }
        break;
    default: break;
    }
    audio_cart_sync_live(app->cart_edit_id, save_disk);
}

static void audition_mix_row(const AppState *app, int row) {
    int slot = (app->playing && !app->cart_paused) ? app->viz.chord_idx : 0;
    if (row == 0 || row == 6) audio_preview_chord(studio_prog_degree(app->cart_edit_id, slot));
    else if (row == 1) audio_preview_bass();
    else if (row == 2 || row == 4 || row == 7) audio_trigger_drum(DRUM_KICK, 0.95f, false);
    else if (row == 3) audio_preview_note(0);
    else audio_trigger_drum(DRUM_SNARE, 0.85f, false);
}

static void reset_mix_row(AppState *app, int row) {
    if (row <= 3) set_mix_row_norm(app, row, 0.5f, true);
    else if (row == 4) set_mix_row_norm(app, row, 0.85f, true);
    else if (row == 5) set_mix_row_norm(app, row, 0.25f, true);
    else set_mix_row_norm(app, row, 0.0f, true);
    show_toast(app, row <= 3 ? "RESET TO 100%" : "RESET TO DEFAULT");
}

void studio_update_tab_mix(AppState *app, const InputState *in, float dt) {
    if (app->cart_edit_field < 0 || app->cart_edit_field >= MIX_ROW_N) app->cart_edit_field = 0;

    if (studio_repeat_btn(app, in, BTN_UP, dt))   app->cart_edit_field = app_step(app->cart_edit_field, MIX_ROW_N, -1);
    if (studio_repeat_btn(app, in, BTN_DOWN, dt)) app->cart_edit_field = app_step(app->cart_edit_field, MIX_ROW_N, 1);

    int row = app->cart_edit_field;
    if (in->pressed[BTN_LEFT] || in->pressed[BTN_L2] || in->pressed[BTN_RIGHT] || in->pressed[BTN_R2]) {
        studio_push_undo(app);
    }
    if (studio_repeat_btn(app, in, BTN_LEFT, dt) || studio_repeat_btn(app, in, BTN_L2, dt)) {
        StudioParamView pv;
        studio_query_mix_row(app, row, &pv);
        float step = (row <= 3) ? 0.025f : 0.05f;
        set_mix_row_norm(app, row, pv.norm - step, true);
    }
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt) || studio_repeat_btn(app, in, BTN_R2, dt)) {
        StudioParamView pv;
        studio_query_mix_row(app, row, &pv);
        float step = (row <= 3) ? 0.025f : 0.05f;
        set_mix_row_norm(app, row, pv.norm + step, true);
    }
    if (in->wheel_y != 0) {
        studio_push_undo(app);
        StudioParamView pv;
        studio_query_mix_row(app, row, &pv);
        float step = (row <= 3) ? 0.025f : 0.05f;
        set_mix_row_norm(app, row, pv.norm + (in->wheel_y > 0 ? step : -step), true);
    }
    if (in->pressed[BTN_B]) {
        app_open_cart_menu(app);
        return;
    }
    if (in->pressed[BTN_A]) audition_mix_row(app, row);
    if (in->pressed[BTN_X]) {
        studio_push_undo(app);
        reset_mix_row(app, row);
    }
    if (in->pressed[BTN_Y]) {
        int stem = (row <= 3) ? (row + 1) : (app->cart_solo_stem ? app->cart_solo_stem : 1);
        toggle_solo_stem(app, stem);
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (studio_pt_in(mx, my, MIX_INFO_X, 76, MIX_INFO_W, 38)) {
            int stem = (row <= 3) ? (row + 1) : (app->cart_solo_stem ? app->cart_solo_stem : 1);
            toggle_solo_stem(app, stem);
            return;
        }
        if (studio_pt_in(mx, my, MIX_INFO_X + 10, 388, MIX_INFO_W - 20, 22)) {
            if (mx < MIX_INFO_X + MIX_INFO_W / 2) {
                studio_push_undo(app);
                reset_mix_row(app, row);
            } else {
                audition_mix_row(app, row);
            }
            return;
        }
        if (mx >= MIX_LIST_X && mx < MIX_LIST_X + MIX_LIST_W) {
            for (int r = 0; r < MIX_ROW_N; r++) {
                int ry = MIX_ROW_Y0 + r * MIX_ROW_DY;
                if (studio_pt_in(mx, my, MIX_LIST_X, ry, MIX_LIST_W, MIX_ROW_H)) {
                    studio_push_undo(app);
                    app->cart_edit_field = r;
                    set_mix_row_norm(app, r, slider_norm_at_x(mx, MIX_LIST_X, MIX_LIST_W), false);
                    studio_begin_drag(app, DRAG_MIX_ROW, r);
                    return;
                }
            }
        }
    } else if (in->mouse_down && studio_drag_kind(app) == DRAG_MIX_ROW) {
        set_mix_row_norm(app, studio_drag_row(app), slider_norm_at_x(in->mouse_x, MIX_LIST_X, MIX_LIST_W), false);
        studio_mark_drag_dirty(app);
    }
}
