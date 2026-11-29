/* The nine playable synth engines. */
#include "audio_internal.h"

/* =========================================================================
 * Playable synth engines
 * ========================================================================= */

/* Live voices follow the current synth; loop voices (seq + seq_arp) keep whatever engine the caller set */
void synth_note_on(SynthVoice *v, int scale_idx, int degree, bool oct, bool legato) {
    const Cartridge *c = cart_active();
    bool is_loop_voice = (v == &g.seq || v == &g.seq_arp);
    if (!is_loop_voice) v->engine = g.engine;
    SynthEngine eng = v->engine;
    int base = KEY_BASE[g.key] + ENGINE_OFFSET[eng] + (oct ? 12 : 0);
    int midi = base + scale_semi(c->scale_id, scale_idx);
    float hz = midi_to_hz((float)midi);
    bool fresh = !v->active || v->env < 0.02f;
    if (!is_loop_voice) v->arp_style = g.arp_on;
    bool arp = v->arp_style;

    v->midi = midi;
    v->degree = degree;
    v->target = hz;
    v->vel = 1.0f;
    if (fresh || (arp && !legato)) v->freq = hz;

    if (eng == SYNTH_ACID303 && legato && !fresh) {
        v->fenv = fmaxf(v->fenv, 0.55f);
    } else {
        v->attacking = true;
        v->fenv = 1.0f;
        v->ienv = 1.0f;
        if (eng == SYNTH_HOOVER) v->pitch_env = arp ? -0.06f : -1.0f;
        else if (arp) v->pitch_env = 0.0f;
    }

    if (eng == SYNTH_DUB_CHORD) {
        for (int k = 0; k < 4; k++) {
            v->cfreq[k] = midi_to_hz((float)(base + scale_semi(c->scale_id, scale_idx + 2 * k)));
        }
    }
    if (eng == SYNTH_TALKBOX) {
        int vw = ((scale_idx % 8) + 8) % 8;
        v->tf1 = VOWELS[vw][0];
        v->tf2 = VOWELS[vw][1];
        if (fresh || !legato) {
            v->f1 = v->tf1 * 0.6f;
            v->f2 = v->tf2 * 0.7f;
        }
    }
    v->echo_amt = -1.0f;   /* live; loop playback overwrites with a baked send */
    v->active = true;
}

