/* Mode cycles, settings menu navigation, and quit request. */
#include "app_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MENU_SHOW_ROWS 10

bool app_quit_requested(const AppState *app) {
    return app && app->quit_requested;
}

static void ensure_menu_scroll(AppState *app) {
    if (app->menu_sel < 0) app->menu_sel = 0;
    if (app->menu_sel >= MENU_COUNT) app->menu_sel = MENU_COUNT - 1;
    if (app->menu_scroll > app->menu_sel) app->menu_scroll = app->menu_sel;
    if (app->menu_sel >= app->menu_scroll + MENU_SHOW_ROWS) {
        app->menu_scroll = app->menu_sel - MENU_SHOW_ROWS + 1;
    }
    int max_sc = MENU_COUNT - MENU_SHOW_ROWS;
    if (max_sc < 0) max_sc = 0;
    if (app->menu_scroll > max_sc) app->menu_scroll = max_sc;
    if (app->menu_scroll < 0) app->menu_scroll = 0;
}

/* First press asks. Second press, while the arm is live, quits. */
void app_confirm_quit(AppState *app) {
    if (app->quit_arm > 0.0f) {
        app->quit_requested = true;
        return;
    }
    app->quit_arm = 2.6f;
    show_toast(app, "PRESS AGAIN TO QUIT");
    if (app->playing && !app->cart_menu_open && !app->cart_edit_open) {
        app->clear_menu_open = false;
        app->menu_open = true;
        app->menu_sel = MENU_QUIT;
        ensure_menu_scroll(app);
    }
}

int app_step(int v, int n, int dir) {
    if (n <= 0) return 0;
    return ((v + dir) % n + n) % n;
}

void app_change_cartridge(AppState *app, int dir) {
    int n = audio_cart_count();
    int idx = app_step(audio_cart_index(app->cart_id), n, dir);
    CartId id = audio_cart_at(idx);
    set_cart(app, id);
    char msg[64];
    snprintf(msg, sizeof(msg), "%s %s  %s", audio_cart_tag(id), audio_cart_code(id), audio_cart_name(id));
    show_toast(app, msg);
}

void app_change_synth(AppState *app, int dir) {
    app->synth_engine = (SynthEngine)app_step(app->synth_engine, SYNTH_COUNT, dir);
    audio_set_synth_engine(app->synth_engine);
    char msg[64];
    snprintf(msg, sizeof(msg), "SYNTH  %s", audio_synth_name(app->synth_engine));
    show_toast(app, msg);
}

void app_change_dpad_voice(AppState *app, int dir) {
    if (app->dpad_mode == DPAD_BASS) {
        show_toast(app, audio_step_bass_style(dir));
    } else if (app->dpad_mode == DPAD_CHORDS) {
        show_toast(app, audio_step_chord_style(dir));
    } else {
        app_change_synth(app, dir);
    }
}

void app_change_key(AppState *app, int dir) {
    app->key = (MusicKey)app_step(app->key, KEY_COUNT, dir);
    audio_set_key(app->key);
    char msg[64];
    snprintf(msg, sizeof(msg), "KEY OF %s", audio_key_name(app->key));
    show_toast(app, msg);
}

void app_change_backing(AppState *app, int dir) {
    app->backing = (BackingMode)app_step(app->backing, BACKING_COUNT, dir);
    audio_set_backing(app->backing);
    static const char *msgs[BACKING_COUNT] = {
        "BAND: DRUMS + BASS + CHORDS", "BEAT: DRUMS ONLY", "SOLO: JUST YOU"
    };
    show_toast(app, msgs[app->backing]);
}

void app_change_tempo(AppState *app, int dir, bool coarse) {
    float step = coarse ? 5.0f : 1.0f;
    app->bpm = clampf(roundf(app->bpm + (float)dir * step), 60.0f, 200.0f);
    audio_set_bpm(app->bpm);
    float def = audio_cart_bpm(app->cart_id);
    char msg[64];
    snprintf(msg, sizeof(msg), "TEMPO  %d BPM%s",
             (int)roundf(app->bpm), fabsf(app->bpm - def) < 0.4f ? "  (DEFAULT)" : "");
    show_toast(app, msg);
}

void app_reset_tempo(AppState *app) {
    app->bpm = audio_cart_bpm(app->cart_id);
    audio_set_bpm(app->bpm);
    app->tap_count = 0;
    char msg[64];
    snprintf(msg, sizeof(msg), "TEMPO RESET  %d BPM", (int)roundf(app->bpm));
    show_toast(app, msg);
}

