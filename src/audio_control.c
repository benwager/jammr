/* Live performance control: setters, pads, arp, drums into the looper. */
#include "audio_internal.h"

void audio_set_playing(bool on) {
    lock_audio();
    if (on && !g.playing) {
        g.beats = 0.0;
        g.last_step = -1;
        g.chord_slot = 0;
    }
    if (!on) {
        cancel_drop();
        g.rewinding = false;
        g.pbass_gate = false;
        g.player_bass_active = false;
        g.player_root = -1;
        rec_close();
    }
    g.playing = on;
    unlock_audio();
}

const char *audio_step_bass_style(int dir) {
    static const char *NAMES[BASS_STYLE_COUNT] = {
        "BASS  CLASSIC", "BASS  SUB", "BASS  WOBBLE", "BASS  REESE",
        "BASS  ACID SQ", "BASS  FM DONK", "BASS  SLAP", "BASS  GROWLER", "BASS  PICKED"
    };
    lock_audio();
    int cur = pbass_style_now();
    g.pbass_style = ((cur + dir) % BASS_STYLE_COUNT + BASS_STYLE_COUNT) % BASS_STYLE_COUNT;
    const char *name = NAMES[g.pbass_style];
    unlock_audio();
    return name;
}

const char *audio_cycle_bass_style(void) {
    return audio_step_bass_style(1);
}

const char *audio_bass_style_name_for(int style) {
    static const char *NAMES[BASS_STYLE_COUNT] = {
        "CLASSIC", "SUB", "WOBBLE", "REESE", "ACID SQ", "FM DONK", "SLAP", "GROWLER", "PICKED"
    };
    return NAMES[(style >= 0 && style < BASS_STYLE_COUNT) ? style : 0];
}

const char *audio_bass_style_name(void) {
    lock_audio();
    int s = pbass_style_now();
    unlock_audio();
    return audio_bass_style_name_for(s);
}

const char *audio_step_chord_style(int dir) {
    static const char *NAMES[CHORD_STYLE_COUNT] = {
        "CHORDS  STAB", "CHORDS  WARM", "CHORDS  GLASS", "CHORDS  DEEP", "CHORDS  BRASS", "CHORDS  ORGAN"
    };
    lock_audio();
    g.chord_style = ((g.chord_style + dir) % CHORD_STYLE_COUNT + CHORD_STYLE_COUNT) % CHORD_STYLE_COUNT;
    const char *name = NAMES[g.chord_style];
    unlock_audio();
    return name;
}

const char *audio_cycle_chord_style(void) {
    return audio_step_chord_style(1);
}

const char *audio_chord_style_name_for(int style) {
    static const char *NAMES[CHORD_STYLE_COUNT] = {
        "STAB", "WARM", "GLASS", "DEEP", "BRASS", "ORGAN"
    };
    return NAMES[(style >= 0 && style < CHORD_STYLE_COUNT) ? style : 0];
}

const char *audio_chord_style_name(void) {
    lock_audio();
    int s = g.chord_style;
    unlock_audio();
    return audio_chord_style_name_for(s);
}

void audio_set_synth_engine(SynthEngine eng) {
    lock_audio();
    g.engine = eng;
    memset(&g.lead, 0, sizeof(g.lead));
    memset(&g.harm, 0, sizeof(g.harm));
    g.lead.echo_amt = g.harm.echo_amt = -1.0f;
    unlock_audio();
}

void audio_set_key(MusicKey k) {
    lock_audio();
    g.key = k;
    if (g.playing && g.backing == BACKING_FULL && cart_active()->pulse_beats <= 0.0f) trigger_chord(g.chord_slot, 0.75f);
    unlock_audio();
}

void audio_set_backing(BackingMode b) {
    lock_audio();
    g.backing = b;
    unlock_audio();
}

void audio_set_bpm(float bpm) {
    lock_audio();
    g.bpm = clampf(bpm, 60.0f, 200.0f);
    if (g.app) g.app->bpm = g.bpm;
    unlock_audio();
}

void audio_set_master_volume(float vol) {
    lock_audio();
    g.master_vol = clampf(vol, 0.0f, 1.0f);
    unlock_audio();
}

void audio_set_metronome(MetronomeMode m) {
    lock_audio();
    g.metronome = (m >= 0 && m < METRO_COUNT) ? m : METRO_OFF;
    unlock_audio();
}

