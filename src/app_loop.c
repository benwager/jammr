/* Looper UI: arm/lock/clear/undo and the clear-list dialog helpers. */
#include "app_internal.h"

#include <stdio.h>

static void app_clear_loop(AppState *app) {
    audio_clear_loop();
    app->loop_rec = false;
    audio_set_loop_rec(false);
    show_toast(app, "LOOP CLEARED");
    input_rumble(0x6000, 0x6000, 80);
}

/* Wipe the lane selected in either clear menu. An empty lane just says so. */
void app_clear_loop_part(AppState *app) {
    LoopPart part = app->clear_part;
    if (part < 0 || part >= LOOPPART_COUNT) part = LOOPPART_ALL;
    if (!loop_part_has(&app->viz, part)) {
        show_toast(app, part == LOOPPART_ALL ? "LOOP EMPTY" : "EMPTY");
        return;
    }
    if (part == LOOPPART_ALL) {
        app_clear_loop(app);
        return;
    }
    audio_clear_loop_part(part);
    char msg[48];
    if (part == LOOPPART_BASS) snprintf(msg, sizeof(msg), "LOOP BASS CLEARED");
    else if (part == LOOPPART_CHORDS) snprintf(msg, sizeof(msg), "LOOP CHORDS CLEARED");
    else snprintf(msg, sizeof(msg), "LOOP %s CLEARED", audio_loop_part_name(part));
    show_toast(app, msg);
    input_rumble(0x4000, 0x4000, 60);
}

void app_open_clear_menu(AppState *app) {
    app->clear_menu_open = true;
    app->menu_open = false;
    app_release_pads();
    show_toast(app, "CLEAR LOOP");
}

void app_close_clear_menu(AppState *app) {
    app->clear_menu_open = false;
}

static void app_celebrate_loop_lock(AppState *app) {
    show_toast(app, "LOOP LOCKED IN");
    app->toast_timer = 2.4f;
    app->loop_lock_flash = 1.2f;
    input_rumble(0x7000, 0xA000, 110);
}

void app_toggle_loop_rec(AppState *app) {
    /* Cancel an armed countdown */
    if (app->loop_rec_armed) {
        audio_cancel_loop_rec_arm();
        app->loop_rec_armed = false;
        app->loop_rec = false;
        show_toast(app, "REC CANCELLED");
        return;
    }
    /* Lock a live take */
    if (app->loop_rec) {
        app->loop_rec = false;
        audio_set_loop_rec(false);
        app_celebrate_loop_lock(app);
        return;
    }
    if (app->loop_count_in) {
        bool armed = audio_arm_loop_rec_bar();
        app->loop_ui = true;
        if (armed) {
            app->loop_rec_armed = true;
            app->loop_rec = false;
            show_toast(app, "REC ARMED  STARTS ON BAR");
            input_rumble(0x3000, 0x4000, 35);
        } else {
            app->loop_rec_armed = false;
            app->loop_rec = true;
            app_on_rec_went_live(app);
        }
        return;
    }
    audio_arm_loop_rec();
    app->loop_rec_armed = false;
    app->loop_rec = true;
    app->loop_ui = true;
    app_on_rec_went_live(app);
}

void app_on_rec_went_live(AppState *app) {
    static const char *rec_msgs[DPAD_COUNT] = {
        "LOOP REC  LEAD + PADS", "LOOP REC  BASSLINE + PADS", "LOOP REC  CHORDS + PADS"
    };
    app->loop_rec_armed = false;
    app->loop_rec = true;
    show_toast(app, (app->arp_on || app->arp_latched) ? "LOOP REC  ARP + PADS" : rec_msgs[app->dpad_mode]);
    app->rec_flash = 1.0f;
    input_rumble(0x4000, 0x6000, 50);
}

void app_toggle_loop_ui(AppState *app) {
    /* SELECT always leaves the roll. An arm is cancelled; a live take is locked on the way out. */
    if (app->loop_rec_armed) {
        audio_cancel_loop_rec_arm();
        app->loop_rec_armed = false;
        app->loop_rec = false;
        app->loop_ui = false;
        show_toast(app, "REC CANCELLED");
        return;
    }
    if (app->loop_rec) {
        app->loop_rec = false;
        audio_set_loop_rec(false);
        app->loop_ui = false;
        app_celebrate_loop_lock(app);
        return;
    }
    app->loop_ui = !app->loop_ui;
    show_toast(app, app->loop_ui ? "LOOPER" : "LOOPER CLOSED");
}

void app_undo_loop(AppState *app) {
    if (!audio_undo_loop()) {
        show_toast(app, "NOTHING TO UNDO");
        return;
    }
    show_toast(app, "LOOP UNDO");
    input_rumble(0x5000, 0x5000, 70);
}
