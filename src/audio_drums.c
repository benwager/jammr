/* Drum kit voices: spawn, render, and face-pad hits. */
#include "audio_internal.h"

DrumVoice *spawn_drum(DrumId id, float vel, int flags) {
    int slot = 0;
    float oldest = -1.0f;
    for (int i = 0; i < MAX_DRUM_VOICES; i++) {
        if (!g.drums[i].active) {
            slot = i;
            break;
        }
        if (g.drums[i].age > oldest) {
            oldest = g.drums[i].age;
            slot = i;
        }
    }
    DrumVoice *d = &g.drums[slot];
    memset(d, 0, sizeof(*d));
    d->active = true;
    d->id = id;
    d->flags = flags;
    d->vel = clampf(vel, 0.05f, 1.3f);
    d->pitch = 1.0f;

    const Cartridge *c = cart_active();
    switch (id) {
    case DRUM_KICK:
        if (flags & DF_BOOM) d->life = 1.4f;
        else d->life = c->kick_life;
        /* one kick drum: a new hit cuts the tail of the last one instead of piling on top of it.
         * Drop/boom kicks are left alone so the bar-1 pattern kick can't erase the landing. */
        if (!(flags & (DF_BOOM | DF_DROP))) {
            for (int i = 0; i < MAX_DRUM_VOICES; i++) {
                DrumVoice *o = &g.drums[i];
                if (o != d && o->active && o->id == DRUM_KICK
                    && !(o->flags & (DF_BOOM | DF_DROP)) && o->choke <= 0.0f) o->choke = 1.0f;
            }
        }
        g.sidechain = fmaxf(g.sidechain, c->kick_duck * fminf(d->vel, 1.0f));
        break;
    case DRUM_SNARE:
        /* soft hits as short grace notes when the cart asks for it */
        if (c->short_soft_snare && d->vel < 0.6f) d->life = 0.12f;
        else d->life = c->snare_life;
        break;
    case DRUM_HAT:
        if (flags & DF_CRASH) d->life = 1.2f;
        else if (c->break_drums) d->life = (flags & DF_OPEN) ? 0.40f : c->hat_closed_life;
        else if ((flags & DF_OPEN) || g.filter_open) d->life = 0.32f;
        else d->life = c->hat_closed_life;
        break;
    case DRUM_CLAP:
        d->life = 0.30f;
        break;
    default:
        d->life = 0.2f;
        break;
    }
    g.viz_drums[id] = fmaxf(g.viz_drums[id], clampf(vel, 0.35f, 1.0f));
    return d;
}