void audio_set_pad_mode(PadMode m) {
    lock_audio();
    g.pad_mode = m;
    unlock_audio();
}

void audio_set_dpad_mode(DpadMode m) {
    lock_audio();
    rec_close();
    g.dpad_mode = m;
    g.pbass_gate = false;
    if (!g.stab.follow) g.stab.gate = false;
    unlock_audio();
}

void audio_set_performance(const Performance *p) {
    lock_audio();
    bool was_arp = g.arp_on;
    bool oct_changed = p->octave_up != g.octave_up;
    int prev = g.dpad_degree;

    g.octave_up = p->octave_up;
    g.arp_on = p->arp_on;
    g.filter_open = p->filter_open;
    g.tape_stop = p->tape_stop;
    g.kill_low = p->kill_low;
    g.echo_throw = p->echo_throw;
    g.lowpass = p->lowpass;
    g.bend = p->bend;
    g.vibrato = p->vibrato;
    g.harmony = p->harmony;
    g.gate_fx = p->gate;

    bool build = p->build && !p->tape_stop;
    if (build && !g.build_held && g.drop_pending) cancel_drop();
    if (!build && g.build_held) {
        if (g.riser_amt > 0.15f && !p->tape_stop) {
            schedule_drop(DROP_BUILD);
        } else {
            g.riser_t = 0.0f;
            g.riser_amt = 0.0f;
            g.smooth_riser = 0.0f;
        }
    }
    g.build_held = build;
    g.stutter_on = build || g.hold_stutter;

    int deg = (p->degree >= 0 && p->degree < 8) ? p->degree : -1;
    g.dpad_degree = deg;
    if (!p->arp_on && was_arp && deg < 0) {
        g.lead.gate_timer = 0.0f;
        g.harm.gate_timer = 0.0f;
        g.pbass_gate_timer = 0.0f;
    }
    if (deg >= 0) {
        bool changed = deg != prev || oct_changed || (was_arp != p->arp_on);
        if (p->arp_on) {
            if (!was_arp) rec_close();
            if (changed) {
                /* Instant thumb pickup when pressing a D-pad direction mid-step (>45ms before next grid tick) */
                double rate = (double)ARPS[g.arp_mode].rate;
                double next_q = floor(g.beats * rate) + 1.0;
                double rem_sec = ((next_q / rate) - g.beats) * (60.0 / fmax((double)g.bpm, 60.0));
                if (rem_sec > 0.045) {
                    float gt = (float)(rem_sec * 0.72);
                    int idx = COMPASS_IDX[deg];
                    if (g.dpad_mode == DPAD_BASS) {
                        bass_note_on(idx, p->octave_up, false);
                        g.pbass_gate_timer = gt;
                    } else if (g.dpad_mode == DPAD_CHORDS) {
                        chord_play(idx, p->octave_up);
                        g.stab.gate = false;
                        g.stab.gate_timer = gt;
                    } else {
                        lead_note_on(idx, deg, p->octave_up, false);
                        g.lead.gate_timer = gt;
                        g.harm.gate_timer = gt;
                    }
                    g.viz_notes[deg] = 1.0f;
                }
            }
        } else if (changed) {
            switch (g.dpad_mode) {
            case DPAD_BASS:
                bass_note_on(COMPASS_IDX[deg], p->octave_up, prev >= 0);
                break;
            case DPAD_CHORDS:
                chord_play(COMPASS_IDX[deg], p->octave_up);
                break;
            case DPAD_LEAD:
            default:
                lead_note_on(COMPASS_IDX[deg], deg, p->octave_up, prev >= 0);
                g.lead.min_hold = 0.09f;
                break;
            }
            g.viz_notes[deg] = 1.0f;
            g.rec_pend_close = false;
            rec_note((int)g.dpad_mode, COMPASS_IDX[deg], p->octave_up, true);
        }
    } else {
        /* Defer close to the next sequencer step so a 1-frame glitch doesn't chop holds */
        if (g.rec_track >= 0) g.rec_pend_close = true;
    }
    g.pbass_gate = g.dpad_mode == DPAD_BASS && deg >= 0 && !p->arp_on;
    if (!g.studio_mode && p->arp_on && g.dpad_mode == DPAD_BASS) {
        g.player_bass_active = true;
    }
    if (g.dpad_mode == DPAD_CHORDS && deg < 0 && !g.stab.follow) g.stab.gate = false;
    unlock_audio();
}

