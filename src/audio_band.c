/* Backing band: automated chords, bass triggers, ambient bed, and the mix of those. */
#include "audio_internal.h"

void trigger_chord_step(int root, bool oct_up, float strength, int artic) {
    const Cartridge *c = cart_active();
    int base = KEY_BASE[g.key] + 12 + (oct_up ? 12 : 0);
    for (int n = 0; n < 4; n++) {
        g.chords.freq[n] = midi_to_hz((float)(base + scale_semi(c->scale_id, root + 2 * n)));
    }
    float gap = clampf((60.0f / fmaxf(g.bpm, 60.0f)) * 0.068f, 0.020f, 0.044f);
    g.chords.decay_mul = 1.0f;
    g.chords.bright_boost = oct_up ? 0.15f : 0.0f;
    g.chords.att_rate = 260.0f; /* ~3.8ms click-free re-strike snap */
    g.chords.fenv = 1.0f;

    switch (artic) {
    case CHORD_ART_CHOP:
        for (int n = 0; n < 4; n++) {
            g.chords.v_delay[n] = 0.004f * (float)n;
            g.chords.v_env[n] = fminf(1.25f, strength * 1.18f);
            g.chords.v_lvl[n] *= 0.22f;
        }
        g.chords.decay_mul = 4.2f;
        g.chords.bright_boost += 0.45f;
        break;
    case CHORD_ART_STRUM_UP:
        for (int n = 0; n < 4; n++) {
            g.chords.v_delay[n] = gap * (float)n;
            g.chords.v_env[n] = strength * (0.90f + 0.06f * (float)n);
            g.chords.v_lvl[n] *= 0.25f;
        }
        g.chords.decay_mul = 0.92f;
        g.chords.bright_boost += 0.22f;
        break;
    case CHORD_ART_STRUM_DOWN:
        for (int n = 0; n < 4; n++) {
            g.chords.v_delay[n] = gap * (float)(3 - n);
            g.chords.v_env[n] = strength * (1.06f - 0.05f * (float)n);
            g.chords.v_lvl[n] *= 0.25f;
        }
        g.chords.decay_mul = 0.92f;
        g.chords.bright_boost += 0.18f;
        break;
    case CHORD_ART_ROLL:
        for (int n = 0; n < 4; n++) {
            g.chords.v_delay[n] = gap * 1.85f * (float)n;
            g.chords.v_env[n] = strength * (0.88f + 0.07f * (float)n);
            g.chords.v_lvl[n] *= 0.22f;
        }
        g.chords.decay_mul = 0.85f;
        g.chords.bright_boost += 0.28f;
        break;
    case CHORD_ART_SWELL:
        for (int n = 0; n < 4; n++) {
            g.chords.v_delay[n] = 0.0f;
            g.chords.v_env[n] = strength * 1.05f;
            g.chords.v_lvl[n] = fminf(g.chords.v_lvl[n], 0.06f);
        }
        g.chords.decay_mul = 0.62f;
        g.chords.bright_boost -= 0.06f;
        g.chords.att_rate = 7.5f;
        g.chords.fenv = 0.40f;
        break;
    case CHORD_ART_STRAIGHT:
    default:
        for (int n = 0; n < 4; n++) {
            g.chords.v_delay[n] = 0.0f;
            g.chords.v_env[n] = strength;
            g.chords.v_lvl[n] *= 0.28f;
        }
        break;
    }
    g.chords.env = fmaxf(g.chords.env, strength);
    g.viz_chord = fmaxf(g.viz_chord, strength);
}

void trigger_chord(int slot, float strength) {
    trigger_chord_step(chord_root_cart(g.cart_id, slot), false, strength, CHORD_ART_STRAIGHT);
}

