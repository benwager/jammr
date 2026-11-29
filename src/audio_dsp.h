#ifndef JAMMR_AUDIO_DSP_H
#define JAMMR_AUDIO_DSP_H

/* Shared DSP primitives for the audio modules. */

#include "common.h"

#include <math.h>

/* =========================================================================
 * DSP primitives
 * ========================================================================= */

static inline float wrap1(float p) {
    return p - floorf(p);
}

static inline float midi_to_hz(float midi) {
    return 440.0f * powf(2.0f, (midi - 69.0f) * (1.0f / 12.0f));
}

static inline float fast_tanh(float x) {
    if (x < -3.0f) return -1.0f;
    if (x > 3.0f) return 1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline float poly_blep(float t, float dt) {
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float osc_saw(float phase, float dt) {
    return 2.0f * phase - 1.0f - poly_blep(phase, dt);
}

static inline float osc_pulse(float phase, float dt, float pw) {
    float v = (phase < pw) ? 1.0f : -1.0f;
    v += poly_blep(phase, dt);
    v -= poly_blep(wrap1(phase + 1.0f - pw), dt);
    return v;
}

typedef struct {
    float ic1eq;
    float ic2eq;
} SvfState;

static inline void svf_process(SvfState *s, float in, float cutoff, float res,
                               float *lp, float *bp, float *hp) {
    float fc = clampf(cutoff, 30.0f, SAMPLE_RATE * 0.44f);
    float g = tanf(PI_F * fc / (float)SAMPLE_RATE);
    float k = 2.0f - 1.92f * clampf(res, 0.0f, 0.96f);
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = in - s->ic2eq;
    float v1 = a1 * s->ic1eq + a2 * v3;
    float v2 = s->ic2eq + a2 * s->ic1eq + a3 * v3;
    s->ic1eq = 2.0f * v1 - s->ic1eq;
    s->ic2eq = 2.0f * v2 - s->ic2eq;
    if (lp) *lp = v2;
    if (bp) *bp = v1;
    if (hp) *hp = in - k * v1 - v2;
}


#endif