void record_loop_bit(int bit) {
    if (!g.loop_rec || !g.playing) return;
    bool future;
    int st = quantize_loop_step(&future);
    g.loop_drums[st] |= (uint8_t)(1u << bit);
    if (future) g.loop_skip[st] |= (uint8_t)(1u << bit);
    if (bit == LOOP_STAB_BIT && g.loop_stab_len[st] < 1) g.loop_stab_len[st] = 1;
    if (bit == LOOP_BOOM_BIT && g.loop_boom_len[st] < 1) g.loop_boom_len[st] = 1;
    note_loop_part(loop_part_for_bit(bit));
}

static bool g_swallow_pad_release = false;

void audio_swallow_pad_release(bool on) {
    lock_audio();
    g_swallow_pad_release = on;
    unlock_audio();
}

void audio_choke_held_build(void) {
    lock_audio();
    if (!g.drop_pending) {
        g.build_held = false;
        g.hold_stutter = false;
        g.stutter_on = false;
        g.riser_t = 0.0f;
        g.riser_amt = 0.0f;
        g.smooth_riser = 0.0f;
    }
    unlock_audio();
}

void audio_pad(PadId pad, bool down) {
    if (pad < 0 || pad >= PAD_COUNT) return;
    lock_audio();
    bool was = g.pad_down[pad];
    g.pad_down[pad] = down;
    if (down && !was) g.pad_t[pad] = 0.0f;
    if (down == was) {
        unlock_audio();
        return;
    }
    if (!down && g_swallow_pad_release) {
        g.stab.gate = false;
        g.boom.gate = false;
        if (g.rec_pad >= 0) rec_pad_close();
        g.rolling = false;
        g.roll_amt = 0.0f;
        g.roll_div = 0;
        g.breakdown = false;
        g.horn_on = false;
        g.laser_on = false;
        g.rewinding = false;
        unlock_audio();
        return;
    }
    if (g.pad_mode == PADMODE_DRUMKIT) {
        kit_pad_hit(pad, down);
        unlock_audio();
        return;
    }
    if (g.pad_mode == PADMODE_FX) {
        fx_pad_event(pad, down);
        unlock_audio();
        return;
    }
    if (down) {
        if ((pad == PAD_ROLL && g.hold_roll) || (pad == PAD_BREAK && g.hold_break)) cancel_drop();
        switch (pad) {
        case PAD_STAB:
            stab_trigger(1.0f, true);
            rec_pad_start(0);
            break;
        case PAD_BOOM:
            boom_trigger(1.0f, true);
            rec_pad_start(1);
            break;
        case PAD_ROLL:
            spawn_drum(DRUM_SNARE, 1.0f, 0);
            g.viz_pads[PAD_ROLL] = 1.0f;
            record_loop_bit(DRUM_SNARE);
            break;
        case PAD_BREAK:
            spawn_drum(DRUM_CLAP, 1.0f, 0);
            g.viz_pads[PAD_BREAK] = 1.0f;
            record_loop_bit(DRUM_CLAP);
            break;
        default:
            break;
        }
    } else {
        switch (pad) {
        case PAD_STAB:
            g.stab.gate = false;
            if (g.rec_pad == 0) rec_pad_close();
            break;
        case PAD_BOOM:
            g.boom.gate = false;
            if (g.rec_pad == 1) rec_pad_close();
            break;
        case PAD_ROLL:
            if (g.rolling && g.beats - g.roll_start >= 2.0 && g.playing) {
                schedule_drop(DROP_ROLL);
            } else {
                g.rolling = false;
                g.roll_amt = 0.0f;
                g.roll_div = 0;
            }
            break;
        case PAD_BREAK:
            if (g.breakdown && g.playing) schedule_drop(DROP_BREAK);
            else g.breakdown = false;
            break;
        default:
            break;
        }
    }
    unlock_audio();
}

void audio_set_arp_mode(ArpMode m) {
    lock_audio();
    g.arp_mode = (m >= 0 && m < ARP_COUNT) ? m : ARP_UP;
    g.arp_step = 0;
    g.arp_tick3 = -1;
    unlock_audio();
}

const char *audio_arp_name(ArpMode m) {
    return ARPS[(m >= 0 && m < ARP_COUNT) ? m : 0].name;
}

