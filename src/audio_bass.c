/* Bass voices: shared tone engine, player D-pad bass, and helpers the band bass uses. */
#include "audio_internal.h"

/* ---- D-pad bass: mono, glide, filter pluck in the cartridge's bass colour ---- */

void bass_note_on(int scale_idx, bool oct_up, bool legato) {
    int midi = bass_midi_for_idx(scale_idx, oct_up);
    BassSynth *b = &g.pbass;
    bool fresh = b->env < 0.02f;
    g.pbass_midi = midi;
    b->target = midi_to_hz((float)midi);
    if (fresh) b->freq = b->target;
    b->fenv = (legato && !fresh) ? fmaxf(b->fenv, 0.5f) : 1.0f;
    b->accent = !legato;
    b->wob_override = -1.0f;
    b->env = 1.0f;
    b->echo_amt = -1.0f;   /* live D-pad bass follows R2; loop playback overwrites */
    if (!g.studio_mode) g.player_bass_active = true;
    g.since_player_bass = 0.0f;
    g.bass.env *= 0.2f;
    g.viz_bass = 1.0f;
}

/* One bass sample; style/wobble come from the cartridge, per-note step override, or L2 override */
float bass_tone(BassSynth *b, float f, float dt, float cut, float res, float drive,
                       int style, float wobble_rate) {
    float pdt = f * dt;
    b->ph = wrap1(b->ph + pdt);
    float sine = sinf(b->ph * TAU_F);
    float raw;
    float wr = wobble_rate > 0.01f ? wobble_rate : 2.0f;
    float bps = fmaxf(g.bpm, 60.0f) / 60.0f;

    /* Per-step wobble override (> 0) promotes even classic/sub engines to wobble on that step */
    int eff_style = style;
    if (b->wob_override > 0.0f && eff_style != BASS_WOBBLE && eff_style != BASS_REESE && eff_style != BASS_GROWLER) {
        eff_style = BASS_WOBBLE;
    }

    switch (eff_style) {
    case BASS_SUB:
        raw = sine * 1.1f + osc_saw(b->ph, pdt) * 0.2f;
        break;
    case BASS_REESE: {
        float d2 = pdt * 1.007f;
        b->ph2 = wrap1(b->ph2 + d2);
        raw = (osc_saw(b->ph, pdt) + osc_saw(b->ph2, d2)) * 0.45f - sine * 0.55f;
        cut = cut * 0.5f + 180.0f;
        if (b->wob_override == 0.0f) {
            /* Per-step HOLD: pure dark reese without LFO movement */
            res = fminf(res, 0.35f);
        } else if (b->wob_override > 0.0f || wobble_rate > 0.01f) {
            float lfo;
            if (b->wob_override > 0.0f || g.seq_paused) {
                float r = b->wob_override > 0.0f ? b->wob_override : wr;
                b->wob_ph = wrap1(b->wob_ph + r * bps * dt);
                lfo = 0.5f - 0.5f * cosf(b->wob_ph * TAU_F);
            } else {
                int bar8 = (int)(g.beats / 4.0) & 7;
                float rate = wr * WOBBLE_LFO_PHRASE[bar8];
                lfo = 0.5f - 0.5f * cosf((float)fmod(g.beats * (double)rate, 1.0) * TAU_F);
            }
            cut += lfo * lfo * (b->wob_override > 0.0f ? 1300.0f : 900.0f);
            res = 0.30f + lfo * 0.10f;
        } else {
            res = fminf(res, 0.35f);
        }
        drive *= 1.55f;
        break;
    }
    case BASS_WOBBLE: {
        float d2 = pdt * 1.005f;
        b->ph2 = wrap1(b->ph2 + d2);
        raw = osc_saw(b->ph, pdt) * 0.55f + osc_pulse(b->ph2, d2, 0.5f) * 0.35f + sine * 0.5f;
        if (b->wob_override == 0.0f) {
            /* Per-step HOLD: steady open growl with no LFO pump */
            cut = 420.0f + (cut - 130.0f) * 0.45f;
            res = 0.45f;
        } else {
            float lfo;
            if (b->wob_override > 0.0f || g.seq_paused) {
                float r = b->wob_override > 0.0f ? b->wob_override : wr;
                b->wob_ph = wrap1(b->wob_ph + r * bps * dt);
                lfo = 0.5f - 0.5f * cosf(b->wob_ph * TAU_F);
            } else {
                int bar8 = (int)(g.beats / 4.0) & 7;
                float rate = wr * WOBBLE_LFO_PHRASE[bar8];
                lfo = 0.5f - 0.5f * cosf((float)fmod(g.beats * (double)rate, 1.0) * TAU_F);
            }
            cut = 120.0f + lfo * lfo * 2200.0f + (cut - 130.0f) * 0.15f;
            res = 0.55f;
        }
        drive *= 1.65f;
        break;
    }
    case BASS_SQUARE: {
        /* Hollow TB-303 square + sub-octave punch with extra filter bite */
        b->ph2 = wrap1(b->ph2 + pdt * 0.5f);
        raw = osc_pulse(b->ph, pdt, 0.5f) * 0.78f + sinf(b->ph2 * TAU_F) * 0.44f;
        cut = cut * 1.12f + 40.0f;
        res = fminf(0.88f, res + 0.14f);
        drive *= 1.38f;
        break;
    }
    case BASS_FM: {
        /* 2-op FM solid/donk bass: 2:1 modulator envelope gives classic UKG / house knock */
        b->ph2 = wrap1(b->ph2 + pdt * 2.0f);
        float idx = 0.55f + b->fenv * b->fenv * 2.85f + (b->accent ? 0.65f : 0.0f);
        float fm = sinf(b->ph * TAU_F + idx * sinf(b->ph2 * TAU_F));
        raw = fm * 0.82f + sine * 0.46f;
        cut = fmaxf(cut * 1.35f, 900.0f);
        res = fminf(res, 0.32f);
        drive *= 1.30f;
        break;
    }
    case BASS_SLAP: {
        /* Thumb-slap & pop funk bass: sharp metallic 3:1 transient pop into punchy body */
        b->ph2 = wrap1(b->ph2 + pdt * 3.0f);
        float pop = b->fenv * b->fenv * b->fenv * (b->accent ? 3.5f : 2.3f);
        float slap = sinf(b->ph * TAU_F + (0.32f + pop) * sinf(b->ph2 * TAU_F));
        raw = slap * 0.68f + osc_saw(b->ph, pdt) * 0.36f + sine * 0.52f;
        cut = cut * 1.45f + b->fenv * 950.0f;
        res = fminf(0.76f, res + 0.16f);
        drive *= 1.42f;
        break;
    }
    case BASS_GROWLER: {
        /* Neuro / UKG wavefolded FM talking growl (follows wobble LFO or envelope) */
        b->ph2 = wrap1(b->ph2 + pdt * 2.0f);
        float mov = b->fenv;
        if (b->wob_override > 0.0f || wobble_rate > 0.01f) {
            if (b->wob_override > 0.0f || g.seq_paused) {
                float r = b->wob_override > 0.0f ? b->wob_override : wr;
                b->wob_ph = wrap1(b->wob_ph + r * bps * dt);
                mov = 0.5f - 0.5f * cosf(b->wob_ph * TAU_F);
            } else {
                int bar8 = (int)(g.beats / 4.0) & 7;
                float rate = wr * WOBBLE_LFO_PHRASE[bar8];
                mov = 0.5f - 0.5f * cosf((float)fmod(g.beats * (double)rate, 1.0) * TAU_F);
            }
        }
        float morph = 0.65f + mov * 2.35f + (b->accent ? 0.45f : 0.0f);
        float pre = sinf(b->ph * TAU_F + morph * sinf(b->ph2 * TAU_F)) + osc_saw(b->ph, pdt) * 0.30f;
        raw = sinf(pre * 1.85f) * 0.72f + sine * 0.52f;
        cut = 220.0f + mov * mov * 2300.0f + (cut - 130.0f) * 0.25f;
        res = 0.56f;
        drive *= 1.58f;
        break;
    }
    case BASS_PICKED: {
        /* Picked P-bass / synthwave: asymmetric pulse + crisp pick transient + warm low-mid punch */
        raw = osc_pulse(b->ph, pdt, 0.28f) * 0.68f
            + osc_saw(b->ph, pdt) * (0.20f + 0.42f * b->fenv * b->fenv)
            + sine * 0.54f;
        cut = cut * 1.12f + 110.0f + b->fenv * 380.0f;
        res = fminf(0.62f, res + 0.08f);
        drive *= 1.45f;
        break;
    }
    default:
        raw = osc_saw(b->ph, pdt) * 0.72f + sine * 0.48f;
        break;
    }
    float lp;
    svf_process(&b->svf, raw, cut, res, &lp, NULL, NULL);
    return fast_tanh(lp * drive);
}

