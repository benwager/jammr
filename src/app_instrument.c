/* Live play: holds/taps, shoulders, pads, sleep/wake, coach tips. */
#include "app_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef JAMMR_KIOSK
#define JAMMR_KIOSK 0
#endif
#define IDLE_RESET_SECONDS 60.0f
#define IDLE_WARN_SECONDS  10.0f
#define TAP_MAX_SECONDS    0.25f
#define START_HOLD_SECONDS 0.5f

static void track(HoldTracker *h, const InputState *in, BtnId b, float dt) {
    if (in->pressed[b]) {
        h->held_for = 0.0f;
        h->used = false;
        h->fired = false;
    }
    if (in->down[b]) h->held_for += dt;
}

static bool tapped(const HoldTracker *h, const InputState *in, BtnId b) {
    return in->released[b] && !h->used && !h->fired && h->held_for < TAP_MAX_SECONDS;
}

static void mark_all_holds_used(AppState *app) {
    app->hold_l1.used = true;
    app->hold_r1.used = true;
    app->hold_start.used = true;
    app->face_block = true;
}

static void wake(AppState *app) {
    app->playing = true;
    app->idle_timer = 0.0f;
    audio_set_playing(true);
    show_toast(app, "D-PAD NOTES  /  TAP OR HOLD A B X Y");
    app->coach_timer = 0.0f;
    app->coach_tip = 0;
    app->coach_done = 0;
    app->fill_nudged = false;
    app->loop_lock_flash = 0.0f;
    mark_all_holds_used(app);
}

#define COACH_INTERVAL 8.0f
#define COACH_WINDOW   40.0f
enum { COACH_COUNT = 5 };
#define COACH_DONE_ALL ((uint8_t)((1u << COACH_COUNT) - 1u))

/* Tips follow the shoulder mode the player is actually in. */
static void coach_tip_text(const AppState *app, int tip, char *out, int n) {
    switch (tip) {
    case 0:
        if (app->shoulder_mode == SHOULDER_EXPRESS) {
            if (app->dpad_mode == DPAD_BASS) snprintf(out, n, "HOLD L2 FOR OCTAVE BASS · L1 TONE");
            else if (app->dpad_mode == DPAD_CHORDS) snprintf(out, n, "HOLD L2 FOR 9TH CHORDS · L1 TONE");
            else snprintf(out, n, "HOLD L2 TO ADD A HARMONY");
        } else if (app->dpad_mode == DPAD_LEAD) {
            snprintf(out, n, "HOLD L2 · DROP LOCKS TO THE BAR");
        } else {
            snprintf(out, n, "TAP L1 FOR TONE · HOLD L2 TO DROP");
        }
        break;
    case 1:
        if (app->shoulder_mode == SHOULDER_EXPRESS)
            snprintf(out, n, "HOLD R1 VIBRATO · TAP LATCHES ARP");
        else if (app->shoulder_mode == SHOULDER_DJ)
            snprintf(out, n, "HOLD R1 FOR ECHO · TAP LATCHES ARP");
        else
            snprintf(out, n, "HOLD R1 FOR ARP · TAP TO LATCH");
        break;
    case 2:
        if (app->shoulder_mode == SHOULDER_EXPRESS)
            snprintf(out, n, "HOLD R2 TO GATE THE NOTE");
        else if (app->shoulder_mode == SHOULDER_DJ)
            snprintf(out, n, "HOLD R2 FOR THE LOW-PASS");
        else
            snprintf(out, n, "HOLD R2 TO OPEN THE FILTER");
        break;
    case 3: {
        int lb = (app->loop_bars == 2 || app->loop_bars == 8) ? app->loop_bars : 4;
        snprintf(out, n, "START RECORDS A %d-BAR LOOP", lb);
        break;
    }
    default:
        snprintf(out, n, "SELECT OPENS THE LOOPER");
        break;
    }
}

static void coach_mark(AppState *app, int tip) {
    if (tip >= 0 && tip < COACH_COUNT) app->coach_done |= (uint8_t)(1u << tip);
}