void app_tap_tempo(AppState *app) {
    float now = app->tap_clock;
    if (app->tap_count > 0 && (now - app->tap_times[app->tap_count - 1]) > 2.2f) {
        app->tap_count = 0;
    }
    if (app->tap_count < 4) {
        app->tap_times[app->tap_count++] = now;
    } else {
        memmove(&app->tap_times[0], &app->tap_times[1], sizeof(float) * 3);
        app->tap_times[3] = now;
    }
    if (app->tap_count < 2) {
        show_toast(app, "TAP AGAIN FOR TEMPO");
        return;
    }
    float span = app->tap_times[app->tap_count - 1] - app->tap_times[0];
    float avg = span / (float)(app->tap_count - 1);
    if (avg > 0.05f) {
        app->bpm = clampf(roundf(60.0f / avg), 60.0f, 200.0f);
        audio_set_bpm(app->bpm);
        char msg[64];
        snprintf(msg, sizeof(msg), "TAP TEMPO  %d BPM", (int)roundf(app->bpm));
        show_toast(app, msg);
        input_rumble(0x2800, 0x3800, 25);
    }
}

void app_change_volume(AppState *app, int dir) {
    float cur = app->master_muted ? 0.0f : (app->master_vol > 0.0f ? app->master_vol : 1.0f);
    float next = clampf(roundf((cur + (float)dir * 0.05f) * 20.0f) * 0.05f, 0.0f, 1.0f);
    app->master_vol = next;
    app->master_muted = (next <= 0.001f);
    audio_set_master_volume(next);
    char msg[64];
    if (app->master_muted) snprintf(msg, sizeof(msg), "VOLUME  MUTED");
    else snprintf(msg, sizeof(msg), "VOLUME  %d%%", (int)roundf(next * 100.0f));
    show_toast(app, msg);
}

void app_change_loop_bars(AppState *app, int dir) {
    static const int LB[3] = {2, 4, 8};
    int cur = (app->loop_bars == 2) ? 0 : (app->loop_bars == 8 ? 2 : 1);
    int next = LB[app_step(cur, 3, dir)];
    app->loop_bars = next;
    audio_set_loop_bars(next);
    char msg[64];
    snprintf(msg, sizeof(msg), "LOOP LENGTH  %d BARS", next);
    show_toast(app, msg);
}

void app_change_loop_sync(AppState *app) {
    app->loop_count_in = !app->loop_count_in;
    show_toast(app, app->loop_count_in ? "REC MODE: BAR COUNT-IN" : "REC MODE: IMMEDIATE");
}

void app_change_metronome(AppState *app, int dir) {
    app->metronome = (MetronomeMode)app_step((int)app->metronome, METRO_COUNT, dir);
    audio_set_metronome(app->metronome);
    static const char *MM[METRO_COUNT] = {
        "CLICK: OFF", "CLICK: SOLO MODE ONLY", "CLICK: WHILE RECORDING", "CLICK: ALWAYS ON"
    };
    show_toast(app, MM[app->metronome]);
}

void app_release_pads(void) {
    for (int p = 0; p < PAD_COUNT; p++) audio_pad((PadId)p, false);
}

void app_change_pad_mode(AppState *app, int dir) {
    app_release_pads();
    app->pad_mode = (PadMode)app_step(app->pad_mode, PADMODE_COUNT, dir);
    audio_set_pad_mode(app->pad_mode);
    static const char *msgs[PADMODE_COUNT] = {
        "PADS: PERFORM  ROLL BREAK CHORD 808",
        "PADS: DRUM KIT  HAT SNARE CLAP KICK",
        "PADS: FX  SIREN REWIND HORN LASER",
    };
    show_toast(app, msgs[app->pad_mode]);
}

void app_change_dpad_mode(AppState *app, int dir) {
    app->dpad_mode = (DpadMode)app_step(app->dpad_mode, DPAD_COUNT, dir);
    audio_set_dpad_mode(app->dpad_mode);
    static const char *msgs[DPAD_COUNT] = {
        "D-PAD: LEAD SYNTH",
        "D-PAD: BASSLINE  YOU ARE THE BASS",
        "D-PAD: CHORDS  ONE CHORD PER DIRECTION",
    };
    show_toast(app, msgs[app->dpad_mode]);
}