int pbass_style_now(void) {
    return g.pbass_style >= 0 ? g.pbass_style : cart_active()->bass_style;
}

void render_pbass(float dt, float sc_gain, float *ol, float *or_, float *dsl, float *dsr) {
    BassSynth *b = &g.pbass;
    if (b->env < 0.0005f) return;
    const Cartridge *c = cart_active();
    bool gate = g.pbass_gate || g.pbass_gate_timer > 0.0f;
    if (gate) b->env += (0.75f - b->env) * clampf(dt * 3.0f, 0.0f, 1.0f);
    else b->env *= expf(-dt * 14.0f);
    b->fenv *= expf(-dt * c->bass_fenv_pb);
    b->freq += (b->target - b->freq) * clampf(dt * fmaxf(c->bass_glide, 25.0f), 0.0f, 1.0f);
    int style = pbass_style_now();
    float wr = (style == BASS_WOBBLE || style == BASS_REESE || style == BASS_GROWLER)
             ? (c->wobble_rate > 0.01f ? c->wobble_rate : 2.0f) : c->wobble_rate;
    float tone = bass_tone(b, b->freq * g.pitch_mul, dt,
                           140.0f + b->fenv * (c->bass_env + 900.0f) + g.smooth_filter * 1500.0f,
                           c->bass_res + (b->accent ? 0.1f : 0.04f), 1.6f,
                           style, wr);
    if (g.harmony && g.dpad_mode == DPAD_BASS) {
        /* Express L2 on D-pad bass: punchy octave-up harmonic double */
        float oct_p = wrap1(b->ph * 2.0f);
        float oct_dt = clampf(b->freq * g.pitch_mul * 2.0f * dt, 0.00001f, 0.45f);
        tone += fast_tanh((osc_saw(oct_p, oct_dt) * 0.55f + sinf(oct_p * TAU_F) * 0.45f) * 1.4f) * 0.52f;
    }
    float s = tone * b->env * 0.5f * (0.5f + 0.5f * sc_gain) * g.gate_env * c->mix_bass;
    if (g.solo_stem != 0 && g.solo_stem != 2) s = 0.0f;
    *ol += s;
    *or_ += s;
    float echo = b->echo_amt < 0.0f ? (0.12f + g.smooth_filter * 0.35f) : b->echo_amt;
    if (echo > 0.001f) {
        *dsl += s * echo;
        *dsr += s * echo;
    }
}