static void app_update_coach(AppState *app, const InputState *in, float dt) {
    if (!app->playing || app->coach_done == COACH_DONE_ALL) return;
    float prev = app->coach_timer;
    app->coach_timer += dt;
    if (app->coach_timer >= COACH_WINDOW) {
        app->coach_done = COACH_DONE_ALL;
        return;
    }

    if (app->shoulder_mode == SHOULDER_EXPRESS) {
        if (in->down[BTN_L2]) coach_mark(app, 0);
        if (in->down[BTN_R1]) coach_mark(app, 1);
        if (in->down[BTN_R2]) coach_mark(app, 2);
    } else {
        /* A tone tap is not the drop. Only a real build retires that tip. */
        if (app->viz.riser_amt > 0.2f || app->viz.drop_in >= 0.0f) coach_mark(app, 0);
        if (app->arp_on || app->arp_latched || in->down[BTN_R1]) coach_mark(app, 1);
        if (in->down[BTN_R2] || app->filter_open || app->perf.lowpass) coach_mark(app, 2);
    }
    if (app->loop_rec || app->viz.loop_has_data) coach_mark(app, 3);
    if (app->loop_ui) coach_mark(app, 4);

    int slot = (int)(app->coach_timer / COACH_INTERVAL);
    int prev_slot = (int)(prev / COACH_INTERVAL);
    if (slot > prev_slot && slot >= 1 && app->toast_timer <= 0.0f) {
        for (int i = 0; i < COACH_COUNT; i++) {
            int t = (app->coach_tip + i) % COACH_COUNT;
            if (!(app->coach_done & (1u << t))) {
                char tip[64];
                coach_tip_text(app, t, tip, sizeof(tip));
                show_toast(app, tip);
                app->coach_tip = (t + 1) % COACH_COUNT;
                break;
            }
        }
    }
}

/* Menus keep a latched arp running and silence everything else.
 * A finger the menu took away must not arm a drop behind the screen. */
static void hold_menu(AppState *app) {
    audio_swallow_pad_release(true);
    app_release_pads();
    audio_swallow_pad_release(false);
    audio_choke_held_build();
    Performance p = {.degree = -1, .arp_on = app->arp_latched};
    send_performance(app, &p);
}

/* Cartridge Deck & Studio isolate their own Groove Arp preview from Play Mode's latched arp. */
static void hold_studio(AppState *app) {
    audio_swallow_pad_release(true);
    app_release_pads();
    audio_swallow_pad_release(false);
    audio_choke_held_build();
    bool studio_arp = app->cart_edit_open && app->cart_arp_preview && !app->cart_paused && !app->cart_rename_mode;
    if (studio_arp) audio_set_arp_mode(ARP_GROOVE);
    Performance p = {.degree = -1, .arp_on = studio_arp};
    send_performance(app, &p);
}

#if JAMMR_KIOSK
static void go_to_sleep(AppState *app) {
    app->playing = false;
    app->loop_rec = false;
    app->loop_rec_armed = false;
    app->loop_ui = false;
    app->arp_latched = false;
    app->arp_mode = ARP_UP;
    audio_set_arp_mode(ARP_UP);
    audio_swallow_pad_release(true);
    app_release_pads();
    audio_swallow_pad_release(false);
    audio_choke_held_build();
    app->pad_mode = PADMODE_PERFORM;
    app->dpad_mode = DPAD_LEAD;
    app->shoulder_mode = SHOULDER_FX;
    audio_set_pad_mode(PADMODE_PERFORM);
    audio_set_dpad_mode(DPAD_LEAD);
    Performance idle = {.degree = -1};
    send_performance(app, &idle);
    app->menu_open = false;
    app->clear_menu_open = false;
    app_exit_cart_studio(app);
    app->clear_part = LOOPPART_ALL;
    app->attract_t = 0.0f;
    audio_set_loop_rec(false);
    audio_clear_loop();
    audio_set_playing(false);
    /* Keep selected cart (and user bank on disk); reset session overrides for the next player */
    app->key = KEY_F;
    audio_set_key(KEY_F);
    app->backing = BACKING_FULL;
    audio_set_backing(BACKING_FULL);
    app->bpm = audio_cart_bpm(app->cart_id);
    audio_set_bpm(app->bpm);
    app->metronome = METRO_OFF;
    audio_set_metronome(METRO_OFF);
    app->loop_bars = 4;
    audio_set_loop_bars(4);
    app->loop_count_in = false;
}
#endif

static bool arp_controls(AppState *app, const InputState *in, int deg, bool mouse_arp);
static void arp_tap_cycle(AppState *app, const InputState *in);