void render_drums(float dt, float *ol, float *or_, float *rs) {
    static const float CYM[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
    float L = 0.0f, R = 0.0f, send = 0.0f;
    const Cartridge *c = cart_active();
    bool k808 = (c->kit_extra == KIT_EXTRA_808);
    bool crunch = (c->kit_extra == KIT_EXTRA_CRUNCH);
    bool linn = (c->kit_extra == KIT_EXTRA_LINN);
    bool indus = (c->kit_extra == KIT_EXTRA_INDUS);
    bool acoust = (c->kit_extra == KIT_EXTRA_ACOUSTIC);
    bool extra_kit = (c->kit_extra != KIT_EXTRA_NONE);
    bool soft_kit = !extra_kit && c->soft_hats && !c->break_drums;
    bool brk = !extra_kit && c->break_drums;
    const float choke_decay = 0.995f;   /* about 5 ms */

    for (int i = 0; i < MAX_DRUM_VOICES; i++) {
        DrumVoice *d = &g.drums[i];
        if (!d->active) continue;
        d->age += dt;
        if (d->choke > 0.0f) d->choke *= choke_decay;
        if (d->age >= d->life || (d->choke > 0.0f && d->choke < 0.002f)) {
            d->active = false;
            continue;
        }
        float t = d->age / d->life;

        switch (d->id) {
        case DRUM_KICK: {
            bool boom = (d->flags & DF_BOOM) != 0;
            float s;
            if (!boom && k808) {
                /* TR-808 style: round sine-sub body, gentle pitch sweep, minimal click */
                float fsub = c->kick_fsub > 25.0f ? c->kick_fsub * 0.88f : 40.0f;
                float pitch = fsub + 95.0f * expf(-d->age * 46.0f) + 18.0f * expf(-d->age * 7.5f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                float sub = sinf(d->ph1 * TAU_F);
                float harm = sinf(d->ph1 * TAU_F * 2.0f) * expf(-d->age * 52.0f) * 0.14f;
                float click = white() * expf(-d->age * 320.0f) * 0.12f;
                float env = expf(-t * 2.75f) * (1.0f - t * 0.18f);
                s = fast_tanh((sub + harm + click) * 1.48f) * env * d->vel * 0.94f;
            } else if (!boom && linn) {
                /* 80s Linn EPROM kick: punchy upper-bass thump (~56 Hz) + tight dry knock */
                float fsub = (c->kick_fsub > 25.0f ? c->kick_fsub : 45.0f) * 1.18f;
                float pitch = fsub + 190.0f * expf(-d->age * 78.0f) + 28.0f * expf(-d->age * 16.0f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                float sub = sinf(d->ph1 * TAU_F);
                float knock = sinf(d->ph1 * TAU_F * 2.4f) * expf(-d->age * 48.0f) * 0.36f;
                float click = white() * expf(-d->age * 260.0f) * 0.28f;
                float env = expf(-t * 4.8f) * (1.0f - t * 0.30f);
                s = fast_tanh((sub + knock + click) * 1.65f) * env * d->vel * 0.92f;
            } else if (!boom && indus) {
                /* Industrial / techno gabber kick: resonant pitch dive into hard waveshaper */
                float fsub = c->kick_fsub > 25.0f ? c->kick_fsub : 46.0f;
                float pitch = fsub + 240.0f * expf(-d->age * 44.0f) + 52.0f * expf(-d->age * 9.5f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                float raw = sinf(d->ph1 * TAU_F) + sinf(d->ph1 * TAU_F * 3.0f) * 0.22f
                          + white() * expf(-d->age * 180.0f) * 0.38f;
                float env = expf(-t * 2.4f) * (1.0f - t * 0.15f);
                s = fast_tanh(raw * 3.1f * (0.55f + 0.45f * env)) * env * d->vel * 0.88f;
            } else if (!boom && acoust) {
                /* Studio dry acoustic kick: woody shell + batter-head resonance + crisp beater */
                float fsub = (c->kick_fsub > 25.0f ? c->kick_fsub : 45.0f) * 1.12f;
                float pitch = fsub + 145.0f * expf(-d->age * 68.0f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                d->ph2 = wrap1(d->ph2 + 124.0f * dt);
                float shell = sinf(d->ph1 * TAU_F) * 0.85f + sinf(d->ph2 * TAU_F) * expf(-d->age * 34.0f) * 0.35f;
                float beater = white() * expf(-d->age * 290.0f) * 0.34f;
                float env = (1.0f - expf(-d->age * 850.0f)) * expf(-t * 4.5f) * (1.0f - t * 0.25f);
                s = fast_tanh((shell + beater) * 1.52f) * env * d->vel * 0.90f;
            } else if (!boom && soft_kit) {
                /* brushed/soft kit: warm felt-beater kick with upper body so handheld speakers still punch */
                float fsub = c->kick_fsub > 25.0f ? c->kick_fsub : 45.0f;
                float pitch = fsub + 130.0f * expf(-d->age * 52.0f) + 32.0f * expf(-d->age * 14.0f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                float sub = sinf(d->ph1 * TAU_F);
                float harm = sinf(d->ph1 * TAU_F * 2.0f) * expf(-d->age * 30.0f) * 0.30f;
                float felt = white() * expf(-d->age * 210.0f) * 0.16f;
                float env = (1.0f - expf(-d->age * 600.0f)) * expf(-t * 3.9f) * (1.0f - t * 0.25f);
                s = fast_tanh((sub + harm + felt) * 1.45f) * env * d->vel * 0.82f;
            } else if (!boom && brk) {
                /* break kick: short punch with a little sub and a hard beater, no snare-wire rattle */
                float pitch = 55.0f + 210.0f * expf(-d->age * 70.0f) + 40.0f * expf(-d->age * 18.0f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                float sub = sinf(d->ph1 * TAU_F);
                float click = white() * expf(-d->age * 220.0f) * 0.55f;
                float env = (1.0f - expf(-d->age * 900.0f)) * expf(-d->age * 28.0f) * (1.0f - t);
                s = fast_tanh((sub + click) * 1.7f) * env * d->vel * 0.85f;
            } else {
                float fsub = boom ? 36.0f : c->kick_fsub;
                float pitch = fsub + 175.0f * expf(-d->age * 58.0f) + 38.0f * expf(-d->age * 12.0f);
                if (boom) pitch += 70.0f * expf(-d->age * 5.0f);
                d->ph1 = wrap1(d->ph1 + pitch * dt);
                float sub = sinf(d->ph1 * TAU_F);
                float harm = sinf(d->ph1 * TAU_F * 2.0f) * expf(-d->age * 35.0f) * 0.28f;
                float click = white() * expf(-d->age * 160.0f) * 0.35f;
                float env = boom ? expf(-t * 2.6f) : expf(-t * 4.2f) * (1.0f - t * 0.25f);
                s = fast_tanh((sub + harm + click) * 1.55f) * env * d->vel * 0.92f;
            }
            if (d->choke > 0.0f) s *= d->choke;
            L += s;
            R += s;
            break;
        }
        case DRUM_SNARE: {
            if (k808) {
                /* Analog 808 snare: tuned dual-sine pop + crisp high-passed snappy noise */
                float f1 = (182.0f + 55.0f * expf(-d->age * 65.0f)) * d->pitch;
                float f2 = (332.0f + 45.0f * expf(-d->age * 80.0f)) * d->pitch;
                d->ph1 = wrap1(d->ph1 + f1 * dt);
                d->ph2 = wrap1(d->ph2 + f2 * dt);
                float body = (sinf(d->ph1 * TAU_F) * 0.72f + sinf(d->ph2 * TAU_F) * 0.42f) * expf(-d->age * 28.0f);
                float hp;
                svf_process(&d->svf, white(), c->snare_cut * 1.15f, 0.28f, NULL, NULL, &hp);
                float snap = hp * expf(-t * 8.2f) * 0.85f;
                float s = fast_tanh((body + snap) * 1.25f) * d->vel * 0.76f;
                L += s * 0.97f;
                R += s * 1.03f;
                send += s * 0.22f;
                break;
            }
            if (linn) {
                /* 80s Linn gated snare: fat low-tuned shell + gated noise plateau that snaps shut */
                float f1 = (158.0f + 85.0f * expf(-d->age * 60.0f)) * d->pitch;
                float f2 = (286.0f + 55.0f * expf(-d->age * 70.0f)) * d->pitch;
                d->ph1 = wrap1(d->ph1 + f1 * dt);
                d->ph2 = wrap1(d->ph2 + f2 * dt);
                float body = (sinf(d->ph1 * TAU_F) * 0.78f + sinf(d->ph2 * TAU_F) * 0.36f) * expf(-d->age * 22.0f);
                float bp;
                svf_process(&d->svf, white(), clampf(c->snare_cut * 0.82f, 1200.0f, 4500.0f), 0.42f, NULL, &bp, NULL);
                float gate_env = (t < 0.62f) ? (0.95f - t * 0.25f) : expf(-(t - 0.62f) * 16.0f) * 0.80f;
                float s = fast_tanh((body * 0.85f + bp * gate_env * 1.15f) * 1.45f) * d->vel * 0.78f;
                L += s * 0.94f;
                R += s * 1.06f;
                send += s * 0.44f;
                break;
            }
            if (indus) {
                /* Industrial clang snare: inharmonic FM metal ring + aggressive white-noise burst */
                float f1 = (215.0f + 130.0f * expf(-d->age * 75.0f)) * d->pitch;
                float f2 = f1 * 1.47f;
                d->ph1 = wrap1(d->ph1 + f1 * dt);
                d->ph2 = wrap1(d->ph2 + f2 * dt);
                float clang = sinf(d->ph1 * TAU_F + 1.8f * sinf(d->ph2 * TAU_F)) * expf(-d->age * 20.0f);
                float bp, hp;
                svf_process(&d->svf, white(), c->snare_cut * 1.25f, 0.52f, NULL, &bp, &hp);
                float blast = (bp * 0.85f + hp * 0.55f) * expf(-t * 5.2f);
                float s = fast_tanh((clang * 0.75f + blast * 1.15f) * 1.85f) * d->vel * 0.76f;
                L += s * 0.95f;
                R += s * 1.05f;
                send += s * 0.36f;
                break;
            }
            if (acoust) {
                /* Studio dry wood snare: dual shell modes + rim overtone + crisp snare wires */
                float f1 = (196.0f + 72.0f * expf(-d->age * 68.0f)) * d->pitch;
                float f2 = (334.0f + 50.0f * expf(-d->age * 82.0f)) * d->pitch;
                d->ph1 = wrap1(d->ph1 + f1 * dt);
                d->ph2 = wrap1(d->ph2 + f2 * dt);
                float rim = sinf(d->ph2 * TAU_F * 1.58f) * expf(-d->age * 55.0f) * 0.28f;
                float body = (sinf(d->ph1 * TAU_F) * 0.68f + sinf(d->ph2 * TAU_F) * 0.38f + rim) * expf(-d->age * 28.0f);
                float bp, hp;
                svf_process(&d->svf, white(), clampf(c->snare_cut * 1.08f, 1400.0f, 5500.0f), 0.34f, NULL, &bp, &hp);
                float wires = (bp * 0.72f + hp * 0.42f) * expf(-t * 7.4f);
                float s = fast_tanh((body * 0.82f + wires * 0.92f) * 1.32f) * d->vel * 0.76f;
                L += s * 0.96f;
                R += s * 1.04f;
                send += s * 0.20f;
                break;
            }
            if (brk) {
                /* break snare: bright crack, short body, quiet ghosts */
                float f1 = (240.0f + 110.0f * expf(-d->age * 70.0f)) * d->pitch;
                float f2 = (380.0f + 80.0f * expf(-d->age * 85.0f)) * d->pitch;
                d->ph1 = wrap1(d->ph1 + f1 * dt);
                d->ph2 = wrap1(d->ph2 + f2 * dt);
                float body = (sinf(d->ph1 * TAU_F) * 0.7f + sinf(d->ph2 * TAU_F) * 0.35f) * expf(-d->age * 32.0f);
                float bp, hp;
                svf_process(&d->svf, white(), 4200.0f, 0.32f, NULL, &bp, &hp);
                float crack = fminf(1.0f, 0.15f + 0.85f * d->vel);
                float wires = (bp * 0.8f + hp * 0.4f) * expf(-t * 7.5f) * crack;
                float s = fast_tanh((body * 0.7f + wires * 1.05f) * 1.35f) * d->vel * 0.78f;
                L += s * 0.96f;
                R += s * 1.04f;
                send += s * 0.28f;
                break;
            }
            float f1 = (178.0f + 95.0f * expf(-d->age * 55.0f)) * d->pitch;
            float f2 = (328.0f + 70.0f * expf(-d->age * 65.0f)) * d->pitch;
            d->ph1 = wrap1(d->ph1 + f1 * dt);
            d->ph2 = wrap1(d->ph2 + f2 * dt);
            float body = (sinf(d->ph1 * TAU_F) * 0.65f + sinf(d->ph2 * TAU_F) * 0.35f) * expf(-d->age * 24.0f);
            float bp, hp;
            svf_process(&d->svf, white(), c->snare_cut, 0.35f, NULL, &bp, &hp);
            float wires = (bp * 0.75f + hp * 0.35f) * expf(-t * 6.8f);
            float s = fast_tanh((body * 0.75f + wires * 0.95f) * 1.3f) * d->vel * 0.72f;
            L += s * 0.96f;
            R += s * 1.04f;
            send += s * 0.32f;
            break;
        }
        case DRUM_HAT: {
            bool crash = (d->flags & DF_CRASH) != 0;
            if (!crash && c->soft_hats) {
                /* brushed tick (ambient / trip hop) */
                float hp;
                svf_process(&d->svf, white(), 4800.0f, 0.20f, NULL, NULL, &hp);
                float env = (1.0f - expf(-d->age * 380.0f)) * expf(-t * 4.8f);
                float s = hp * env * d->vel * c->hat_soft_gain;
                L += s * 1.08f;
                R += s * 0.92f;
                send += s * 0.48f;
                break;
            }
            float metal = 0.0f;
            for (int cym = 0; cym < 6; cym++) {
                d->cym[cym] = wrap1(d->cym[cym] + CYM[cym] * dt);
                metal += (d->cym[cym] < 0.5f) ? 0.16f : -0.16f;
            }
            if (!crash && (brk || linn || acoust)) {
                /* break / Linn / studio bronze hat: articulate mid-high cymbal tick */
                float bp;
                float cut = acoust ? 7800.0f : (linn ? 6200.0f : 6500.0f);
                float mix_m = acoust ? (metal * 0.52f + white() * 0.48f) : (metal * 0.7f + white() * 0.35f);
                svf_process(&d->svf, mix_m, cut, 0.35f, NULL, &bp, NULL);
                float env = ((d->flags & DF_OPEN) || d->life > 0.2f)
                          ? expf(-t * 4.4f) : (expf(-d->age * (acoust ? 46.0f : 55.0f)) * (1.0f - t));
                float s = bp * env * d->vel * (acoust ? 0.64f : 0.70f);
                L += s * 1.08f;
                R += s * 0.92f;
                send += s * 0.12f;
                break;
            }
            if (!crash && indus) {
                /* industrial sizzle hat: resonant metallic ring */
                float hp;
                svf_process(&d->svf, metal * 0.85f + white() * 0.55f, 4800.0f, 0.55f, NULL, NULL, &hp);
                float env = ((d->flags & DF_OPEN) || d->life > 0.2f) ? expf(-t * 3.8f) : expf(-t * 5.6f);
                float s = fast_tanh(hp * 1.55f) * env * d->vel * 0.54f;
                L += s * 1.08f;
                R += s * 0.92f;
                send += s * 0.20f;
                break;
            }
            float hp;
            svf_process(&d->svf, metal * 0.65f + white() * (crash ? 0.8f : 0.45f),
                        crash ? 5200.0f : 7600.0f, 0.25f, NULL, NULL, &hp);
            float env = crash ? expf(-t * 3.2f) : ((d->flags & DF_OPEN) || d->life > 0.2f ? expf(-t * 4.5f) : expf(-t * 6.2f));
            float s = hp * env * d->vel * (crash ? 0.55f : 0.52f);
            L += s * 1.08f;
            R += s * 0.92f;
            send += s * (crash ? 0.5f : 0.15f);
            break;
        }
        case DRUM_CLAP: {
            if (acoust) {
                /* Studio cross-stick / wood rimshot knock */
                d->ph1 = wrap1(d->ph1 + 835.0f * dt);
                d->ph2 = wrap1(d->ph2 + 1740.0f * dt);
                float wood = (sinf(d->ph1 * TAU_F) * 0.65f + sinf(d->ph2 * TAU_F) * 0.45f) * expf(-d->age * 95.0f);
                float bp;
                svf_process(&d->svf, white(), 1950.0f, 0.65f, NULL, &bp, NULL);
                float s = fast_tanh((wood + bp * expf(-d->age * 52.0f) * 0.85f) * 1.85f) * d->vel * 0.74f;
                L += s * 0.92f;
                R += s * 1.08f;
                send += s * 0.28f;
                break;
            }
            float env;
            if (d->age < 0.036f) env = expf(-fmodf(d->age, 0.012f) * 145.0f);
            else env = expf(-(d->age - 0.036f) * (linn ? 10.5f : 13.5f)) * 0.75f;
            float bp;
            svf_process(&d->svf, white(), indus ? 1550.0f : (linn ? 1040.0f : 1180.0f),
                        indus ? 0.68f : 0.58f, NULL, &bp, NULL);
            float s = fast_tanh(bp * (indus ? 2.8f : 2.1f)) * env * d->vel * 0.68f;
            L += s * 0.88f;
            R += s * 1.12f;
            send += s * 0.55f;
            break;
        }
        default:
            break;
        }
    }
    if (brk) {
        /* the break is one recording: a little shared saturation glues the hits together */
        L = fast_tanh(L * 1.3f) * 0.9f;
        R = fast_tanh(R * 1.3f) * 0.9f;
    } else if (indus) {
        L = fast_tanh(L * 1.45f) * 0.90f;
        R = fast_tanh(R * 1.45f) * 0.90f;
    } else if (crunch) {
        /* 12-bit sampler kit: ~11 kHz sample-and-hold decimation + warm converter grit */
        if ((g.crunch_cnt++ & 3) == 0) {
            g.crunch_l = roundf(fast_tanh(L * 1.75f) * 48.0f) * (1.0f / 48.0f);
            g.crunch_r = roundf(fast_tanh(R * 1.75f) * 48.0f) * (1.0f / 48.0f);
        }
        L = g.crunch_l * 0.88f;
        R = g.crunch_r * 0.88f;
    }
    *ol += L;
    *or_ += R;
    *rs += send;
}

void kit_pad_hit(PadId pad, bool down) {
    static const DrumId KIT[PAD_COUNT] = {DRUM_CLAP, DRUM_KICK, DRUM_HAT, DRUM_SNARE};
    if (!down) return;
    spawn_drum(KIT[pad], 1.0f, 0);
    g.viz_pads[pad] = 1.0f;
    record_loop_bit(KIT[pad]);
}