void trigger_bass_ex(char ch, char wob_ch) {
    const Cartridge *c = cart_active();
    int root = harmony_root();
    int off = 0;
    if (!audio_bass_step_info(ch, &off, NULL, NULL, NULL)) return;
    int rootm = KEY_BASE[g.key] + scale_semi(c->scale_id, root);
    while (rootm > 45) rootm -= 12;
    while (rootm < 33) rootm += 12;
    int midi = rootm + scale_semi(c->scale_id, root + off) - scale_semi(c->scale_id, root);
    g.bass.target = midi_to_hz((float)midi);
    bool fresh = (g.bass.freq < 15.0f || g.bass.env < 0.02f);
    if (fresh) g.bass.freq = g.bass.target;

    float wob = -1.0f;
    switch (wob_ch) {
    case 'h': case 'H': wob = 0.0f; break;
    case '1': wob = 1.0f; break;
    case '2': wob = 2.0f; break;
    case '3': wob = 3.0f; break;
    case '4': wob = 4.0f; break;
    case '6': wob = 6.0f; break;
    default:  wob = -1.0f; break;
    }
    if (wob > 0.0f && (fresh || g.seq_paused || fabsf(wob - g.bass.wob_override) > 0.05f)) {
        g.bass.wob_ph = 0.0f;
    }
    g.bass.wob_override = wob;
    g.bass.env = 1.0f;
    g.bass.accent = (ch >= 'A' && ch <= 'Z');
    g.bass.fenv = g.bass.accent ? 1.0f : 0.6f;
    g.viz_bass = 1.0f;
}

/* Ambient pad bed: the attract-screen pad on the current chord. Pure sines (low root, root,
 * 3rd, 5th, 7th, high shimmer) that breathe to silence in time with the tempo. A new chord is
 * only taken while the pad is silent, so it never slides or jumps in pitch. */
static void render_bed(float dt, float sc_gain, float chord_gain, float *ol, float *or_,
                       float *rs, float *dsl, float *dsr, float *chord_pk) {
    static const float LEVEL[BED_VOICES] = {0.55f, 1.0f, 0.85f, 0.75f, 0.55f, 0.40f};
    static const float PAN_L[BED_VOICES] = {1.0f, 1.0f, 1.15f, 0.85f, 1.2f, 0.8f};
    const Cartridge *c = cart_active();
    bool on = c->pulse_beats > 0.0f && g.backing == BACKING_FULL;
    g.bed_env += ((on ? 1.0f : 0.0f) - g.bed_env) * clampf(dt * 0.8f, 0.0f, 1.0f);
    if (g.bed_env < 0.0005f) return;

    int root = harmony_root();
    int low = KEY_BASE[g.key] + scale_semi(c->scale_id, root);
    while (low > 50) low -= 12;
    float target[BED_VOICES];
    target[0] = midi_to_hz((float)low);
    for (int n = 0; n < 4; n++) {
        target[n + 1] = midi_to_hz((float)(KEY_BASE[g.key] + 12 + scale_semi(c->scale_id, root + 2 * n)));
    }
    /* high shimmer voice an octave above the 5th */
    target[5] = midi_to_hz((float)(KEY_BASE[g.key] + 24 + scale_semi(c->scale_id, root + 4)));

    float pb = c->pulse_beats > 0.0f ? c->pulse_beats : 4.0f;
    float swell = 0.5f - 0.5f * cosf((float)fmod(g.beats / (double)pb, 1.0) * TAU_F);
    float pulse = 1.0f - c->pulse_depth + c->pulse_depth * swell;

    /* chord changed: wait for (or fade to) silence, then take the new notes */
    bool changed = false;
    for (int n = 0; n < BED_VOICES; n++) changed = changed || fabsf(target[n] - g.bed_freq[n]) > 0.01f;
    g.bed_duck += ((changed ? 0.0f : 1.0f) - g.bed_duck) * clampf(dt * (changed ? 30.0f : 4.0f), 0.0f, 1.0f);
    if (changed && pulse * g.bed_duck < 0.004f) {
        for (int n = 0; n < BED_VOICES; n++) g.bed_freq[n] = target[n];
    }

    /* R2 filter (FX) or DJ low-pass: soft octave shimmer on the upper notes */
    float shimmer_src = clampf(g.smooth_filter - 0.15f, 0.0f, 1.0f);
    if (g.lowpass) shimmer_src = fmaxf(shimmer_src, 0.70f);
    float shimmer = 0.35f * shimmer_src;
    float thick = c->bed_thick;
    float detune = c->bed_detune;
    float l = 0.0f, r = 0.0f;
    for (int n = 0; n < BED_VOICES; n++) {
        float f = g.bed_freq[n] * (1.0f + ((n & 1) ? detune : -detune));
        g.bed_ph[n] = wrap1(g.bed_ph[n] + f * dt);
        float p = g.bed_ph[n] * TAU_F;
        float harm = (n >= 2) ? shimmer * sinf(2.0f * p) : 0.0f;
        if (n >= 4) harm += 0.12f * sinf(3.0f * p); /* soft odd harmonic on high voices */
        float s = (sinf(p) + harm) * LEVEL[n];
        l += s * PAN_L[n];
        r += s * (2.0f - PAN_L[n]);
    }
    float a = BED_LEVEL * thick * pulse * g.bed_duck * g.bed_env * (0.7f + 0.3f * sc_gain) * chord_gain;
    *ol += l * a;
    *or_ += r * a;
    *rs += (l + r) * a * (0.9f + 0.4f * c->space);
    if (c->echo_send > 0.001f) {
        *dsl += l * a * c->echo_send * 0.45f;
        *dsr += r * a * c->echo_send * 0.45f;
    }
    if (chord_pk) *chord_pk = fmaxf(*chord_pk, (fabsf(l) + fabsf(r)) * 0.5f * a);
}

