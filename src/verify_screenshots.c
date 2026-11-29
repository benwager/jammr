/* UI screenshot gallery for --verify. */
#include "verify_internal.h"
#include "app_internal.h"

int verify_run_screenshots(SDL_Renderer *ren, AppState *app, const char *dir, int *failures) {
    (void)failures;

    /* Screenshot: Sunset House with a multi-lane loop (Lead + Arp + Bass + Chords + Drums) */
    set_cartridge(app, VIBE_HOUSE);
    verify_set_backing(app, BACKING_FULL);
    audio_clear_loop();
    verify_set_loop_rec(app, true);
    app->arp_latched = true;
    app->arp_on = true;
    audio_set_arp_mode(ARP_UP);
    verify_set_perf(-1, false, true, false, false, false);
    verify_render_seconds(60.0f / app->bpm * 4.0f); /* record 1 bar of Arp onto ARP lane */
    app->arp_latched = false;
    app->arp_on = false;
    verify_set_perf(-1, false, false, false, false, false);

    verify_set_dpad_mode(app, DPAD_CHORDS);
    verify_set_perf(0, false, false, false, false, false);
    verify_render_seconds(60.0f / app->bpm * 2.0f);
    verify_set_perf(-1, false, false, false, false, false);

    verify_set_dpad_mode(app, DPAD_BASS);
    verify_set_perf(0, false, false, false, false, false);
    verify_render_seconds(60.0f / app->bpm * 1.0f);
    verify_set_perf(4, false, false, false, false, false);
    verify_render_seconds(60.0f / app->bpm * 1.0f);
    verify_set_perf(-1, false, false, false, false, false);

    verify_set_dpad_mode(app, DPAD_LEAD);
    const int pattern[8] = {PAD_BOOM, -1, PAD_BREAK, PAD_STAB, PAD_BOOM, -1, PAD_ROLL, PAD_STAB};
    float step = 60.0f / app->bpm / 2.0f;
    for (int i = 0; i < 16; i++) {
        int p = pattern[i % 8];
        if (p >= 0) audio_pad((PadId)p, true);
        if (i % 3 == 0) verify_set_perf((i / 3) % 8, false, false, false, false, false);
        verify_render_seconds(0.05f);
        if (p >= 0) audio_pad((PadId)p, false);
        verify_render_seconds(step - 0.05f);
    }
    verify_set_perf(4, false, false, false, false, false);
    audio_pad(PAD_BOOM, true);
    verify_render_seconds(0.05f);
    InputState in;
    memset(&in, 0, sizeof(in));
    in.down[BTN_UP] = true;
    in.down[BTN_B] = true;
    app->toast_timer = 0.0f;
    verify_snapshot(ren, app, &in, dir, "jam_house");
    audio_pad(PAD_BOOM, false);

    /* Screenshot: Warehouse 303 build-up with the arp latched */
    verify_set_loop_rec(app, false);
    set_cartridge(app, VIBE_ACID);
    app->arp_latched = true;
    app->arp_on = true;
    app->arp_mode = ARP_TRANCE;
    audio_set_arp_mode(ARP_TRANCE);
    Performance acid = {.degree = 6, .arp_on = true, .filter_open = true};
    send_performance(app, &acid);
    verify_render_seconds(1.0f);
    audio_pad(PAD_ROLL, true);
    verify_render_seconds(2.0f);
    memset(&in, 0, sizeof(in));
    in.down[BTN_X] = true;
    in.down[BTN_R2] = true;
    in.down[BTN_RIGHT] = true;
    verify_snapshot(ren, app, &in, dir, "roll_acid");
    audio_pad(PAD_ROLL, false);
    verify_render_seconds(0.3f);
    app->arp_latched = app->arp_on = app->filter_open = false;
    app->arp_mode = ARP_UP;
    audio_set_arp_mode(ARP_UP);
    verify_set_perf(-1, false, false, false, false, false);

    /* Screenshot: Berlin Dub breakdown with a held chord pad */
    set_cartridge(app, VIBE_DUB);
    verify_set_key(app, KEY_D);
    verify_render_seconds(1.0f);
    audio_pad(PAD_BREAK, true);
    audio_pad(PAD_STAB, true);
    verify_render_seconds(1.5f);
    memset(&in, 0, sizeof(in));
    in.down[BTN_Y] = true;
    in.down[BTN_A] = true;
    show_toast(app, "ARP 3/6  TRANCE");
    verify_snapshot(ren, app, &in, dir, "breakdown_dub");
    audio_pad(PAD_BREAK, false);
    audio_pad(PAD_STAB, false);

    /* Screenshots: the settings menu, then drum kit mode */
    verify_render_seconds(1.0f);
    memset(&in, 0, sizeof(in));
    app->toast_timer = 0.0f;
    app->menu_open = true;
    app->menu_sel = MENU_PADS;
    app->pad_mode = PADMODE_DRUMKIT;
    verify_snapshot(ren, app, &in, dir, "menu");
    app->menu_open = false;

    /* Full-screen Cartridge Deck + all 5 Studio workspaces */
    {
        CartId copy = audio_cart_duplicate(VIBE_ACID);
        if (copy >= 0) {
            set_cart(app, copy);
            verify_render_seconds(0.25f);
            audio_sample_viz(&app->viz);
        }
        app->cart_menu_open = true;
        app->cart_menu_sel = copy >= 0 ? audio_cart_index(copy) : 0;
        app->cart_menu_scroll = 0;
        verify_snapshot(ren, app, &in, dir, "cart_manage");

        if (copy >= 0) {
            app->cart_menu_open = false;
            app->cart_edit_open = true;
            app->cart_edit_id = copy;
            app->cart_edit_page = CART_PAGE_BEAT;
            app->cart_edit_pat_row = 4;
            app->cart_edit_pat_bar = 0;
            app->cart_edit_pat_step = 4;
            /* Seed jump-up wobble + strum/chop preview into copy for rich visual check */
            {
                InputState sev;
                memset(&sev, 0, sizeof(sev));
                sev.pressed[BTN_Y] = sev.down[BTN_Y] = true;
                for (int k = 0; k < 3; k++) app_update_cart_menu(app, &sev, 0.016f);
                app->cart_edit_pat_step = 6;
                memset(&sev, 0, sizeof(sev));
                sev.pressed[BTN_X] = sev.down[BTN_X] = true;
                for (int k = 0; k < 9; k++) app_update_cart_menu(app, &sev, 0.016f); /* -5 */
                app->cart_edit_pat_row = 5;
                app->cart_edit_pat_step = 4;
                app_update_cart_menu(app, &sev, 0.016f);
                app_update_cart_menu(app, &sev, 0.016f); /* +8 */
                memset(&sev, 0, sizeof(sev));
                sev.pressed[BTN_Y] = sev.down[BTN_Y] = true;
                app_update_cart_menu(app, &sev, 0.016f); /* CP = CHOP */
                app->cart_edit_pat_step = 8;
                memset(&sev, 0, sizeof(sev));
                sev.pressed[BTN_X] = sev.down[BTN_X] = true;
                for (int k = 0; k < 6; k++) app_update_cart_menu(app, &sev, 0.016f); /* IV */
                memset(&sev, 0, sizeof(sev));
                sev.pressed[BTN_Y] = sev.down[BTN_Y] = true;
                app_update_cart_menu(app, &sev, 0.016f);
                app_update_cart_menu(app, &sev, 0.016f); /* UP = STRUM UP */
                app->cart_edit_pat_row = 5;
                app->cart_edit_pat_step = 8;
                app->toast_timer = 0.0f;
            }
            verify_render_seconds(0.4f);
            audio_sample_viz(&app->viz);
            verify_snapshot(ren, app, &in, dir, "cart_edit");

            app->cart_edit_page = CART_PAGE_HARMONY;
            app->cart_edit_col = 1;
            app->cart_edit_field = 1;
            verify_snapshot(ren, app, &in, dir, "cart_edit_harmony");

            app->cart_edit_page = CART_PAGE_SYNTH;
            app->cart_edit_field = 9;
            verify_snapshot(ren, app, &in, dir, "cart_edit_synth");

            app->cart_edit_page = CART_PAGE_DRUMS;
            app->cart_edit_field = 3;
            verify_snapshot(ren, app, &in, dir, "cart_edit_kit");

            app->cart_edit_page = CART_PAGE_MIX;
            app->cart_edit_field = 6;
            verify_snapshot(ren, app, &in, dir, "cart_edit_mix");

            app->cart_rename_mode = true;
            app->cart_rename_cursor = 39;
            verify_snapshot(ren, app, &in, dir, "cart_edit_rename");
            app->cart_rename_mode = false;

            app->cart_edit_open = false;
            audio_cart_delete(copy);
        }
        app->cart_menu_open = false;
        set_cartridge(app, VIBE_DUB);
    }

    audio_trigger_drum(DRUM_SNARE, 1.0f, false);
    verify_render_seconds(0.03f);
    in.down[BTN_Y] = true;
    in.down[BTN_DOWN] = true;
    verify_set_perf(0, false, false, false, false, false);
    verify_render_seconds(0.05f);
    verify_snapshot(ren, app, &in, dir, "drumkit");
    verify_set_perf(-1, false, false, false, false, false);

    /* Screenshot: bassline mode with DJ shoulders, kill-lows held */
    set_cartridge(app, VIBE_FUNK);
    verify_set_pad_mode(app, PADMODE_PERFORM);
    verify_set_dpad_mode(app, DPAD_BASS);
    app->shoulder_mode = SHOULDER_DJ;
    audio_set_backing(BACKING_FULL);
    verify_render_seconds(1.5f);
    {
        /* record a two-bar loop: chords, then a bassline, then a little lead */
        float step_s = 15.0f / app->bpm;
        audio_clear_loop();
        for (int i = 0; i < 8000; i++) {
            verify_render_seconds(0.002f);
            audio_sample_viz(&app->viz);
            if (app->viz.step32 == 0) break;
        }
        audio_set_loop_rec(true);
        audio_set_dpad_mode(DPAD_CHORDS);
        const int prog[4] = {0, 4, 2, 6};
        for (int i = 0; i < 4; i++) {
            verify_set_perf(prog[i], false, false, false, false, false);
            verify_render_seconds(step_s * 7.6f);
            verify_set_perf(-1, false, false, false, false, false);
            verify_render_seconds(step_s * 0.4f);
        }
        audio_set_dpad_mode(DPAD_BASS);
        const int bl[8] = {0, 0, 4, 2, 2, 6, 4, 1};
        for (int i = 0; i < 8; i++) {
            verify_set_perf(bl[i], false, false, false, false, false);
            verify_render_seconds(step_s * (i & 1 ? 1.6f : 2.6f));
            verify_set_perf(-1, false, false, false, false, false);
            verify_render_seconds(step_s * (i & 1 ? 0.4f : 1.4f));
        }
        audio_set_dpad_mode(DPAD_LEAD);
        for (int i = 0; i < 6; i++) {
            verify_set_perf((i * 3) % 8, false, false, false, false, false);
            verify_render_seconds(step_s * 1.5f);
            verify_set_perf(-1, false, false, false, false, false);
            verify_render_seconds(step_s * 3.5f);
        }
        audio_set_loop_rec(false);
        audio_set_dpad_mode(DPAD_BASS);
        verify_render_seconds(step_s * 10.0f);
    }
    Performance bass = {.degree = 2, .kill_low = true};
    send_performance(app, &bass);
    verify_render_seconds(0.4f);
    memset(&in, 0, sizeof(in));
    in.down[BTN_RIGHT] = true;
    in.down[BTN_L1] = true;
    app->toast_timer = 0.0f;
    verify_snapshot(ren, app, &in, dir, "bass_dj");
    Performance idle = {.degree = -1};
    send_performance(app, &idle);

    /* Screenshot: chords mode, Express shoulders and FX pads, air horn going */
    set_cartridge(app, VIBE_LOFI);
    verify_set_dpad_mode(app, DPAD_CHORDS);
    app->shoulder_mode = SHOULDER_EXPRESS;
    verify_set_pad_mode(app, PADMODE_FX);
    verify_render_seconds(1.5f);
    Performance chords = {.degree = 6, .harmony = true, .gate = true};
    send_performance(app, &chords);
    audio_pad(PAD_STAB, true);
    verify_render_seconds(0.3f);
    memset(&in, 0, sizeof(in));
    in.down[BTN_LEFT] = true;
    in.down[BTN_L2] = true;
    in.down[BTN_R2] = true;
    in.down[BTN_A] = true;
    verify_snapshot(ren, app, &in, dir, "chords_express");
    audio_pad(PAD_STAB, false);
    send_performance(app, &idle);

    /* Screenshot: build released mid-bar, counting down to the drop */
    set_cartridge(app, VIBE_HOUSE);
    verify_set_dpad_mode(app, DPAD_LEAD);
    app->shoulder_mode = SHOULDER_FX;
    verify_set_pad_mode(app, PADMODE_PERFORM);
    verify_render_seconds(1.0f);
    Performance build = {.degree = -1, .build = true};
    send_performance(app, &build);
    verify_render_seconds(4.0f);
    verify_seek_mid_bar(app);
    send_performance(app, &idle);
    verify_render_seconds(0.1f);
    memset(&in, 0, sizeof(in));
    verify_snapshot(ren, app, &in, dir, "drop_countdown");


    return 0;
}
