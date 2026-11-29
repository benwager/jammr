#ifndef JAMMR_VERIFY_INTERNAL_H
#define JAMMR_VERIFY_INTERNAL_H

/* Private to the verify modules. Public entry is verify.h. */

#include "verify.h"
#include "app.h"
#include "audio.h"
#include "input.h"
#include "viz.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond, ...) do { \
    printf(__VA_ARGS__); printf(" %s\n", (cond) ? "PASS" : "FAIL"); \
    if (!(cond)) (*failures)++; \
} while (0)

float verify_rms(const float *stereo, int frames);
void verify_render_seconds(float secs);
void verify_snapshot(SDL_Renderer *ren, AppState *app, const InputState *in,
                     const char *dir, const char *name);
void verify_set_perf(int deg, bool oct, bool arp, bool build, bool filt, bool tape);
float verify_rms_for(float secs);
float verify_treble_for(float secs);
void verify_seek_mid_bar(AppState *app);

/* Keep AppState and Engine in sync (verify is a second client of both). */
void verify_set_backing(AppState *app, BackingMode b);
void verify_set_key(AppState *app, MusicKey k);
void verify_set_pad_mode(AppState *app, PadMode m);
void verify_set_dpad_mode(AppState *app, DpadMode m);
void verify_set_loop_rec(AppState *app, bool on);

int verify_run_audio(SDL_Renderer *ren, AppState *app, const char *dir, int *failures);
int verify_run_screenshots(SDL_Renderer *ren, AppState *app, const char *dir, int *failures);

#endif
