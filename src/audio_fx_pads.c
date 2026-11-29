/* FX pad voices: air horn, laser, dub siren (rewind is tape playback in the mix). */
#include "audio_internal.h"

void fx_pad_event(PadId pad, bool down) {
    switch (pad) {
    case PAD_STAB:
        if (down) {
            g.horn_on = true;
            g.horn_t = 0.0f;
        }
        break;
    case PAD_BOOM:
        if (down) {
            g.laser_on = true;
            g.laser_t = 0.0f;
        }
        break;
    case PAD_ROLL:
        break;
    case PAD_BREAK:
        if (down && g.playing && !g.rewinding) {
            g.rewinding = true;
            g.rewind_speed = 0.6f;
            g.rewind_t = 0.0f;
            g.tape_pos = (double)((g.tape_w - 1) & (TAPE_MAX - 1));
            cancel_drop();
        } else if (!down && g.rewinding) {
            g.rewinding = false;
            g.beats = 0.0;
            g.last_step = -1;
            g.arp_tick3 = -1;
            g.tape_fade = 0.0f;
            drop_impact();
        }
        break;
    default:
        break;
    }
    if (down) g.viz_pads[pad] = 1.0f;
}

void render_fx_pads(float dt, float *ol, float *or_, float *dsl, float *dsr, float *rs) {
    /* Air horn: bap-bap-baaaap, the last blast lasts while A is held */
    if (g.horn_on || g.horn_env > 0.001f) {
        g.horn_t += dt;
        float target = 0.0f;
        if (g.horn_on) {
            float t = g.horn_t;
            bool held = g.pad_down[PAD_STAB];
            if (t < 0.09f || (t >= 0.13f && t < 0.22f)) target = 1.0f;
            else if (t >= 0.26f && (held || t < 0.62f)) target = 1.0f;
            else if (t >= 0.26f) g.horn_on = false;
        }
        g.horn_env += (target - g.horn_env) * 0.006f;
        float hz = midi_to_hz((float)(KEY_BASE[g.key] + 31)) * (1.0f - 0.05f * (1.0f - g.horn_env));
        static const float DET[4] = {1.0f, 1.007f, 0.993f, 0.5f};
        float s = 0.0f;
        for (int u = 0; u < 4; u++) {
            float d = hz * DET[u] * dt;
            g.horn_ph[u] = wrap1(g.horn_ph[u] + d);
            s += osc_saw(g.horn_ph[u], d) * (u == 3 ? 0.5f : 0.33f);
        }
        float lp;
        svf_process(&g.horn_f, s, 2800.0f, 0.3f, &lp, NULL, NULL);
        float o = fast_tanh(lp * 1.8f) * g.horn_env * 0.24f;
        *ol += o;
        *or_ += o;
        *dsl += o * 0.6f;
        *dsr += o * 0.6f;
        *rs += o * 0.4f;
    }

    /* Laser: square wave diving from 2.4 kHz, drenched in echo */
    if (g.laser_on) {
        g.laser_t += dt;
        float T = 0.28f;
        if (g.laser_t >= T) {
            g.laser_on = false;
        } else {
            float f = 2400.0f * expf(-g.laser_t * 14.0f) + 120.0f;
            float d = f * dt;
            g.laser_ph = wrap1(g.laser_ph + d);
            float o = osc_pulse(g.laser_ph, d, 0.5f) * (1.0f - g.laser_t / T) * 0.13f;
            *ol += o;
            *or_ += o;
            *dsl += o * 0.9f;
            *dsr += o * 0.9f;
        }
    }

    /* Dub siren: rising sweeps while X is held */
    bool siren_held = g.pad_mode == PADMODE_FX && g.pad_down[PAD_ROLL];
    g.siren_env += ((siren_held ? 1.0f : 0.0f) - g.siren_env) * (siren_held ? 0.004f : 0.0006f);
    if (g.siren_env > 0.001f) {
        g.siren_lfo = wrap1(g.siren_lfo + 2.6f * dt);
        float f = 420.0f * powf(2.0f, 1.4f * g.siren_lfo);
        g.siren_ph = wrap1(g.siren_ph + f * dt);
        float bp;
        svf_process(&g.siren_f, fast_tanh(sinf(g.siren_ph * TAU_F) * 3.0f), f * 1.5f, 0.2f, &bp, NULL, NULL);
        float o = bp * g.siren_env * 0.16f;
        *ol += o;
        *or_ += o;
        *dsl += o;
        *dsr += o;
        *rs += o * 0.3f;
    }
}

