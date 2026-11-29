/* Perform pads: A chord-stab / pad, B 808 boom, and D-pad chords (which use the stab voice). */
#include "audio_internal.h"

void stab_set_root(int root) {
    const Cartridge *c = cart_active();
    int base = KEY_BASE[g.key] + 12;
    for (int n = 0; n < 4; n++) {
        g.stab.freq[n] = midi_to_hz((float)(base + scale_semi(c->scale_id, root + 2 * n)));
    }
    g.stab.freq[4] = midi_to_hz((float)(base + 12 + scale_semi(c->scale_id, root)));
}


void stab_trigger(float vel, bool gate) {
    stab_set_root(harmony_root());
    g.stab.gate_timer = 0.0f;
    g.stab.env = vel;
    g.stab.fenv = 1.0f;
    g.stab.hold_t = 0.0f;
    g.stab.gate = gate;
    g.stab.follow = true;
    g.stab.echo_amt = 0.0f;   /* A-pad stays out of the delay */
    g.viz_pads[PAD_STAB] = 1.0f;
    g.viz_chord = 1.0f;
}

void boom_trigger(float vel, bool gate) {
    const Cartridge *c = cart_active();
    int root = harmony_root();
    int m = KEY_BASE[g.key] + scale_semi(c->scale_id, root);
    while (m > 40) m -= 12;
    while (m < 28) m += 12;
    g.boom.active = true;
    g.boom.gate = gate;
    g.boom.freq = midi_to_hz((float)m);
    g.boom.env = vel;
    g.boom.age = 0.0f;
    g.sidechain = 1.0f;
    g.viz_pads[PAD_BOOM] = 1.0f;
    g.viz_drums[DRUM_KICK] = 1.0f;
}

