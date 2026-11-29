/* Master stereo mix and the SDL audio callback. */
#include "audio_internal.h"


/* =========================================================================
 * Master render
 * ========================================================================= */

static inline float comb_tick(float *buf, int len, int *pos, float in, float fb) {
    float y = buf[*pos];
    buf[*pos] = in + y * fb;
    if (++(*pos) >= len) *pos = 0;
    return y;
}

static inline float allpass_tick(float *buf, int len, int *pos, float in) {
    float b = buf[*pos];
    buf[*pos] = in + b * 0.5f;
    if (++(*pos) >= len) *pos = 0;
    return b - in;
}

void render_engine_frames(float *out, int frames) {
    const float dt = 1.0f / (float)SAMPLE_RATE;
    const float bps = g.bpm / 60.0f;
    const float sc_decay = expf(-dt * 7.2f);

    int delay_samples = (int)((60.0f / g.bpm) * 0.75f * (float)SAMPLE_RATE);
    if (delay_samples < 1024) delay_samples = 1024;
    if (delay_samples > DELAY_MAX - 8) delay_samples = DELAY_MAX - 8;

    for (int i = 0; i < frames; i++) {
        float L = 0.0f, R = 0.0f, dl = 0.0f, dr = 0.0f, rv = 0.0f;

        g.smooth_filter += (((g.filter_open || g.lowpass) ? 1.0f : 0.15f) - g.smooth_filter) * 0.0035f;
        if (g.viz_drop_flash > 0.0f) {
            g.viz_drop_flash -= dt * 2.8f;
            if (g.viz_drop_flash < 0.0f) g.viz_drop_flash = 0.0f;
        }
        g.sidechain *= sc_decay;
        float sc_gain = 1.0f - g.sidechain * 0.72f;

        if (g.playing) {
            if (g.tape_stop) {
                if (!g.tape_engaged) {
                    g.tape_engaged = true;
                    g.tape_pos = (double)((g.tape_w - 1) & (TAPE_MAX - 1));
                    g.tape_speed = 1.0f;
                }
                g.tape_speed = fmaxf(0.0f, g.tape_speed - dt * 1.25f);
            } else if (g.tape_engaged) {
                g.tape_engaged = false;
                g.tape_speed = 1.0f;
                g.tape_fade = 0.0f;
            }

            float clock = (g.rewinding || g.seq_paused) ? 0.0f : (g.tape_engaged ? g.tape_speed : 1.0f);
            g.beats += (double)(bps * dt * clock);
            if (g.loop_rec_arm && g.beats >= g.rec_arm_at) go_live_rec();
            if (g.drop_pending && g.beats >= g.drop_at) finish_drop();
            /* Tape stop and rewind freeze the clock, so a countdown can never
             * reach the bar. Drop it instead of leaving the build looping. */
            else if (g.drop_pending && (g.rewinding || g.tape_stop)) cancel_drop();
            if (!g.drop_pending && !g.build_held && (g.stutter_on || g.hold_stutter)) {
                g.stutter_on = false;
                g.hold_stutter = false;
                g.riser_t = 0.0f;
                g.riser_amt = 0.0f;
                g.smooth_riser = 0.0f;
            }

            g.bend_amt += ((g.bend ? 1.0f : 0.0f) - g.bend_amt) * 0.0008f;
            g.vib_amt += ((g.vibrato ? 1.0f : 0.0f) - g.vib_amt) * 0.0003f;
            g.vib_ph = wrap1(g.vib_ph + 6.0f * dt);
            float semis = g.bend_amt * 2.0f + g.vib_amt * 0.5f * sinf(g.vib_ph * TAU_F);
            g.pitch_mul = (fabsf(semis) < 0.0005f) ? 1.0f : powf(2.0f, semis / 12.0f);
            float gate_target = 1.0f;
            if (g.gate_fx) gate_target = fmod(g.beats * 4.0, 1.0) < 0.5 ? 1.0f : 0.0f;
            g.gate_env += (gate_target - g.gate_env) * 0.012f;
            if (g.pbass_gate_timer > 0.0f) g.pbass_gate_timer -= dt;
            g.since_player_bass += dt;
            g.since_player_chord += dt;

            if (!g.seq_paused) {
                int st = swung_step(g.beats, g.swing);
                if (st - g.last_step > 8) g.last_step = st - 1;
                while (g.last_step < st) {
                    g.last_step++;
                    sequencer_step(g.last_step);
                }

                if (ARPS[g.arp_mode].rate != 4) {
                    int t = (int)floor(g.beats * (double)ARPS[g.arp_mode].rate);
                    if (t != g.arp_tick3) {
                        g.arp_tick3 = t;
                        arp_tick(t);
                    }
                }
            }

            for (int p = 0; p < PAD_COUNT; p++) {
                if (g.pad_down[p]) g.pad_t[p] += dt;
            }

            /* X held: snare roll that tightens 1/8 -> 1/16 -> 1/32 and rises in pitch */
            bool perform = g.pad_mode == PADMODE_PERFORM;
            if ((perform && g.pad_down[PAD_ROLL] && g.pad_t[PAD_ROLL] > 0.2f) || g.hold_roll) {
                if (!g.rolling) {
                    g.rolling = true;
                    g.roll_start = g.beats;
                    g.roll_i32 = -1;
                }
                double held = g.beats - g.roll_start;
                int per_beat = held < 2.0 ? 2 : (held < 4.0 ? 4 : 8);
                g.roll_div = per_beat * 4;
                g.roll_amt = clampf((float)(held / 6.0), 0.0f, 1.0f);
                int i32 = (int)floor(g.beats * 8.0);
                if (i32 != g.roll_i32) {
                    g.roll_i32 = i32;
                    if (i32 % (8 / per_beat) == 0) {
                        DrumVoice *d = spawn_drum(DRUM_SNARE, 0.35f + 0.65f * g.roll_amt, 0);
                        d->pitch = 1.0f + 0.6f * g.roll_amt;
                        g.viz_pads[PAD_ROLL] = 1.0f;
                        record_loop_bit(DRUM_SNARE);
                    }
                }
            }

            /* Y held: breakdown */
            g.breakdown = (perform && g.pad_down[PAD_BREAK] && g.pad_t[PAD_BREAK] > 0.2f) || g.hold_break;
            g.smooth_break += ((g.breakdown ? 1.0f : 0.0f) - g.smooth_break) * 0.0004f;

            /* Drums and band stay dry of delay. Only D-pad voices (and FX pads) feed dl/dr. */
            const Cartridge *mc = cart_active();
            float dg = mc->mix_drums  * ((g.solo_stem == 0 || g.solo_stem == 3) ? 1.0f : 0.0f);
            float bg = mc->mix_bass   * ((g.solo_stem == 0 || g.solo_stem == 2) ? 1.0f : 0.0f);
            float cg = mc->mix_chords * ((g.solo_stem == 0 || g.solo_stem == 1) ? 1.0f : 0.0f);
            float lg = mc->mix_lead   * ((g.solo_stem == 0 || g.solo_stem == 4) ? 1.0f : 0.0f);

            float dl_k = 0.0f, dr_k = 0.0f, drum_rv = 0.0f;
            render_drums(dt, &dl_k, &dr_k, &drum_rv);
            dl_k *= dg;
            dr_k *= dg;
            drum_rv *= dg;
            L += dl_k;
            R += dr_k;
            /* Keep a little drum room, but not the long wash that reads as echo on the kit */
            rv += drum_rv * 0.35f;

            float chord_pk = 0.0f, bass_pk = 0.0f;
            float drum_pk = (fabsf(dl_k) + fabsf(dr_k)) * 0.5f;
            render_backing(dt, sc_gain, cg, bg, &L, &R, &rv, &dl, &dr, &chord_pk, &bass_pk);

            float sl = 0.0f, sr = 0.0f, srv = 0.0f, sdl = 0.0f, sdr = 0.0f;
            render_stab(dt, &sl, &sr, &srv, &sdl, &sdr);
            sl *= cg; sr *= cg; srv *= cg; sdl *= cg; sdr *= cg;
            L += sl; R += sr; rv += srv; dl += sdl; dr += sdr;
            chord_pk = fmaxf(chord_pk, (fabsf(sl) + fabsf(sr)) * 0.5f);

            float bl = 0.0f, br = 0.0f;
            render_boom(dt, &bl, &br);
            bl *= dg; br *= dg;
            L += bl; R += br;
            drum_pk = fmaxf(drum_pk, (fabsf(bl) + fabsf(br)) * 0.5f);

            float pre_l = L, pre_r = R;
            render_pbass(dt, sc_gain, &L, &R, &dl, &dr);
            bass_pk = fmaxf(bass_pk, (fabsf(L - pre_l) + fabsf(R - pre_r)) * 0.5f);

            float fxl = 0.0f, fxr = 0.0f, fxdl = 0.0f, fxdr = 0.0f, fxrv = 0.0f;
            render_fx_pads(dt, &fxl, &fxr, &fxdl, &fxdr, &fxrv);
            if (g.solo_stem == 0 || g.solo_stem == 3) {
                L += fxl; R += fxr; dl += fxdl; dr += fxdr; rv += fxrv;
            }

            SynthVoice *ld = &g.lead;
            if (ld->gate_timer > 0.0f) ld->gate_timer -= dt;
            if (ld->min_hold > 0.0f) ld->min_hold -= dt;
            bool lead_held = g.dpad_mode == DPAD_LEAD && g.dpad_degree >= 0;
            bool lead_gate = g.arp_on ? (ld->gate_timer > 0.0f) : (lead_held || ld->min_hold > 0.0f);

            /* Render D-pad voices into a bus first so the DJ echo throw can grab them without drums */
            float bus_l = 0.0f, bus_r = 0.0f, bdl = 0.0f, bdr = 0.0f, brv = 0.0f;
            synth_render(ld, lead_gate, dt, &bus_l, &bus_r, &bdl, &bdr, &brv);
            if (g.harm.active) {
                if (g.harm.gate_timer > 0.0f) g.harm.gate_timer -= dt;
                bool hg = g.harmony && (g.arp_on ? g.harm.gate_timer > 0.0f : lead_gate);
                float hl = 0.0f, hr = 0.0f, hdl = 0.0f, hdr = 0.0f, hrv = 0.0f;
                synth_render(&g.harm, hg, dt, &hl, &hr, &hdl, &hdr, &hrv);
                bus_l += hl * 0.6f;
                bus_r += hr * 0.6f;
                bdl += hdl * 0.6f;
                bdr += hdr * 0.6f;
                brv += hrv * 0.6f;
            }
            if (ld->active && ld->degree >= 0 && ld->degree < 8)
                g.viz_notes[ld->degree] = fmaxf(g.viz_notes[ld->degree], ld->env);

            if (g.seq.gate_timer > 0.0f) g.seq.gate_timer -= dt;
            synth_render(&g.seq, g.seq.gate_timer > 0.0f, dt, &bus_l, &bus_r, &bdl, &bdr, &brv);
            if (g.seq_arp.gate_timer > 0.0f) g.seq_arp.gate_timer -= dt;
            synth_render(&g.seq_arp, g.seq_arp.gate_timer > 0.0f, dt, &bus_l, &bus_r, &bdl, &bdr, &brv);

            bus_l *= lg;
            bus_r *= lg;
            bdl *= lg;
            bdr *= lg;
            brv *= lg;
            float lead_pk = (fabsf(bus_l) + fabsf(bus_r)) * 0.5f;

            g.stem_vu[0] = fmaxf(chord_pk * 1.8f, g.stem_vu[0] * 0.99982f);
            g.stem_vu[1] = fmaxf(bass_pk  * 1.4f, g.stem_vu[1] * 0.99982f);
            g.stem_vu[2] = fmaxf(drum_pk  * 1.1f, g.stem_vu[2] * 0.99982f);
            g.stem_vu[3] = fmaxf(lead_pk  * 1.6f, g.stem_vu[3] * 0.99982f);

            L += bus_l;
            R += bus_r;
            dl += bdl;
            dr += bdr;
            rv += brv;

            /* DJ echo throw: only the D-pad bus, never drums or the band */
            g.throw_amt += ((g.echo_throw ? 1.0f : 0.0f) - g.throw_amt) * 0.002f;
            if (g.throw_amt > 0.001f) {
                dl += bus_l * g.throw_amt * 0.8f;
                dr += bus_r * g.throw_amt * 0.8f;
            }

            /* Ping-pong dotted-eighth delay */
            int rp = g.delay_pos - delay_samples;
            if (rp < 0) rp += DELAY_MAX;
            g.dlp_l += 0.28f * (g.delay_l[rp] - g.dlp_l);
            g.dlp_r += 0.28f * (g.delay_r[rp] - g.dlp_r);
            float fb = fminf(0.75f, 0.42f + g.smooth_filter * 0.16f + (g.engine == SYNTH_DUB_CHORD ? 0.12f : 0.0f)
                                    + g.throw_amt * 0.3f + g.siren_env * 0.2f + cart_active()->space * 0.08f);
            g.delay_l[g.delay_pos] = dl + g.dlp_r * fb;
            g.delay_r[g.delay_pos] = dr + g.dlp_l * fb;
            if (++g.delay_pos >= DELAY_MAX) g.delay_pos = 0;
            L += g.dlp_l * 0.48f;
            R += g.dlp_r * 0.48f;

            /* Stereo Schroeder reverb */
            float space = cart_active()->space;
            float rfb = space * 0.07f;
            float ri = rv * 0.22f * (1.0f - space * 0.45f);
            float rl = comb_tick(g.comb1_l, COMB_1, &g.c1l, ri, 0.80f + rfb) + comb_tick(g.comb2_l, COMB_2, &g.c2l, ri, 0.78f + rfb)
                     + comb_tick(g.comb3_l, COMB_3, &g.c3l, ri, 0.82f + rfb) + comb_tick(g.comb4_l, COMB_4, &g.c4l, ri, 0.76f + rfb);
            float rr = comb_tick(g.comb1_r, COMB_1 + 23, &g.c1r, ri, 0.80f + rfb) + comb_tick(g.comb2_r, COMB_2 + 23, &g.c2r, ri, 0.78f + rfb)
                     + comb_tick(g.comb3_r, COMB_3 + 23, &g.c3r, ri, 0.82f + rfb) + comb_tick(g.comb4_r, COMB_4 + 23, &g.c4r, ri, 0.76f + rfb);
            rl = allpass_tick(g.ap2_l, AP_2, &g.a2l, allpass_tick(g.ap1_l, AP_1, &g.a1l, rl));
            rr = allpass_tick(g.ap2_r, AP_2 + 19, &g.a2r, allpass_tick(g.ap1_r, AP_1 + 19, &g.a1r, rr));
            L += rl * 0.28f * (0.45f + 0.55f * sc_gain);
            R += rr * 0.28f * (0.45f + 0.55f * sc_gain);

            /* DJ kill-lows and low-pass sweep on the master */
            g.kill_amt += ((g.kill_low ? 1.0f : 0.0f) - g.kill_amt) * 0.0015f;
            g.lp_amt += ((g.lowpass ? 1.0f : 0.0f) - g.lp_amt) * 0.00006f;
            if (g.kill_amt > 0.002f) {
                float cut = 20.0f + g.kill_amt * g.kill_amt * 420.0f;
                float hl, hr;
                svf_process(&g.mhp_l, L, cut, 0.3f, NULL, NULL, &hl);
                svf_process(&g.mhp_r, R, cut, 0.3f, NULL, NULL, &hr);
                L = hl;
                R = hr;
            }
            if (g.lp_amt > 0.002f) {
                float cut = 18000.0f * powf(320.0f / 18000.0f, g.lp_amt);
                float ll, lr;
                svf_process(&g.mlp_l, L, cut, 0.45f, &ll, NULL, NULL);
                svf_process(&g.mlp_r, R, cut, 0.45f, &lr, NULL, NULL);
                L = ll;
                R = lr;
            }

            /* Vinyl dust when the cart asks for it */
            if (cart_active()->vinyl) {
                const Cartridge *vc = cart_active();
                if (frand01() < vc->vinyl_rate) g.crackle = white() * vc->vinyl_dust;
                g.crackle *= 0.86f;
                float hiss = white() * vc->vinyl_hiss;
                L += g.crackle + hiss;
                R += g.crackle * 0.8f + hiss;
            }

            /* L2: beat-repeat that tightens into a riser */
            if (g.stutter_on) {
                g.riser_t += dt;
                g.riser_amt = clampf(g.riser_t / (8.0f * 60.0f / g.bpm), 0.0f, 1.0f);
                g.smooth_riser = g.riser_amt;
                float div = g.riser_amt < 0.34f ? 0.5f : (g.riser_amt < 0.67f ? 0.25f : 0.125f);
                int len = (int)((60.0f / g.bpm) * div * (float)SAMPLE_RATE);
                if (len < 256) len = 256;
                if (len > STUT_MAX / 2) len = STUT_MAX / 2;
                if (!g.stut_latched) {
                    g.stut_latched = true;
                    g.stut_read = 0;
                    g.stut_len = len;
                }
                if (g.stut_read == 0) g.stut_len = len;
                int idx = g.stut_write - g.stut_len + g.stut_read;
                while (idx < 0) idx += STUT_MAX;
                idx %= STUT_MAX;
                float win = 1.0f;
                if (g.stut_read < 64) win = (float)g.stut_read / 64.0f;
                else if (g.stut_read > g.stut_len - 96) win = (float)(g.stut_len - g.stut_read) / 96.0f;
                L = g.stut_l[idx] * win;
                R = g.stut_r[idx] * win;
                if (++g.stut_read >= g.stut_len) g.stut_read = 0;
            } else {
                g.stut_l[g.stut_write] = L;
                g.stut_r[g.stut_write] = R;
                if (++g.stut_write >= STUT_MAX) g.stut_write = 0;
                g.stut_latched = false;
                g.smooth_riser *= 0.9997f;
            }

            if (g.smooth_riser > 0.002f) {
                float a2 = g.smooth_riser * g.smooth_riser;
                float hpl, hpr, nb;
                svf_process(&g.riser_hp_l, L, 25.0f + a2 * 2400.0f, 0.5f, NULL, NULL, &hpl);
                svf_process(&g.riser_hp_r, R, 25.0f + a2 * 2400.0f, 0.5f, NULL, NULL, &hpr);
                svf_process(&g.riser_noise, white(), 600.0f + g.smooth_riser * 7000.0f, 0.5f, NULL, &nb, NULL);
                L = hpl + nb * a2 * 0.14f;
                R = hpr + nb * a2 * 0.14f;
            }

            /* L2 + R2: tape stop. FX pad Y: rewind (tape read backwards, speeding up) */
            if (!g.rewinding) {
                g.tape_l[g.tape_w] = L;
                g.tape_r[g.tape_w] = R;
            }
            if (g.rewinding) {
                g.rewind_t += dt;
                g.rewind_speed = fminf(3.2f, g.rewind_speed + dt * 4.0f);
                g.tape_pos -= (double)g.rewind_speed;
                while (g.tape_pos < 0.0) g.tape_pos += (double)TAPE_MAX;
                int i0 = (int)g.tape_pos & (TAPE_MAX - 1);
                int i1 = (i0 + 1) & (TAPE_MAX - 1);
                float fr = (float)(g.tape_pos - floor(g.tape_pos));
                float gain = clampf(1.0f - (g.rewind_t - 1.2f) / 0.6f, 0.0f, 1.0f);
                L = (g.tape_l[i0] + (g.tape_l[i1] - g.tape_l[i0]) * fr) * gain;
                R = (g.tape_r[i0] + (g.tape_r[i1] - g.tape_r[i0]) * fr) * gain;
            } else if (g.tape_engaged) {
                g.tape_pos += (double)g.tape_speed;
                if (g.tape_pos >= (double)TAPE_MAX) g.tape_pos -= (double)TAPE_MAX;
                int i0 = (int)g.tape_pos;
                int i1 = (i0 + 1) & (TAPE_MAX - 1);
                float fr = (float)(g.tape_pos - (double)i0);
                float gain = fminf(1.0f, g.tape_speed * 4.0f);
                L = (g.tape_l[i0] + (g.tape_l[i1] - g.tape_l[i0]) * fr) * gain;
                R = (g.tape_r[i0] + (g.tape_r[i1] - g.tape_r[i0]) * fr) * gain;
            } else if (g.tape_fade < 1.0f) {
                g.tape_fade = fminf(1.0f, g.tape_fade + dt * 80.0f);
                L *= g.tape_fade;
                R *= g.tape_fade;
            }
            if (!g.rewinding) g.tape_w = (g.tape_w + 1) & (TAPE_MAX - 1);
        } else {
            /* Attract mode: slow breathing Fmaj9 pad */
            g.attract_ph = wrap1(g.attract_ph + dt * 0.35f);
            float swell = 0.5f - 0.5f * cosf(g.attract_ph * TAU_F);
            g.ap1 = wrap1(g.ap1 + 174.61f * dt);
            g.ap2 = wrap1(g.ap2 + 220.00f * dt);
            g.ap3 = wrap1(g.ap3 + 261.63f * dt);
            float pad = (sinf(g.ap1 * TAU_F) + sinf(g.ap2 * TAU_F) * 0.8f + sinf(g.ap3 * TAU_F) * 0.7f) * 0.028f * swell;
            L = pad;
            R = pad * 0.95f;
        }

        if (g.playing && g.metro_env > 0.0005f) {
            g.metro_env *= expf(-dt * 95.0f);
            g.metro_ph = wrap1(g.metro_ph + g.metro_freq * dt);
            float mc_s = sinf(g.metro_ph * TAU_F) * g.metro_env * 0.24f;
            L += mc_s;
            R += mc_s;
        }

        float drv = g.playing ? cart_active()->master_drive : 0.0f;
        float pre = 1.1f + drv * 1.45f;
        float comp = 1.0f / (1.0f + drv * 0.24f);
        float mvol = clampf(g.master_vol, 0.0f, 1.0f);
        L = fast_tanh(L * pre) * comp * mvol;
        R = fast_tanh(R * pre) * comp * mvol;
        out[i * 2 + 0] = L;
        out[i * 2 + 1] = R;

        if ((i & 1) == 0) {
            g.scope_l[g.scope_w] = L;
            g.scope_r[g.scope_w] = R;
            g.scope_w = (g.scope_w + 1) & (SCOPE_SAMPLES - 1);
        }
        g.vu_l = fmaxf(fabsf(L), g.vu_l * 0.99985f);
        g.vu_r = fmaxf(fabsf(R), g.vu_r * 0.99985f);

        for (int d = 0; d < DRUM_COUNT; d++) g.viz_drums[d] *= 0.99905f;
        for (int p = 0; p < PAD_COUNT; p++) g.viz_pads[p] *= 0.9991f;
        for (int n = 0; n < 8; n++) g.viz_notes[n] *= 0.99915f;
        g.viz_chord *= 0.9992f;
        g.viz_bass *= 0.9991f;
    }
}

void sdl_audio_cb(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    render_engine_frames((float *)stream, len / (int)(sizeof(float) * 2));
}