void synth_render(SynthVoice *v, bool gate, float dt,
                         float *ol, float *or_, float *dsl, float *dsr, float *rs) {
    if (!v->active) return;
    int e = v->engine;
    bool arp = v->arp_style;

    if (gate) {
        if (v->attacking) {
            float att = arp ? fmaxf(ENV_ATT[e], 280.0f) : ENV_ATT[e];
            v->env += (1.0f - v->env) * clampf(att * dt, 0.0f, 1.0f);
            if (v->env > 0.98f) v->attacking = false;
        } else {
            float sus = (arp && ENV_DEC[e] < 0.1f) ? 0.58f : ENV_SUS[e];
            float dec = (arp && ENV_DEC[e] < 0.1f) ? 5.5f  : ENV_DEC[e];
            v->env += (sus - v->env) * clampf(dec * dt, 0.0f, 1.0f);
        }
    } else {
        v->attacking = false;
        float rel = arp ? fmaxf(ENV_REL[e] * 2.2f, 14.0f) : ENV_REL[e];
        v->env *= expf(-rel * dt);
        if (v->env < 0.0005f) {
            v->env = 0.0f;
            v->active = false;
            return;
        }
    }
    v->fenv *= expf(-(arp ? fmaxf(FENV_DEC[e], 5.5f) : FENV_DEC[e]) * dt);
    v->ienv *= expf(-5.0f * dt);
    v->pitch_env *= expf(-9.0f * dt);
    float glide = arp ? fmaxf(GLIDE[e] * 2.2f, 45.0f) : GLIDE[e];
    v->freq += (v->target - v->freq) * clampf(glide * dt, 0.0f, 1.0f);

    v->lfo_ph = wrap1(v->lfo_ph + 5.3f * dt);
    bool live = (v != &g.seq && v != &g.seq_arp);
    float f = v->freq * (1.0f + sinf(v->lfo_ph * TAU_F) * 0.0025f) * (live ? g.pitch_mul : 1.0f);
    if (v->pitch_env < -0.001f) f *= powf(2.0f, v->pitch_env);

    float filt = g.smooth_filter;
    float octb = g.octave_up ? 1.0f : 0.0f;
    float rl = 0.0f, rr = 0.0f;
    float pdt = clampf(f * dt, 0.00001f, 0.45f);

    switch (e) {
    case SYNTH_JUNO: {
        static const float DT3[3] = {1.0f, 0.9942f, 1.0058f};
        float s[3];
        for (int u = 0; u < 3; u++) {
            float d = pdt * DT3[u];
            v->ph[u] = wrap1(v->ph[u] + d);
            s[u] = osc_saw(v->ph[u], d);
        }
        v->pwm_ph = wrap1(v->pwm_ph + 0.7f * dt);
        v->ph[3] = wrap1(v->ph[3] + pdt);
        float pulse = osc_pulse(v->ph[3], pdt, 0.5f + 0.18f * sinf(v->pwm_ph * TAU_F));
        v->sub_ph = wrap1(v->sub_ph + pdt * 0.5f);
        float sub = sinf(v->sub_ph * TAU_F);
        float al = s[0] * 0.38f + s[1] * 0.5f + pulse * 0.22f + sub * 0.35f;
        float ar = s[0] * 0.38f + s[2] * 0.5f + pulse * 0.22f + sub * 0.35f;
        float cut = 850.0f + v->fenv * 2400.0f + filt * 5200.0f + octb * 700.0f;
        float res = 0.22f + filt * 0.5f;
        svf_process(&v->fl, al, cut, res, &rl, NULL, NULL);
        svf_process(&v->fr, ar, cut * 1.02f, res, &rr, NULL, NULL);
        break;
    }
    case SYNTH_ACID303: {
        /* TB-303: saw with a little square for body; filter opens on the env, R2 adds scream */
        v->ph[0] = wrap1(v->ph[0] + pdt);
        float o = osc_saw(v->ph[0], pdt) * 0.72f + osc_pulse(v->ph[0], pdt, 0.5f) * 0.28f;
        float cut = 200.0f + v->fenv * (2000.0f + filt * 2600.0f) + filt * 1400.0f;
        float lp;
        svf_process(&v->fl, o, cut, 0.68f + filt * 0.22f, &lp, NULL, NULL);
        rl = rr = fast_tanh(lp * 2.0f) * 0.68f;
        break;
    }
    case SYNTH_FM_BELL: {
        v->ph[0] = wrap1(v->ph[0] + pdt);
        v->ph[1] = wrap1(v->ph[1] + pdt * 1.003f);
        v->mod_ph = wrap1(v->mod_ph + pdt * 2.0f);
        float m = sinf(v->mod_ph * TAU_F);
        float idx = 0.4f + v->ienv * 3.2f + filt * 1.8f + octb * 0.4f;
        float c0 = sinf(v->ph[0] * TAU_F + idx * m);
        float c1 = sinf(v->ph[1] * TAU_F + idx * 0.8f * m);
        float tine = sinf(v->ph[0] * TAU_F * 7.0f) * v->ienv * 0.08f;
        rl = c0 * 0.7f + c1 * 0.3f + tine;
        rr = c0 * 0.3f + c1 * 0.7f + tine;
        break;
    }
    case SYNTH_TALKBOX: {
        float vg = clampf(10.0f * dt, 0.0f, 1.0f);
        v->f1 += (v->tf1 - v->f1) * vg;
        v->f2 += (v->tf2 - v->f2) * vg;
        v->ph[0] = wrap1(v->ph[0] + pdt);
        v->ph[1] = wrap1(v->ph[1] + pdt * 1.004f);
        float src = osc_saw(v->ph[0], pdt) * 0.6f + osc_saw(v->ph[1], pdt * 1.004f) * 0.4f + white() * 0.03f;
        float shift = 1.0f + filt * 0.35f + octb * 0.1f;
        float b1, b2, b3;
        svf_process(&v->fa, src, v->f1 * shift, 0.86f, NULL, &b1, NULL);
        svf_process(&v->fb, src, v->f2 * shift, 0.88f, NULL, &b2, NULL);
        svf_process(&v->fc, src, 2700.0f * shift, 0.80f, NULL, &b3, NULL);
        float out = b1 * 0.9f + b2 * 0.6f + b3 * 0.22f;
        rl = out;
        rr = out * 0.97f;
        break;
    }
    case SYNTH_DUB_CHORD: {
        float sl = 0.0f, sr = 0.0f;
        for (int k = 0; k < 4; k++) {
            float d = clampf(v->cfreq[k] * dt, 0.00001f, 0.45f);
            v->cph[k] = wrap1(v->cph[k] + d);
            float s = osc_saw(v->cph[k], d) * 0.6f + osc_pulse(v->cph[k], d, 0.5f) * 0.4f;
            if (k & 1) {
                sl += s * 0.8f;
                sr += s * 0.5f;
            } else {
                sl += s * 0.5f;
                sr += s * 0.8f;
            }
        }
        float cut = 380.0f + v->fenv * 3200.0f + filt * 2600.0f + octb * 600.0f;
        svf_process(&v->fl, sl, cut, 0.35f, &rl, NULL, NULL);
        svf_process(&v->fr, sr, cut * 1.03f, 0.35f, &rr, NULL, NULL);
        break;
    }
    case SYNTH_HALO: {
        /* detuned sines + an octave shimmer over a soft filtered saw: the attract-screen pad, playable */
        static const float DTH[4] = {1.0f, 1.0035f, 0.9965f, 2.0f};
        float s[4];
        for (int u = 0; u < 4; u++) {
            v->ph[u] = wrap1(v->ph[u] + pdt * DTH[u]);
            s[u] = sinf(v->ph[u] * TAU_F);
        }
        v->ph[4] = wrap1(v->ph[4] + pdt);
        float saw = osc_saw(v->ph[4], pdt);
        float cut = 500.0f + v->fenv * 900.0f + filt * 3200.0f + octb * 400.0f;
        float soft;
        svf_process(&v->fa, saw, cut, 0.1f, &soft, NULL, NULL);
        float shimmer = 0.16f + 0.08f * sinf(v->lfo_ph * TAU_F * 0.3f);
        rl = s[0] * 0.5f + s[1] * 0.45f + s[3] * shimmer + soft * 0.3f;
        rr = s[0] * 0.5f + s[2] * 0.45f + s[3] * shimmer + soft * 0.3f;
        break;
    }
    case SYNTH_PLUCK: {
        /* Short plucked decay: noise burst into a ringing filtered saw */
        v->ph[0] = wrap1(v->ph[0] + pdt);
        v->ph[1] = wrap1(v->ph[1] + pdt * 1.002f);
        float body = osc_saw(v->ph[0], pdt) * 0.55f + osc_pulse(v->ph[0], pdt, 0.35f) * 0.25f
                   + sinf(v->ph[1] * TAU_F) * 0.35f;
        float tick = white() * v->ienv * 0.45f;
        float cut = 900.0f + v->fenv * 4200.0f + filt * 2800.0f + octb * 500.0f;
        float lp;
        svf_process(&v->fl, body + tick, cut, 0.28f + filt * 0.25f, &lp, NULL, NULL);
        rl = rr = fast_tanh(lp * 1.6f);
        break;
    }
    case SYNTH_BRASS: {
        /* Filtered brass stab: stacked sines + saw, brighter attack */
        static const float BR[4] = {1.0f, 1.004f, 0.996f, 2.0f};
        float s = 0.0f;
        for (int u = 0; u < 4; u++) {
            float d = pdt * BR[u];
            v->ph[u] = wrap1(v->ph[u] + d);
            s += (u < 3 ? osc_saw(v->ph[u], d) : sinf(v->ph[u] * TAU_F)) * (u == 3 ? 0.35f : 0.4f);
        }
        float cut = 600.0f + v->fenv * 2800.0f + filt * 2400.0f + octb * 400.0f;
        float lp, bp;
        svf_process(&v->fl, s, cut, 0.45f, &lp, &bp, NULL);
        float out = lp * 0.7f + bp * 0.45f;
        rl = out;
        rr = out * 0.96f;
        break;
    }
    case SYNTH_CHIP: {
        /* 8-bit handheld chiptune: stepped duty-cycle pulse + 4-bit quantized triangle sub + octave blip */
        float blip = (!arp && v->fenv > 0.86f) ? 2.0f : 1.0f;
        float cd = clampf(pdt * blip, 0.00001f, 0.45f);
        v->ph[0] = wrap1(v->ph[0] + cd);
        v->sub_ph = wrap1(v->sub_ph + pdt * 0.5f);
        static const float DUTY[4] = {0.125f, 0.25f, 0.50f, 0.75f};
        int di = ((int)(v->fenv * 2.0f + filt * 2.5f)) & 3;
        float sq = osc_pulse(v->ph[0], cd, DUTY[di]);
        float tri = 1.0f - 4.0f * fabsf(v->sub_ph - 0.5f);
        tri = roundf(tri * 7.0f) * (1.0f / 7.0f);
        float raw = sq * 0.62f + tri * 0.46f;
        float lp;
        svf_process(&v->fl, raw, 4600.0f + filt * 6500.0f + octb * 900.0f, 0.18f, &lp, NULL, NULL);
        rl = lp * 0.96f;
        rr = lp * 1.04f;
        break;
    }
    case SYNTH_SUPERSAW: {
        /* JP-8000 style 7-oscillator stereo trance supersaw with high-passed low end */
        static const float DT7[7] = {1.0f, 0.9885f, 1.0115f, 0.978f, 1.022f, 0.966f, 1.034f};
        float sl = 0.0f, sr = 0.0f;
        for (int u = 0; u < 7; u++) {
            float d = clampf(pdt * DT7[u], 0.00001f, 0.45f);
            v->ph[u] = wrap1(v->ph[u] + d);
            float o = osc_saw(v->ph[u], d);
            if (u == 0) { sl += o * 0.36f; sr += o * 0.36f; }
            else if (u & 1) { sl += o * 0.32f; sr += o * 0.10f; }
            else { sl += o * 0.10f; sr += o * 0.32f; }
        }
        float hpl, hpr;
        svf_process(&v->fa, sl, 135.0f, 0.15f, NULL, NULL, &hpl);
        svf_process(&v->fb, sr, 135.0f, 0.15f, NULL, NULL, &hpr);
        float cut = 1150.0f + v->fenv * 3000.0f + filt * 6200.0f + octb * 700.0f;
        float res = 0.24f + filt * 0.42f;
        svf_process(&v->fl, hpl, cut, res, &rl, NULL, NULL);
        svf_process(&v->fr, hpr, cut * 1.025f, res, &rr, NULL, NULL);
        break;
    }
    case SYNTH_FLUTE: {
        /* Breathy wooden flute / ocarina: chiff attack air + pure odd-harmonic pipe + vibrato */
        float vib = 1.0f + sinf(v->lfo_ph * TAU_F) * 0.0055f;
        float fd = clampf(pdt * vib, 0.00001f, 0.45f);
        v->ph[0] = wrap1(v->ph[0] + fd);
        float p = v->ph[0] * TAU_F;
        float chiff_amt = 0.055f + v->fenv * 0.24f + filt * 0.10f;
        float breath;
        svf_process(&v->fa, white(), clampf(f * 2.0f, 400.0f, 7500.0f), 0.72f, NULL, &breath, NULL);
        float pipe = sinf(p) * 0.80f + sinf(p * 2.0f) * (0.12f + 0.18f * filt) + sinf(p * 3.0f) * 0.22f;
        float raw = pipe + breath * chiff_amt;
        float cut = 1400.0f + v->fenv * 1600.0f + filt * 3600.0f + octb * 500.0f;
        svf_process(&v->fl, raw, cut, 0.18f, &rl, NULL, NULL);
        rr = rl * 0.98f + breath * chiff_amt * 0.15f;
        break;
    }
    case SYNTH_SYNC_LEAD: {
        /* Hard-sync tearing analog lead: master resets swept slave oscillator */
        float ratio = 1.65f + v->fenv * 2.30f + filt * 2.65f + octb * 0.35f;
        float sd = clampf(pdt * ratio, 0.00001f, 0.45f);
        float m_next = v->mod_ph + pdt;
        if (m_next >= 1.0f) {
            m_next -= floorf(m_next);
            v->ph[0] = wrap1(m_next * ratio);
        } else {
            v->ph[0] = wrap1(v->ph[0] + sd);
        }
        v->mod_ph = m_next;
        float sync_w = osc_saw(v->ph[0], sd) * 0.68f + osc_saw(v->mod_ph, pdt) * 0.34f;
        float cut = 1250.0f + v->fenv * 2800.0f + filt * 4500.0f;
        float lp;
        svf_process(&v->fl, sync_w, cut, 0.34f + filt * 0.26f, &lp, NULL, NULL);
        rl = fast_tanh(lp * 1.45f) * 0.92f;
        rr = rl * 0.97f;
        break;
    }
    case SYNTH_HOOVER:
    default: {
        static const float DT5[5] = {1.0f, 0.982f, 1.018f, 0.965f, 1.035f};
        float s[5];
        for (int u = 0; u < 5; u++) {
            float d = pdt * DT5[u];
            v->ph[u] = wrap1(v->ph[u] + d);
            s[u] = osc_saw(v->ph[u], d);
        }
        v->sub_ph = wrap1(v->sub_ph + pdt * 0.5f);
        float sub = sinf(v->sub_ph * TAU_F) * 0.4f;
        float al = s[0] * 0.4f + s[1] * 0.45f + s[3] * 0.4f + s[2] * 0.15f + sub;
        float ar = s[0] * 0.4f + s[2] * 0.45f + s[4] * 0.4f + s[1] * 0.15f + sub;
        float cut = 1300.0f + v->fenv * 1800.0f + filt * 5000.0f + octb * 600.0f;
        svf_process(&v->fl, al, cut, 0.18f, &rl, NULL, NULL);
        svf_process(&v->fr, ar, cut * 1.02f, 0.18f, &rr, NULL, NULL);
        break;
    }
    }

    float vvel = v->vel > 0.01f ? v->vel : 1.0f;
    float amp = v->env * vvel * GAIN[e] * LEAD_LEVEL * (live ? g.gate_env : 1.0f);
    float outl = fast_tanh(rl * 1.2f) * amp;
    float outr = fast_tanh(rr * 1.2f) * amp;
    *ol += outl;
    *or_ += outr;

    /* Live D-pad follows R2; looped notes use the echo amount baked in at record time */
    float echo;
    if (v->echo_amt >= 0.0f) {
        echo = v->echo_amt;
    } else if (arp) {
        /* Keep dry arp punchy and articulate; R2 sweeps lush stereo echo in */
        echo = 0.10f + filt * 0.42f + (e == SYNTH_DUB_CHORD ? 0.20f : 0.0f);
    } else {
        echo = 0.16f + filt * 0.3f + (e == SYNTH_DUB_CHORD ? 0.5f : 0.0f) + (e == SYNTH_FM_BELL ? 0.1f : 0.0f)
             + (e == SYNTH_HALO ? 0.15f : 0.0f);
    }
    if (echo > 0.001f) {
        *dsl += outl * echo;
        *dsr += outr * echo;
    }
    *rs += (outl + outr) * ((arp ? 0.24f : 0.2f) + (e == SYNTH_HALO ? 0.2f : 0.0f) + cart_active()->space * 0.1f);
}