void render_backing(float dt, float sc_gain, float chord_gain, float bass_gain,
                    float *ol, float *or_, float *rs, float *dsl, float *dsr,
                    float *chord_pk, float *bass_pk) {
    const Cartridge *c = cart_active();
    render_bed(dt, sc_gain, chord_gain, ol, or_, rs, dsl, dsr, chord_pk);

    if (g.chords.env > 0.001f) {
        float dmul = g.chords.decay_mul > 0.01f ? g.chords.decay_mul : 1.0f;
        float drate = fmaxf(c->chord_decay * dmul, 0.2f) * (1.0f - 0.8f * g.smooth_break);
        g.chords.fenv *= expf(-dt * 9.5f);
        float cl = 0.0f, cr = 0.0f;
        float max_env = 0.0f;
        bool all_peaked = true;

        for (int n = 0; n < 4; n++) {
            if (g.chords.v_delay[n] > 0.0f) {
                g.chords.v_delay[n] -= dt;
                if (g.chords.v_delay[n] <= 0.0f) {
                    g.chords.v_delay[n] = 0.0f;
                    g.chords.att_rate = fmaxf(g.chords.att_rate, 260.0f);
                    g.chords.fenv = fmaxf(g.chords.fenv, 0.85f);
                } else {
                    max_env = fmaxf(max_env, g.chords.v_env[n]);
                    all_peaked = false;
                    continue;
                }
            }
            if (g.chords.att_rate > 0.0f && g.chords.v_lvl[n] < g.chords.v_env[n] * 0.96f) {
                g.chords.v_lvl[n] += (g.chords.v_env[n] - g.chords.v_lvl[n]) * clampf(dt * g.chords.att_rate, 0.0f, 1.0f);
                if (g.chords.v_lvl[n] < g.chords.v_env[n] * 0.96f) all_peaked = false;
            } else {
                g.chords.v_lvl[n] *= expf(-dt * drate);
                g.chords.v_env[n] = g.chords.v_lvl[n];
            }

            float vl = g.chords.v_lvl[n];
            if (vl > max_env) max_env = vl;
            if (vl < 0.0005f) continue;

            float f = g.chords.freq[n] * ((n & 1) ? 1.0022f : 0.9978f);
            float pdt = f * dt;
            g.chords.ph[n] = wrap1(g.chords.ph[n] + pdt);
            float s;
            if (c->chord_timbre == CHORD_TIMBRE_ORGAN) {
                float p = g.chords.ph[n] * TAU_F;
                s = sinf(p) * 0.68f + sinf(p * 2.0f) * 0.44f
                  + sinf(p * 3.0f) * (0.28f + 0.14f * g.chords.fenv)
                  + sinf(p * 4.0f) * 0.16f;
            } else if (c->chord_timbre == CHORD_TIMBRE_STRINGS) {
                float p2 = wrap1(g.chords.ph[n] * 1.0065f + 0.17f * (float)n);
                float pdt2 = pdt * 1.0065f;
                s = (osc_saw(g.chords.ph[n], pdt) + osc_saw(p2, pdt2)) * 0.44f
                  + sinf(g.chords.ph[n] * TAU_F * 2.0f) * 0.22f;
            } else if (c->chord_timbre == CHORD_TIMBRE_WURLI) {
                /* Wurlitzer 200A electric reed piano: barking odd harmonics + subtle tremolo */
                float p = g.chords.ph[n] * TAU_F;
                float reed = sinf(p) * 0.76f + sinf(p * 3.0f) * (0.22f + 0.24f * g.chords.fenv)
                           + sinf(p * 5.0f) * (0.06f + 0.18f * g.chords.fenv * g.chords.fenv);
                float trem = 0.88f + 0.12f * sinf((float)fmod(g.beats * 2.0, 1.0) * TAU_F);
                s = fast_tanh(reed * (1.28f + 0.45f * g.chords.fenv)) * trem;
            } else if (c->chord_timbre == CHORD_TIMBRE_CLAV) {
                /* Funky clavinet / harp pluck: narrow pulse + crisp string bite */
                float p = g.chords.ph[n] * TAU_F;
                s = osc_pulse(g.chords.ph[n], pdt, 0.20f) * 0.56f
                  + osc_saw(g.chords.ph[n], pdt) * 0.28f
                  + sinf(p * 3.0f) * g.chords.fenv * 0.24f;
            } else if (c->rhodes) {
                float p = g.chords.ph[n] * TAU_F;
                float tine = sinf(p * 6.0f) * g.chords.fenv * g.chords.fenv * 0.16f;
                s = sinf(p) * 0.78f + sinf(p * 2.0f) * (0.28f + 0.15f * g.chords.fenv)
                  + sinf(p * 3.0f) * (0.10f + 0.12f * g.chords.fenv) + tine;
            } else {
                s = osc_saw(g.chords.ph[n], pdt) * 0.56f
                  + osc_pulse(g.chords.ph[n], pdt, 0.5f) * 0.20f
                  + sinf(g.chords.ph[n] * TAU_F) * 0.36f;
            }
            s *= vl;
            cl += s * ((n & 1) ? 0.88f : 0.56f);
            cr += s * ((n & 1) ? 0.56f : 0.88f);
        }
        if (all_peaked) g.chords.att_rate = 0.0f;
        g.chords.env = max_env;
        float br = clampf(c->chord_bright + g.chords.bright_boost, 0.05f, 1.40f);
        float cut = 580.0f + (max_env * 0.45f + g.chords.fenv * 0.95f) * br * 3400.0f + g.smooth_filter * 2400.0f;
        float lpl, lpr;
        svf_process(&g.chords.l, cl * 0.42f, cut, 0.24f, &lpl, NULL, NULL);
        svf_process(&g.chords.r, cr * 0.42f, cut * 1.03f, 0.24f, &lpr, NULL, NULL);
        lpl = fast_tanh(lpl * 1.22f);
        lpr = fast_tanh(lpr * 1.22f);
        float sc_ch = (0.34f + 0.66f * sc_gain);
        float gain = 0.58f * sc_ch * chord_gain;
        *ol += lpl * gain;
        *or_ += lpr * gain;
        *rs += (lpl + lpr) * gain * (0.45f + 1.2f * g.smooth_break);
        if (c->echo_send > 0.001f) {
            *dsl += lpl * gain * c->echo_send * 0.85f;
            *dsr += lpr * gain * c->echo_send * 0.85f;
        }
        if (chord_pk) *chord_pk = fmaxf(*chord_pk, (fabsf(lpl) + fabsf(lpr)) * 0.5f * gain);
    }

    if (g.bass.env > 0.001f) {
        float bdec = (g.bass.wob_override >= 0.0f) ? fminf(c->bass_decay, 2.1f) : c->bass_decay;
        g.bass.env *= expf(-dt * bdec);
        g.bass.fenv *= expf(-dt * c->bass_fenv_band);
        g.bass.freq += (g.bass.target - g.bass.freq) * clampf(dt * c->bass_glide, 0.0f, 1.0f);
        float tone = bass_tone(&g.bass, g.bass.freq, dt,
                               130.0f + g.bass.fenv * c->bass_env + g.smooth_filter * 1200.0f,
                               c->bass_res + (g.bass.accent ? 0.08f : 0.0f), 1.45f,
                               c->bass_style, c->wobble_rate);
        float duck = 1.0f - 0.85f * clampf(g.boom.env, 0.0f, 1.0f);
        float s = tone * g.bass.env * 0.46f * (0.35f + 0.65f * sc_gain) * duck * bass_gain;
        *ol += s;
        *or_ += s;
        if (bass_pk) *bass_pk = fmaxf(*bass_pk, fabsf(s));
    }
}

void audio_preview_chord_step(int scale_root, bool oct_up, int artic) {
    lock_audio();
    trigger_chord_step(scale_root, oct_up, 0.94f, artic);
    unlock_audio();
}

void audio_preview_chord_artic(int scale_root, int artic) {
    audio_preview_chord_step(scale_root, false, artic);
}