void audio_trigger_drum(DrumId id, float velocity, bool record_to_loop) {
    lock_audio();
    spawn_drum(id, velocity, 0);
    if (record_to_loop && g.loop_rec && g.playing) {
        bool future;
        int st = quantize_loop_step(&future);
        g.loop_drums[st] |= (uint8_t)(1u << id);
        if (future) g.loop_skip[st] |= (uint8_t)(1u << id);
    }
    unlock_audio();
}

void audio_trigger_hat_open(float velocity) {
    lock_audio();
    spawn_drum(DRUM_HAT, velocity, DF_OPEN);
    unlock_audio();
}

void audio_set_solo_stem(int stem) {
    lock_audio();
    g.solo_stem = (stem >= 0 && stem <= 4) ? stem : 0;
    unlock_audio();
}

void audio_set_seq_paused(bool paused) {
    lock_audio();
    g.seq_paused = paused;
    unlock_audio();
}

void audio_set_studio_mode(bool on) {
    lock_audio();
    g.studio_mode = on;
    if (on) {
        g.stab.gate = false;
        g.stab.gate_timer = 0.0f;
        g.pbass_gate = false;
        g.pbass_gate_timer = 0.0f;
        g.seq.gate_timer = 0.0f;
        g.seq_arp.gate_timer = 0.0f;
    }
    unlock_audio();
}

void audio_cue_turnaround_preview(void) {
    lock_audio();
    const Cartridge *c = cart_active();
    int target_bar = 7;
    if (c->fill_interval == FILL_INT_4_ALL) target_bar = 3;
    else if (c->fill_interval == FILL_INT_16) target_bar = 15;
    int target_st = target_bar * 16 + 8;
    double frac = fmod(g.beats, 0.25);
    if (frac < 0.0) frac = 0.0;
    g.beats = (double)target_st * 0.25 + frac;
    g.last_step = target_st - 1;
    g.rand_fill_bar = -1; /* force a fresh roll when previewing FILL_RANDOM */
    unlock_audio();
}

void audio_preview_drop_impact(void) {
    lock_audio();
    /* Choke any still-ringing preview drop voices so rapid cycling stays crisp */
    g.boom.active = false;
    g.boom.env = 0.0f;
    g.stab.gate = false;
    g.stab.env = 0.0f;
    g.stab.level = 0.0f;
    g.siren_env = 0.0f;
    g.laser_on = false;
    for (int i = 0; i < MAX_DRUM_VOICES; i++) {
        if (g.drums[i].active && (g.drums[i].flags & (DF_BOOM | DF_DROP | DF_CRASH))) {
            g.drums[i].choke = 1.0f;
        }
    }
    if (cart_active()->drop_style == IMPACT_DRY_CUT) {
        memset(g.delay_l, 0, sizeof(g.delay_l));
        memset(g.delay_r, 0, sizeof(g.delay_r));
        g.dlp_l = g.dlp_r = 0.0f;
    }
    drop_impact();
    g.viz_drop_flash = 0.85f;
    unlock_audio();
}

void audio_preview_chord(int scale_root) {
    const Cartridge *c = cart_active();
    int artic = CHORD_ART_STRAIGHT;
    switch (c->chord_feel) {
    case CHORD_FEEL_CHOP:       artic = CHORD_ART_CHOP; break;
    case CHORD_FEEL_STRUM_UP:
    case CHORD_FEEL_STRUM_ALT:  artic = CHORD_ART_STRUM_UP; break;
    case CHORD_FEEL_STRUM_DOWN: artic = CHORD_ART_STRUM_DOWN; break;
    case CHORD_FEEL_ROLL:       artic = CHORD_ART_ROLL; break;
    case CHORD_FEEL_SWELL:      artic = CHORD_ART_SWELL; break;
    default:                    artic = CHORD_ART_STRAIGHT; break;
    }
    audio_preview_chord_artic(scale_root, artic);
}

void audio_preview_note(int scale_idx) {
    lock_audio();
    lead_note_on(scale_idx, 0, false, false);
    g.lead.min_hold = 0.22f;
    unlock_audio();
}

void audio_preview_bass_step(char pitch_ch, char wob_ch) {
    lock_audio();
    g.bass.wob_ph = 0.0f;
    trigger_bass_ex(pitch_ch, wob_ch);
    unlock_audio();
}

void audio_preview_bass(void) {
    audio_preview_bass_step('R', '.');
}