void render_stab(float dt, float *ol, float *or_, float *rs, float *dsl, float *dsr) {
    StabSynth *s = &g.stab;
    if (s->gate_timer > 0.0f) s->gate_timer -= dt;
    if (s->env < 0.0005f && s->level < 0.0005f) return;
    if (s->gate || s->gate_timer > 0.0f) {
        s->hold_t += dt;
        float body = (g.chord_style == CHORD_WARM || g.chord_style == CHORD_BRASS || g.chord_style == CHORD_ORGAN) ? 0.72f : 0.6f;
        if (s->hold_t > 0.15f) s->env += (body - s->env) * clampf(dt * 3.0f, 0.0f, 1.0f);
        else s->env *= expf(-dt * (g.chord_style == CHORD_GLASS ? 5.0f : 3.0f));
    } else {
        s->env *= expf(-dt * (g.chord_style == CHORD_GLASS ? 11.0f : 7.0f));
    }
    s->level += (s->env - s->level) * ((g.chord_style == CHORD_WARM || g.chord_style == CHORD_BRASS) ? 0.010f : 0.02f);
    s->fenv *= expf(-dt * (g.chord_style == CHORD_GLASS ? 5.0f : (g.chord_style == CHORD_BRASS ? 3.5f : 9.0f)));
    bool held = s->gate || s->gate_timer > 0.0f;
    float swell = held ? clampf((s->hold_t - 0.15f) * 0.6f, 0.0f, 1.0f) : 0.0f;

    bool player_chord = !s->follow;
    bool lush_9th = player_chord && g.harmony && g.dpad_mode == DPAD_CHORDS;
    float pmul = player_chord ? g.pitch_mul : 1.0f;
    float oct = (g.chord_style == CHORD_DEEP) ? 0.5f : 1.0f;
    float det = (g.chord_style == CHORD_GLASS) ? 1.012f : (g.chord_style == CHORD_BRASS ? 1.004f : 1.006f);
    float cl = 0.0f, cr = 0.0f;
    for (int n = 0; n < 5; n++) {
        /* Express L2 on D-pad chords lifts the top root voice (+12st) up to a lush 9th (+14st) */
        float voice_hz = (n == 4 && lush_9th) ? (s->freq[4] * 1.122462f) : s->freq[n];
        for (int u = 0; u < 2; u++) {
            float f = voice_hz * oct * pmul * (u ? det : (2.0f - det));
            float d = clampf(f * dt, 0.00001f, 0.45f);
            s->ph[n][u] = wrap1(s->ph[n][u] + d);
            float o;
            if (g.chord_style == CHORD_ORGAN) {
                float p = s->ph[n][u] * TAU_F;
                o = sinf(p) * 0.65f + sinf(p * 2.0f) * 0.40f + sinf(p * 3.0f) * (0.24f + 0.18f * s->fenv);
            } else {
                o = osc_saw(s->ph[n][u], d);
            }
            if (u) cr += o;
            else cl += o;
        }
    }
    float cut;
    switch (g.chord_style) {
    case CHORD_WARM:
        cut = 280.0f + s->fenv * 1800.0f + swell * 900.0f + g.smooth_filter * 1200.0f;
        break;
    case CHORD_GLASS:
        cut = 900.0f + s->fenv * 6500.0f + swell * 2800.0f + g.smooth_filter * 3200.0f;
        break;
    case CHORD_DEEP:
        cut = 220.0f + s->fenv * 2400.0f + swell * 1100.0f + g.smooth_filter * 1600.0f;
        break;
    case CHORD_BRASS: {
        float bloom = clampf(s->hold_t * 7.5f, 0.0f, 1.0f);
        cut = 340.0f + bloom * s->fenv * 3600.0f + swell * 1900.0f + g.smooth_filter * 2400.0f;
        break;
    }
    case CHORD_ORGAN:
        cut = 1400.0f + s->fenv * 2600.0f + g.smooth_filter * 2200.0f;
        break;
    default:
        cut = 450.0f + s->fenv * 5000.0f + swell * 2200.0f + g.smooth_filter * 2500.0f;
        break;
    }
    if (lush_9th) cut += 1400.0f;
    float lpl, lpr;
    float q = (g.chord_style == CHORD_GLASS || g.chord_style == CHORD_BRASS) ? 0.45f : 0.3f;
    svf_process(&s->l, cl * 0.2f, cut, q, &lpl, NULL, NULL);
    svf_process(&s->r, cr * 0.2f, cut * 1.02f, q, &lpr, NULL, NULL);
    /* R2 Express gate chops live D-pad chords; A-pad stabs stay open */
    float gate_m = player_chord ? g.gate_env : 1.0f;
    float a = s->level * (g.chord_style == CHORD_DEEP ? 0.58f : 0.5f) * (lush_9th ? 1.12f : 1.0f) * gate_m;
    *ol += lpl * a;
    *or_ += lpr * a;
    /* echo for D-pad chords (live with R2, or looped wet) plus cartridge dub echo send */
    float echo = s->echo_amt < 0.0f ? (0.18f + g.smooth_filter * 0.40f) : s->echo_amt;
    echo = fmaxf(echo, cart_active()->echo_send * 0.65f);
    if (echo > 0.001f) {
        *dsl += lpl * a * echo;
        *dsr += lpr * a * echo;
    }
    *rs += (lpl + lpr) * a * 0.35f;
}

/* Your chord: also becomes the harmony the band bass, stab, 808 and note LEDs follow */
void chord_play(int root, bool oct_up) {
    stab_set_root(root);
    if (oct_up) {
        for (int n = 0; n < 5; n++) g.stab.freq[n] *= 2.0f;
    }
    g.stab.env = 0.9f;
    g.stab.fenv = 1.0f;
    g.stab.hold_t = 0.0f;
    g.stab.gate = true;
    g.stab.gate_timer = 0.0f;
    g.stab.follow = false;
    g.stab.echo_amt = -1.0f;   /* live D-pad chords follow R2; loop playback overwrites */
    g.viz_chord = 1.0f;
    if (!g.studio_mode) {
        g.player_root = root;
        g.since_player_chord = 0.0f;
    }
    g.chords.env *= 0.2f;
}

void render_boom(float dt, float *ol, float *or_) {
    BoomVoice *b = &g.boom;
    if (!b->active) return;
    b->age += dt;
    float rate = b->gate ? 0.5f : (b->age < 0.35f ? 2.5f : 6.0f);
    b->env *= expf(-dt * rate);
    if (b->env < 0.001f) {
        b->active = false;
        return;
    }
    float f = b->freq * (1.0f + 2.5f * expf(-b->age * 30.0f));
    b->ph = wrap1(b->ph + f * dt);
    float click = white() * expf(-b->age * 220.0f) * 0.3f;
    float s = fast_tanh((sinf(b->ph * TAU_F) + click) * 2.0f) * b->env * 0.55f;
    *ol += s;
    *or_ += s;
}