void app_update_instrument(AppState *app, InputState *in, float dt) {
    /* A connected pad can deliver Esc via gptokeyb (SELECT+L1). That is not quit. */
    if (in->key_escape && !input_text_mode() && !input_pad_connected()) {
        app_confirm_quit(app);
        if (app->menu_open) hold_menu(app);
        return;
    }

    bool any = in->mouse_pressed || in->mouse_down || in->wheel_y != 0 || in->typed[0] != '\0' ||
               in->key_backspace || in->key_return || in->key_escape;
    for (int i = 0; i < BTN_COUNT; i++) {
        if (in->down[i]) { any = true; break; }
    }

    if (!app->playing) {
        bool woke = in->mouse_pressed;
        for (int i = 0; i < BTN_COUNT; i++) {
            if (in->pressed[i]) woke = true;
        }
        if (woke) wake(app);
        return;
    }

#if JAMMR_KIOSK
    /* Kiosk only. Menus and the studio pause the timer. Owners never hit this. */
    {
        bool overlay = app->menu_open || app->clear_menu_open
                    || app->cart_menu_open || app->cart_edit_open;
        if (overlay || any) {
            app->idle_timer = 0.0f;
            app->idle_warn_left = 0;
        } else {
            app->idle_timer += dt;
            if (app->idle_timer >= IDLE_RESET_SECONDS) {
                go_to_sleep(app);
                return;
            }
            float left_f = IDLE_RESET_SECONDS - app->idle_timer;
            if (left_f <= IDLE_WARN_SECONDS) {
                int left = (int)ceilf(left_f);
                if (left < 1) left = 1;
                if (left != app->idle_warn_left) {
                    char buf[24];
                    snprintf(buf, sizeof(buf), "SLEEP IN %d", left);
                    show_toast(app, buf);
                    app->idle_warn_left = left;
                }
            }
        }
    }
#else
    (void)any;
    app->idle_timer = 0.0f;
#endif

    track(&app->hold_l1, in, BTN_L1, dt);
    track(&app->hold_r1, in, BTN_R1, dt);
    track(&app->hold_start, in, BTN_START, dt);

    int play_fhit = (!app->cart_menu_open && !app->cart_edit_open && in->mouse_pressed)
                  ? viz_hit_test_play_footer(in->mouse_x, in->mouse_y) : -1;

    /* MENU toggles settings: quick tap open / tap again close.
     * Cooldown blocks a ghost second edge (common when guide was also key-mapped). */
    if (app->menu_cool > 0.0f) app->menu_cool -= dt;
    if (((in->pressed[BTN_MENU] && !in->down[BTN_SELECT]) || play_fhit == 2) && app->menu_cool <= 0.0f) {
        if (app->clear_menu_open) app_close_clear_menu(app);
        if (app->cart_menu_open || app->cart_edit_open) {
            app_exit_cart_studio(app);
            show_toast(app, "READY TO PLAY");
        } else {
            app->menu_open = !app->menu_open;
            if (app->menu_open) app_reset_repeat(app);
        }
        app->menu_cool = 0.30f;
        app_release_pads();
        if (app->menu_open) mark_all_holds_used(app);
        if (play_fhit == 2) return;
    }
    if (app->cart_menu_open || app->cart_edit_open) {
        hold_studio(app);
        app_update_cart_menu(app, in, dt);
        mark_all_holds_used(app);
        return;
    }
    if (app->clear_menu_open) {
        hold_menu(app);
        /* Up/down picks a lane, A clears it, X undoes, B or START closes. ALL is a row. */
        if (app_repeat_btn(app, in, BTN_UP, dt)) app->clear_part = (LoopPart)app_step(app->clear_part, LOOPPART_COUNT, -1);
        if (app_repeat_btn(app, in, BTN_DOWN, dt)) app->clear_part = (LoopPart)app_step(app->clear_part, LOOPPART_COUNT, 1);
        if (in->wheel_y != 0) app->clear_part = (LoopPart)app_step(app->clear_part, LOOPPART_COUNT, in->wheel_y > 0 ? -1 : 1);
        if (in->pressed[BTN_A]) app_clear_loop_part(app);
        if (in->pressed[BTN_B]) app_close_clear_menu(app);
        if (in->pressed[BTN_X]) app_undo_loop(app);
        if (in->mouse_pressed) {
            if (play_fhit == 1 || play_fhit == 0) {
                app_close_clear_menu(app);
            } else {
                int part = viz_hit_test_clear(in->mouse_x, in->mouse_y);
                if (part >= 0) {
                    app->clear_part = (LoopPart)part;
                    app_clear_loop_part(app);
                }
            }
        }
        if (in->pressed[BTN_START]) {
            app_close_clear_menu(app);
            app->hold_start.used = true;
            app->hold_start.fired = true;
        }
        mark_all_holds_used(app);
        return;
    }
    if (app->menu_open) {
        hold_menu(app);
        app_update_menu(app, in, dt);
        /* keep face/shoulder presses from also playing while navigating */
        mark_all_holds_used(app);
        return;
    }

    /* SELECT held: D-pad / shoulders / A B X Y cycle their mode sets; START taps tempo.
     * A plain SELECT tap opens/closes the looper UI. */
    if (in->pressed[BTN_SELECT]) app->select_used = false;
    bool select_mod = in->down[BTN_SELECT] && !in->down[BTN_MENU];
    if (select_mod) {
        bool dpad_hit = in->pressed[BTN_UP] || in->pressed[BTN_DOWN]
                     || in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT];
        bool sh_hit = in->pressed[BTN_L1] || in->pressed[BTN_R1]
                   || in->pressed[BTN_L2] || in->pressed[BTN_R2];
        bool face_hit = in->pressed[BTN_A] || in->pressed[BTN_B]
                     || in->pressed[BTN_X] || in->pressed[BTN_Y];
        if (dpad_hit) {
            int dir = (in->pressed[BTN_LEFT] || in->pressed[BTN_UP]) ? -1 : 1;
            app_change_dpad_mode(app, dir);
            app->select_used = true;
        }
        if (sh_hit) {
            int dir = (in->pressed[BTN_L1] || in->pressed[BTN_L2]) ? -1 : 1;
            app_change_shoulder_mode(app, dir);
            app->select_used = true;
            app->hold_l1.used = app->hold_r1.used = true;
        }
        if (face_hit) {
            int dir = (in->pressed[BTN_Y] || in->pressed[BTN_B]) ? -1 : 1;
            app_change_pad_mode(app, dir);
            app->select_used = true;
            app->face_block = true;
            app_release_pads();
        }
        if (in->pressed[BTN_START]) {
            app_tap_tempo(app);
            app->select_used = true;
            app->hold_start.used = true;
            app->hold_start.fired = true;
        }
    }
    if ((in->released[BTN_SELECT] && !app->select_used && !in->down[BTN_MENU]) || play_fhit == 0) {
        app_toggle_loop_ui(app);
    }

    if (app->face_block && !(in->down[BTN_A] || in->down[BTN_B] || in->down[BTN_X] || in->down[BTN_Y])) {
        app->face_block = false;
    }

    static int mouse_pad = -1;
    int mpad = in->mouse_down ? viz_hit_test_drum(in->mouse_x, in->mouse_y) : -1;
    if (!in->mouse_down) mouse_pad = -1;
    else if (in->mouse_pressed) mouse_pad = mpad;

    if (!app->face_block && !select_mod) {
        /* A, B, X, Y: what they do depends on the pad mode (perform / drum kit / FX) */
        static const struct { BtnId b; PadId p; uint16_t lo, hi; } PAD_MAP[PAD_COUNT] = {
            {BTN_A, PAD_STAB,  0x2000, 0x3000},
            {BTN_B, PAD_BOOM,  0x7000, 0x2000},
            {BTN_X, PAD_ROLL,  0x2000, 0x4000},
            {BTN_Y, PAD_BREAK, 0x2800, 0x4000},
        };
        for (int i = 0; i < PAD_COUNT; i++) {
            bool down = in->down[PAD_MAP[i].b] || mouse_pad == (int)PAD_MAP[i].p;
            audio_pad(PAD_MAP[i].p, down);
            if (in->pressed[PAD_MAP[i].b]) input_rumble(PAD_MAP[i].lo, PAD_MAP[i].hi, 30);
        }
    }

    /* Desktop mouse & scroll wheel */
    static int prev_mouse_fx = -1;
    int mouse_fx = in->mouse_down ? viz_hit_test_fx(in->mouse_x, in->mouse_y) : -1;
    bool mouse_l1_click = (prev_mouse_fx == 0 && in->mouse_released);
    bool mouse_r1_click = (prev_mouse_fx == 2 && in->mouse_released);
    prev_mouse_fx = mouse_fx;
    if (in->mouse_pressed || in->wheel_y != 0) {
        int dir = in->wheel_y != 0 ? (in->wheel_y > 0 ? 1 : -1) : 1;
        switch (viz_hit_test_header(app, in->mouse_x, in->mouse_y)) {
        case 0: app_change_cartridge(app, dir); break;
        case 1: app_change_key(app, dir); break;
        case 2: app_change_backing(app, dir); break;
        case 3: app_change_dpad_voice(app, dir); break;
        case 4: if (in->mouse_pressed) app_toggle_loop_ui(app); break;
        case 5: app_change_tempo(app, dir, false); break;
        default: break;
        }
    }

    int deg = select_mod ? -1 : input_dpad_degree(in);
    if (deg < 0 && !select_mod && in->mouse_down) deg = viz_hit_test_wheel(in->mouse_x, in->mouse_y);

    bool l1 = !select_mod && (in->down[BTN_L1] || mouse_fx == 0);
    bool l2 = !select_mod && (in->down[BTN_L2] || mouse_fx == 1);
    bool r1 = !select_mod && (in->down[BTN_R1] || mouse_fx == 2);
    bool r2 = !select_mod && (in->down[BTN_R2] || mouse_fx == 3);
    Performance p = {.degree = -1};

    /* L1 tap cycles the active D-pad voice (Lead Synth, Bass Engine, or Chord Colour).
     * Octave, kill-low and bend stay live on frame 1; holding D-pad + L1 is performance, not a voice change. */
    if (!select_mod && in->down[BTN_L1] &&
        (app->hold_l1.held_for >= TAP_MAX_SECONDS || deg >= 0))
        app->hold_l1.used = true;
    if (!select_mod && (tapped(&app->hold_l1, in, BTN_L1) || (mouse_l1_click && deg < 0))) {
        app_change_dpad_voice(app, 1);
    }

    if (app->shoulder_mode == SHOULDER_DJ) {
        /* DJ: L1 kill lows, L2 build, R1 echo throw, R2 low-pass; L2+R2 tape stop.
         * R1 tap still latches arp patterns. */
        if (!select_mod && in->down[BTN_R1] && app->hold_r1.held_for >= TAP_MAX_SECONDS)
            app->hold_r1.used = true;
        if (!select_mod) {
            arp_tap_cycle(app, in);
            if (mouse_r1_click) {
                InputState fake_tap;
                memset(&fake_tap, 0, sizeof(fake_tap));
                fake_tap.released[BTN_R1] = true;
                app->hold_r1.held_for = 0.05f;
                app->hold_r1.used = app->hold_r1.fired = false;
                arp_tap_cycle(app, &fake_tap);
            }
        }
        p.kill_low = l1;
        p.echo_throw = r1;
        p.tape_stop = l2 && r2;
        p.build = l2 && !p.tape_stop;
        p.lowpass = r2 && !p.tape_stop;
        p.arp_on = app->arp_latched;
    } else if (app->shoulder_mode == SHOULDER_EXPRESS) {
        /* Express: L1 bend (tap = voice), L2 harmony/octave/9th, R1 vibrato (tap = arp, long hold = arp off), R2 gate. */
        if (!select_mod && in->down[BTN_R1]) {
            if (app->arp_latched && !app->hold_r1.fired && app->hold_r1.held_for >= 0.38f) {
                app->hold_r1.fired = true;
                app->hold_r1.used = true;
                app->arp_latched = false;
                app->arp_mode = ARP_UP;
                audio_set_arp_mode(ARP_UP);
                show_toast(app, "ARP OFF");
            } else if (app->hold_r1.held_for >= TAP_MAX_SECONDS) {
                app->hold_r1.used = true;
            }
        }
        if (!select_mod) {
            arp_tap_cycle(app, in);
            if (mouse_r1_click) {
                InputState fake_tap;
                memset(&fake_tap, 0, sizeof(fake_tap));
                fake_tap.released[BTN_R1] = true;
                app->hold_r1.held_for = 0.05f;
                app->hold_r1.used = app->hold_r1.fired = false;
                arp_tap_cycle(app, &fake_tap);
            }
        }
        p.bend = l1;
        p.harmony = l2;
        p.vibrato = r1;
        p.gate = r2;
        p.arp_on = app->arp_latched;
    } else {
        p.octave_up = l1;
        p.tape_stop = l2 && r2;
        p.build = l2 && !p.tape_stop;
        p.filter_open = r2 && !p.tape_stop;
        p.arp_on = select_mod ? app->arp_latched : arp_controls(app, in, deg, mouse_fx == 2);
        if (!select_mod && mouse_r1_click) {
            InputState fake_tap;
            memset(&fake_tap, 0, sizeof(fake_tap));
            fake_tap.released[BTN_R1] = true;
            app->hold_r1.held_for = 0.05f;
            app->hold_r1.used = app->hold_r1.fired = false;
            arp_tap_cycle(app, &fake_tap);
            p.arp_on = app->arp_latched;
        }
    }
    if (deg >= 0) app->latched_deg = deg;

    /* When no D-pad direction is held, arp follows the song's chord progression automatically */
    p.degree = deg;
    send_performance(app, &p);

    /* START: tap = loop record on/off, hold = open clear dialog */
    if (!select_mod && in->down[BTN_START] && !app->hold_start.fired && app->hold_start.held_for >= START_HOLD_SECONDS) {
        app->hold_start.fired = true;
        app_open_clear_menu(app);
    }
    if ((!select_mod && tapped(&app->hold_start, in, BTN_START)) || play_fhit == 1) app_toggle_loop_rec(app);
}

