/* Public app helpers used across UI and audio wiring. */
#include "app_internal.h"

#include <stdio.h>
#include <string.h>

void app_reset_repeat(AppState *app) {
    memset(app->rep_hold, 0, sizeof(app->rep_hold));
    memset(app->rep_next, 0, sizeof(app->rep_next));
}

bool app_repeat_btn(AppState *app, const InputState *in, BtnId b, float dt) {
    if (in->pressed[b]) {
        app->rep_hold[b] = 0.0f;
        app->rep_next[b] = 0.28f;
        return true;
    }
    if (!in->down[b]) {
        app->rep_hold[b] = 0.0f;
        app->rep_next[b] = 0.0f;
        return false;
    }
    app->rep_hold[b] += dt;
    if (app->rep_hold[b] >= app->rep_next[b]) {
        float rate = app->rep_hold[b] > 1.15f ? 0.032f : 0.058f;
        app->rep_next[b] = app->rep_hold[b] + rate;
        return true;
    }
    return false;
}

void show_toast(AppState *app, const char *msg) {
    snprintf(app->toast_text, sizeof(app->toast_text), "%s", msg);
    app->toast_timer = 1.8f;
}

void set_cart(AppState *app, CartId id) {
    if (!audio_cart_valid(id)) id = 0;
    app->cart_id = id;
    app->bpm = audio_cart_bpm(id);
    app->swing_pct = audio_cart_swing(id);
    app->synth_engine = audio_cart_default_synth(id);
    audio_set_cart(id);
}

void set_cartridge(AppState *app, Vibe v) {
    set_cart(app, (CartId)((v >= 0 && v < VIBE_COUNT) ? v : 0));
}

void send_performance(AppState *app, const Performance *p) {
    app->perf = *p;
    app->octave_up = p->octave_up;
    app->arp_on = p->arp_on;
    app->stutter_on = p->build;
    app->filter_open = p->filter_open;
    app->tape_stop = p->tape_stop;
    audio_set_performance(p);
}
