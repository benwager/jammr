/* Shared offline render helpers and AppState/Engine sync for --verify. */
#include "verify_internal.h"

float verify_rms(const float *stereo, int frames) {
    double sum = 0.0;
    for (int i = 0; i < frames * 2; i++) sum += (double)stereo[i] * stereo[i];
    return (float)sqrt(sum / (double)(frames * 2));
}

static void save_frame_bmp(SDL_Renderer *ren, const char *path) {
    SDL_Surface *shot = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 24, SDL_PIXELFORMAT_RGB24);
    if (!shot) return;
    if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_RGB24, shot->pixels, shot->pitch) == 0) {
        SDL_SaveBMP(shot, path);
    }
    SDL_FreeSurface(shot);
}

void verify_render_seconds(float secs) {
    static float buf[2048 * 2];
    int frames = (int)(secs * SAMPLE_RATE);
    while (frames > 0) {
        int n = frames > 2048 ? 2048 : frames;
        audio_render_frames_offline(buf, n);
        frames -= n;
    }
}

void verify_snapshot(SDL_Renderer *ren, AppState *app, const InputState *in, const char *dir, const char *name) {
    char path[512];
    audio_sample_viz(&app->viz);
    viz_update(0.016f, app);
    viz_draw(ren, app, in);
    snprintf(path, sizeof(path), "%s/%s.bmp", dir, name);
    save_frame_bmp(ren, path);
    SDL_RenderPresent(ren);
}

void verify_set_perf(int deg, bool oct, bool arp, bool build, bool filt, bool tape) {
    Performance p = {.degree = deg, .octave_up = oct, .arp_on = arp, .build = build,
                     .filter_open = filt, .tape_stop = tape};
    audio_set_performance(&p);
}

float verify_rms_for(float secs) {
    static float buf[2048 * 2];
    int frames = (int)(secs * SAMPLE_RATE);
    double sum = 0.0;
    int total = frames;
    while (frames > 0) {
        int n = frames > 2048 ? 2048 : frames;
        audio_render_frames_offline(buf, n);
        for (int i = 0; i < n * 2; i++) sum += (double)buf[i] * buf[i];
        frames -= n;
    }
    float v = (float)sqrt(sum / (double)(total * 2));
    return isfinite(v) ? v : 99.0f;
}

/* RMS of the sample-to-sample difference: a rough measure of treble */
float verify_treble_for(float secs) {
    static float buf[2048 * 2];
    int frames = (int)(secs * SAMPLE_RATE);
    double sum = 0.0;
    int total = frames;
    float prev = 0.0f;
    while (frames > 0) {
        int n = frames > 2048 ? 2048 : frames;
        audio_render_frames_offline(buf, n);
        for (int i = 0; i < n; i++) {
            float d = buf[i * 2] - prev;
            prev = buf[i * 2];
            sum += (double)d * d;
        }
        frames -= n;
    }
    return (float)sqrt(sum / (double)total);
}

/* Render until the playhead is in the middle of a bar (well past the downbeat) */
void verify_seek_mid_bar(AppState *app) {
    for (int i = 0; i < 400; i++) {
        verify_render_seconds(0.01f);
        audio_sample_viz(&app->viz);
        int s16 = app->viz.step32 & 15;
        if (s16 >= 5 && s16 <= 9) return;
    }
}


void verify_set_backing(AppState *app, BackingMode b) {
    app->backing = b;
    audio_set_backing(b);
}

void verify_set_key(AppState *app, MusicKey k) {
    app->key = k;
    audio_set_key(k);
}

void verify_set_pad_mode(AppState *app, PadMode m) {
    app->pad_mode = m;
    audio_set_pad_mode(m);
}

void verify_set_dpad_mode(AppState *app, DpadMode m) {
    app->dpad_mode = m;
    audio_set_dpad_mode(m);
}

void verify_set_loop_rec(AppState *app, bool on) {
    app->loop_rec = on;
    audio_set_loop_rec(on);
}