/* R1 tap: latch arp and step patterns, then off */
static void arp_tap_cycle(AppState *app, const InputState *in) {
    if (!tapped(&app->hold_r1, in, BTN_R1)) return;
    char msg[64];
    if (!app->arp_latched) {
        app->arp_latched = true;
    } else if (app->arp_mode + 1 < ARP_COUNT) {
        app->arp_mode = (ArpMode)(app->arp_mode + 1);
    } else {
        app->arp_latched = false;
        app->arp_mode = ARP_UP;
    }
    audio_set_arp_mode(app->arp_mode);
    if (app->arp_latched) {
        snprintf(msg, sizeof(msg), "ARP %d/%d  %s", app->arp_mode + 1, ARP_COUNT, audio_arp_name(app->arp_mode));
    } else {
        snprintf(msg, sizeof(msg), "ARP OFF");
    }
    show_toast(app, msg);
}

/* R1 in default FX mode:
 * - Unlatched: hold = live momentary arp; quick tap = latch arp ON (works even while holding D-pad!)
 * - Latched: quick tap = next arp pattern; hold (0.38s) = unlatch arp OFF immediately */
static bool arp_controls(AppState *app, const InputState *in, int deg, bool mouse_arp) {
    (void)deg;
    if (in->down[BTN_R1]) {
        if (app->arp_latched && !app->hold_r1.fired && app->hold_r1.held_for >= 0.38f) {
            app->hold_r1.fired = true;
            app->hold_r1.used = true;
            app->arp_latched = false;
            app->arp_mode = ARP_UP;
            audio_set_arp_mode(ARP_UP);
            show_toast(app, "ARP OFF");
        } else if (!app->arp_latched && app->hold_r1.held_for >= TAP_MAX_SECONDS) {
            app->hold_r1.used = true;
        }
    }
    arp_tap_cycle(app, in);
    if (app->hold_r1.fired) return mouse_arp;
    return app->arp_latched || in->down[BTN_R1] || mouse_arp;
}