void app_change_shoulder_mode(AppState *app, int dir) {
    app->shoulder_mode = (ShoulderMode)app_step(app->shoulder_mode, SHOULDER_COUNT, dir);
    if (app->shoulder_mode == SHOULDER_DJ) {
        show_toast(app, "SHOULDERS: DJ  KILL ECHO BUILD SWEEP");
    } else if (app->shoulder_mode == SHOULDER_EXPRESS) {
        if (app->dpad_mode == DPAD_BASS) show_toast(app, "SHOULDERS: EXPRESS  BEND VIB OCT+ GATE");
        else if (app->dpad_mode == DPAD_CHORDS) show_toast(app, "SHOULDERS: EXPRESS  BEND VIB 9TH GATE");
        else show_toast(app, "SHOULDERS: EXPRESS  BEND VIB HARMONY GATE");
    } else {
        show_toast(app, "SHOULDERS: OCTAVE ARP BUILD FILTER");
    }
}

static void menu_change(AppState *app, int dir, bool coarse) {
    switch ((MenuItem)app->menu_sel) {
    case MENU_PADS:      app_change_pad_mode(app, dir); break;
    case MENU_DPAD:      app_change_dpad_mode(app, dir); break;
    case MENU_SHOULDERS: app_change_shoulder_mode(app, dir); break;
    case MENU_BACKING:   app_change_backing(app, dir); break;
    case MENU_KEY:       app_change_key(app, dir); break;
    case MENU_TEMPO:     app_change_tempo(app, dir, coarse); break;
    case MENU_VOLUME:    app_change_volume(app, dir); break;
    case MENU_CART:      app_change_cartridge(app, dir); break;
    case MENU_SYNTH:     app_change_dpad_voice(app, dir); break;
    case MENU_LOOP_LEN:  app_change_loop_bars(app, dir); break;
    case MENU_LOOP_SYNC: app_change_loop_sync(app); break;
    case MENU_METRONOME: app_change_metronome(app, dir); break;
    default: break;
    }
}

static void menu_activate(AppState *app, int item) {
    if (item == MENU_CLEAR) app_open_clear_menu(app);
    else if (item == MENU_MANAGE_CARTS) app_open_cart_menu(app);
    else if (item == MENU_TEMPO) app_tap_tempo(app);
    else if (item == MENU_CLOSE) app->menu_open = false;
    else if (item == MENU_QUIT) app_confirm_quit(app);
    else menu_change(app, 1, false);
}

/* Menu is open: D-pad navigates, A selects/changes, B closes. MENU toggles outside. */
void app_update_menu(AppState *app, const InputState *in, float dt) {
    ensure_menu_scroll(app);
    bool coarse = in->down[BTN_Y];
    if (app_repeat_btn(app, in, BTN_UP, dt)) {
        app->quit_arm = 0.0f;
        app->menu_sel = app_step(app->menu_sel, MENU_COUNT, -1);
        ensure_menu_scroll(app);
    }
    if (app_repeat_btn(app, in, BTN_DOWN, dt)) {
        app->quit_arm = 0.0f;
        app->menu_sel = app_step(app->menu_sel, MENU_COUNT, 1);
        ensure_menu_scroll(app);
    }
    if (in->wheel_y != 0) {
        if (in->mouse_x < DISP_X + 6 + 168) {
            app->quit_arm = 0.0f;
            app->menu_sel = app_step(app->menu_sel, MENU_COUNT, in->wheel_y > 0 ? -1 : 1);
            ensure_menu_scroll(app);
        } else {
            menu_change(app, in->wheel_y > 0 ? 1 : -1, coarse);
        }
    }
    if (app_repeat_btn(app, in, BTN_LEFT, dt))  menu_change(app, -1, coarse);
    if (app_repeat_btn(app, in, BTN_RIGHT, dt)) menu_change(app, 1, coarse);
    if (in->pressed[BTN_X]) {
        if (app->menu_sel == MENU_TEMPO) app_reset_tempo(app);
        else if (app->menu_sel == MENU_VOLUME) {
            app->master_vol = 1.0f;
            app->master_muted = false;
            audio_set_master_volume(1.0f);
            show_toast(app, "VOLUME RESET  100%");
        }
    }
    if (in->pressed[BTN_A]) menu_activate(app, app->menu_sel);
    if (in->pressed[BTN_B]) {
        app->quit_arm = 0.0f;
        app->menu_open = false;
    }
    if (in->mouse_pressed) {
        int item = viz_hit_test_menu(app, in->mouse_x, in->mouse_y);
        if (item >= 0) {
            int act = item == MENU_COUNT ? app->menu_sel : item;
            if (act != app->menu_sel) app->quit_arm = 0.0f;
            if (item != MENU_COUNT) {
                app->menu_sel = item;
                ensure_menu_scroll(app);
            }
            menu_activate(app, act);
        }
    }
}