void app_frame_update(AppState *app, InputState *in, float dt) {
    app->tap_clock += dt;
    if (app->quit_arm > 0.0f) {
        app->quit_arm -= dt;
        if (app->quit_arm < 0.0f) app->quit_arm = 0.0f;
    }
    app_update_instrument(app, in, dt);

    app->attract_t += dt;
    if (app->toast_timer > 0.0f) {
        app->toast_timer -= dt;
        if (app->toast_timer < 0.0f) app->toast_timer = 0.0f;
    }
    if (app->loop_lock_flash > 0.0f) {
        app->loop_lock_flash -= dt;
        if (app->loop_lock_flash < 0.0f) app->loop_lock_flash = 0.0f;
    }
    if (app->rec_flash > 0.0f) {
        app->rec_flash -= dt * 4.2f;
        if (app->rec_flash < 0.0f) app->rec_flash = 0.0f;
    }

    audio_sample_viz(&app->viz);
    if (app->loop_rec_armed && app->viz.loop_rec_live) app_on_rec_went_live(app);
    if (app->viz.drop_punch) input_rumble(0xFFFF, 0x9000, 140);
    if (app->playing && app->viz.in_fill && !app->fill_nudged) {
        show_toast(app, "FILL — PLAY OVER IT");
        app->fill_nudged = true;
    }
    app_update_coach(app, in, dt);
}
