/* Swung clock, song form, arp, and bar-synced drops. */
#include "audio_internal.h"

/* =========================================================================
 * Sequencer: swung 16th clock, 16-bar song form, fills, looper, arp
 * ========================================================================= */

int swung_step(double beats, float swing) {
    double eighths = beats * 2.0;
    double e = floor(eighths);
    double frac = eighths - e;
    return (int)e * 2 + (frac >= (double)swing ? 1 : 0);
}

static void play_char(DrumId id, char ch) {
    float vel;
    int flags = 0;
    switch (ch) {
    case 'X': vel = 1.0f; break;
    case 'x': vel = 0.75f; break;
    case 'h': vel = 0.50f; break;
    case 'g': vel = 0.30f; break;
    case 'o': vel = 0.62f; flags = DF_OPEN; break;
    default: return;
    }
    spawn_drum(id, vel * (0.9f + 0.2f * frand01()), flags);
}

/* Lead note plus, when Express harmony is held, a diatonic third above */
void lead_note_on(int scale_idx, int degree, bool oct, bool legato) {
    synth_note_on(&g.lead, scale_idx, degree, oct, legato);
    if (g.harmony) synth_note_on(&g.harm, scale_idx + 2, degree, oct, legato);
}


static int idx_to_degree(int idx) {
    for (int d = 0; d < 8; d++) {
        if (COMPASS_IDX[d] == idx) return d;
    }
    return -1;
}

/* Which loop track the player is sounding right now (-1 = none) */
static int live_track(void) {
    if (g.arp_on) return LOOPTRK_ARP;
    if (g.dpad_degree < 0) return -1;
    return (int)g.dpad_mode;
}

/* Absolute 16th-note index — same rounding as quantize_loop_step */
static long abs_step_rounded(void) {
    return (long)floor(g.beats * 4.0 + 0.5);
}

/* Stretch/clear the note currently being held so the piano roll grows live */
static void rec_update_len(void) {
    if (g.rec_track < 0) return;
    int lsteps = active_loop_steps();
    long len = abs_step_rounded() - g.rec_start;
    if (len < 1) len = 1;
    if (len > lsteps) len = lsteps;
    LoopNote *trk = g.trk[g.rec_track];
    trk[g.rec_step].len = (uint8_t)len;
    for (int i = 1; i < len; i++) trk[(g.rec_step + i) & (lsteps - 1)].idx = -1;
}

/* Write the length of the note that's being held, and clear what it plays over on its track */
void rec_close(void) {
    if (g.rec_track < 0) return;
    rec_update_len();
    g.rec_track = -1;
    g.rec_pend_close = false;
}

void rec_pad_close(void) {
    if (g.rec_pad < 0) return;
    int lsteps = active_loop_steps();
    long len = abs_step_rounded() - g.rec_pad_start;
    if (len < 1) len = 1;
    if (len > lsteps) len = lsteps;
    uint8_t *lens = g.rec_pad == 0 ? g.loop_stab_len : g.loop_boom_len;
    lens[g.rec_pad_step] = (uint8_t)len;
    g.rec_pad = -1;
}

static void rec_pad_update(void) {
    if (g.rec_pad < 0) return;
    int lsteps = active_loop_steps();
    long len = abs_step_rounded() - g.rec_pad_start;
    if (len < 1) len = 1;
    if (len > lsteps) len = lsteps;
    uint8_t *lens = g.rec_pad == 0 ? g.loop_stab_len : g.loop_boom_len;
    lens[g.rec_pad_step] = (uint8_t)len;
}

void rec_pad_start(int which /*0=stab 1=boom*/) {
    rec_pad_close();
    if (!g.loop_rec || !g.playing) return;
    bool future;
    int st = quantize_loop_step(&future);
    int bit = which == 0 ? LOOP_STAB_BIT : LOOP_BOOM_BIT;
    g.loop_drums[st] |= (uint8_t)(1u << bit);
    if (future) g.loop_skip[st] |= (uint8_t)(1u << bit);
    uint8_t *lens = which == 0 ? g.loop_stab_len : g.loop_boom_len;
    lens[st] = 1;
    g.rec_pad = which;
    g.rec_pad_step = st;
    g.rec_pad_start = abs_step_rounded();
    note_loop_part(loop_part_for_bit(bit));
}

/* Bake the R2 echo into a loop note: dry unless the filter was meaningfully open */
static uint8_t bake_echo(void) {
    if (g.smooth_filter < 0.25f && !g.filter_open) return 0;
    float e = 0.16f + g.smooth_filter * 0.45f;
    if (e > 1.0f) e = 1.0f;
    return (uint8_t)(e * 255.0f + 0.5f);
}

void rec_note(int track, int idx, bool oct, bool held) {
    rec_close();
    if (g.studio_mode || !g.loop_rec || !g.playing) return;
    bool future;
    int st = quantize_loop_step(&future);
    LoopNote *n = &g.trk[track][st];
    n->idx = (int8_t)idx;
    n->len = 1;
    n->oct = oct;
    n->skip = future;
    n->is_arp = false;
    n->slide = false;
    n->dpad_src = (uint8_t)track;
    n->gate_pct = 0;
    n->vel_pct = 100;
    n->engine = g.engine;
    n->echo = bake_echo();
    g.trk_has[track] = true;
    if (track == LOOPTRK_LEAD) note_loop_part(LOOPPART_LEAD);
    else if (track == LOOPTRK_BASS) note_loop_part(LOOPPART_BASS);
    else if (track == LOOPTRK_CHORDS) note_loop_part(LOOPPART_CHORDS);
    if (held) {
        g.rec_track = track;
        g.rec_step = st;
        g.rec_start = abs_step_rounded();
    }
}

static void rec_arp_step(DpadMode src_mode, int exact_st, int idx, bool oct, float gate_sec, float vel, bool slide) {
    rec_close();
    if (g.studio_mode || !g.loop_rec || !g.playing) return;
    int lsteps = active_loop_steps();
    bool future = false;
    int st = (exact_st >= 0) ? (exact_st & (lsteps - 1)) : quantize_loop_step(&future);
    LoopNote *n = &g.trk[LOOPTRK_ARP][st];
    if (idx < 0) {
        n->idx = -1;
        n->skip = false;
        return;
    }
    float step_sec = 15.0f / fmaxf(g.bpm, 60.0f);
    n->idx = (int8_t)idx;
    n->len = 1;
    n->oct = oct;
    n->skip = future;
    n->is_arp = true;
    n->slide = slide;
    n->dpad_src = (uint8_t)src_mode;
    n->gate_pct = (uint8_t)clampf((gate_sec / step_sec) * 100.0f + 0.5f, 15.0f, 120.0f);
    n->vel_pct  = (uint8_t)clampf(vel * 100.0f + 0.5f, 30.0f, 120.0f);
    n->engine = g.engine;
    n->echo = bake_echo();
    g.trk_has[LOOPTRK_ARP] = true;
    if (src_mode == DPAD_BASS) g.arp_has_bass = true;
    if (src_mode == DPAD_CHORDS) g.arp_has_chords = true;
    note_loop_part(LOOPPART_ARP);
}

/* Does a recorded chord note cover this loop step? back=0 means it starts here. */
static LoopNote *chord_cover_at(int s32, int *back_out) {
    int lsteps = active_loop_steps();
    for (int b = 0; b < lsteps; b++) {
        int s = (s32 - b) & (lsteps - 1);
        LoopNote *n = &g.trk[DPAD_CHORDS][s];
        if (n->idx < 0) continue;
        if (b < (int)n->len) {
            if (back_out) *back_out = b;
            return n;
        }
    }
    return NULL;
}

void arp_tick(int step_idx) {
    if (!g.arp_on) return;
    const ArpPattern *a = &ARPS[g.arp_mode];
    int exact_st = (a->rate == 4) ? step_idx : -1;
    int pos = ((step_idx % a->len) + a->len) % a->len;
    int p = (g.arp_mode == ARP_GROOVE) ? cart_active()->arp[step_idx & 7] : a->steps[pos];
    g.arp_step = pos + 1;
    if (p < 0) {
        rec_arp_step(g.dpad_mode, exact_st, -1, false, 0.0f, 0.0f, false);
        return;
    }

    float note_sec = 60.0f / g.bpm / (float)a->rate;
    bool user_held = (g.dpad_degree >= 0);
    int base_idx;
    if (user_held) base_idx = COMPASS_IDX[g.dpad_degree];
    else if (g.dpad_mode == DPAD_CHORDS) base_idx = chord_root_cart(g.cart_id, g.chord_slot);
    else base_idx = harmony_root();

    int idx = base_idx + p;
    bool on_beat = (a->rate == 3) ? ((step_idx % 3) == 0) : ((step_idx & 3) == 0);
    float vel = on_beat ? 1.0f : ((step_idx & 1) ? 0.76f : 0.88f);
    float gsec = note_sec * a->gate;

    if (g.dpad_mode == DPAD_BASS) {
        bool bslide = (pos % 3 == 2);
        rec_arp_step(DPAD_BASS, exact_st, idx, g.octave_up, gsec, vel, bslide);
        bass_note_on(idx, g.octave_up, bslide);
        g.pbass.env = vel;
        g.pbass_gate_timer = gsec;
    } else if (g.dpad_mode == DPAD_CHORDS) {
        rec_arp_step(DPAD_CHORDS, exact_st, idx, g.octave_up, gsec, vel, false);
        if (user_held) {
            chord_play(idx, g.octave_up);
        } else {
            stab_set_root(idx);
            if (g.octave_up) {
                for (int n = 0; n < 5; n++) g.stab.freq[n] *= 2.0f;
            }
            g.stab.env = 0.85f * vel;
            g.stab.fenv = on_beat ? 1.0f : 0.72f;
            g.stab.hold_t = 0.0f;
            g.stab.follow = false;
            g.stab.echo_amt = -1.0f;
            g.viz_chord = vel;
        }
        g.stab.gate = false;
        g.stab.gate_timer = gsec;
    } else {
        bool slide = (g.engine == SYNTH_ACID303) && (pos == 2 || pos == 5);
        float lgate = note_sec * (slide ? 1.08f : a->gate);
        rec_arp_step(DPAD_LEAD, exact_st, idx, g.octave_up, lgate, vel, slide);
        int vis_d = idx_to_degree(((idx % 7) + 7) % 7);
        lead_note_on(idx, vis_d >= 0 ? vis_d : 0, g.octave_up, slide);
        g.lead.vel = vel;
        g.harm.vel = vel;
        g.lead.gate_timer = lgate;
        g.harm.gate_timer = lgate;
        if (g.arp_mode == ARP_TRANCE && !on_beat) g.lead.fenv *= 0.62f;
        else if (!on_beat) g.lead.fenv *= 0.84f;
    }

    int led_deg = (p == 7 && (!user_held || g.dpad_degree == 0)) ? 4 : idx_to_degree(((idx % 7) + 7) % 7);
    if (led_deg >= 0) g.viz_notes[led_deg] = fmaxf(g.viz_notes[led_deg], vel);
    if (user_held) g.viz_notes[g.dpad_degree] = fmaxf(g.viz_notes[g.dpad_degree], 0.55f);
}

/* Patterns are 1, 2, 4, 8 or 16 bars long and repeat */
static inline char pat_at(const char *p, int st) {
    if (!p || !p[0]) return '.';
    int len = 16;
    while (len < 256 && p[len]) len <<= 1;
    return p[st & (len - 1)];
}

static inline bool pat_has_any(const char *p) {
    if (!p) return false;
    for (int i = 0; p[i]; i++) {
        if (p[i] != '.') return true;
    }
    return false;
}

void sequencer_step(int st) {
    const Cartridge *c = cart_active();
    int lsteps = active_loop_steps();
    int s = st & 15;
    int bar = st >> 4;
    int bar8 = bar & 7;
    int s32 = st & (lsteps - 1);
    float step_sec = 15.0f / g.bpm;

    if (!g.studio_mode && (s & 3) == 0) {
        bool click_on = (g.metronome == METRO_ON) ||
                        (g.metronome == METRO_SOLO && g.backing == BACKING_SOLO) ||
                        (g.metronome == METRO_REC && (g.loop_rec || g.loop_rec_arm));
        if (click_on) {
            g.metro_freq = (s == 0) ? 1320.0f : 880.0f;
            g.metro_env = (s == 0) ? 1.0f : 0.58f;
            g.metro_ph = 0.0f;
        }
    }

    /* Grow the in-progress take so the piano roll shows the hold while you play */
    rec_update_len();
    rec_pad_update();
    /* Close a released note on a step boundary — ignores 1-frame d-pad dropouts */
    if (g.rec_pend_close && g.dpad_degree < 0) rec_close();

    /* Pad hold sustain countdown */
    for (int i = 0; i < 2; i++) {
        if (g.pad_loop_left[i] > 0) {
            g.pad_loop_left[i]--;
            if (g.pad_loop_left[i] <= 0) {
                if (i == 0 && g.stab.follow) g.stab.gate = false;
                if (i == 1) g.boom.gate = false;
            }
        }
    }

    int prev_root = harmony_root();
    if (s == 0) {
        g.seq_chord_root = -99;
        /* When you stop playing live bass/chords (without a loop recorded), hand the part
         * back to the cartridge right at the start of the next coming bar. */
        bool pbass_live = g.pbass_gate || (g.arp_on && g.dpad_mode == DPAD_BASS);
        if (g.player_bass_active && !g.trk_has[DPAD_BASS] && !pbass_live
            && g.since_player_bass >= step_sec * 0.5f) {
            g.player_bass_active = false;
        }
        bool pchord_live = (g.stab.gate && !g.stab.follow) || (g.arp_on && g.dpad_mode == DPAD_CHORDS);
        if (g.player_root >= 0 && !g.trk_has[DPAD_CHORDS] &&
            !(g.trk_has[LOOPTRK_ARP] && g.arp_has_chords) && !pchord_live
            && g.since_player_chord >= step_sec * 0.5f) {
            g.player_root = -1;
        }
    }
    int cbar = (c->bars_per_chord < 0) ? (st >> 3) : (bar / (c->bars_per_chord > 1 ? c->bars_per_chord : 1));
    switch (c->song_form) {
    case SONG_FORM_AB:
    case SONG_FORM_AB_PUSH: g.chord_slot = cbar & 7; break;
    case SONG_FORM_LOOP_A:  g.chord_slot = cbar & 3; break;
    case SONG_FORM_LOOP_B:  g.chord_slot = 4 + (cbar & 3); break;
    case SONG_FORM_AUTO:
    default:                g.chord_slot = ((cbar >> 3) & 1) * 4 + (cbar & 3); break;
    }
    if (g.stab.gate && g.stab.follow && harmony_root() != prev_root) stab_set_root(harmony_root());
    bool band_chords = g.backing == BACKING_FULL && (g.studio_mode || g.player_root < 0);
    bool soft_kit = (c->kit_extra == KIT_EXTRA_NONE) && c->soft_hats && !c->break_drums;
    bool brk = (c->kit_extra == KIT_EXTRA_NONE) && c->break_drums;

    int bar4 = bar & 3;
    int bar16 = bar & 15;
    bool is_small_bar = false, is_big_bar = false, is_crash_bar = false;
    switch (c->fill_interval) {
    case FILL_INT_8_ONLY:
        is_big_bar = (bar8 == 7);
        is_crash_bar = (bar8 == 0 && bar > 0);
        break;
    case FILL_INT_4_ALL:
        is_big_bar = (bar4 == 3);
        is_crash_bar = (bar4 == 0 && bar > 0);
        break;
    case FILL_INT_16:
        is_small_bar = (bar16 == 7);
        is_big_bar = (bar16 == 15);
        is_crash_bar = (bar16 == 0 && bar > 0);
        break;
    case FILL_INT_4_8:
    default:
        is_small_bar = (bar8 == 3);
        is_big_bar = (bar8 == 7);
        is_crash_bar = (bar8 == 0 && bar > 0);
        break;
    }

    int eff_fill = c->fill_mode;
    if (eff_fill == FILL_AUTO) {
        eff_fill = (soft_kit || brk) ? FILL_OFF : FILL_CLUB_ROLL;
    } else if (eff_fill == FILL_RANDOM) {
        if ((is_small_bar || is_big_bar) && g.rand_fill_bar != bar) {
            static const int RPOOL[5] = {
                FILL_SUBTLE, FILL_CLUB_ROLL, FILL_BREAK_CHOP, FILL_DROPOUT, FILL_TOM_ROLL
            };
            int cur_idx = 0;
            for (int i = 0; i < 5; i++) {
                if (RPOOL[i] == g.rand_fill_pick) { cur_idx = i; break; }
            }
            int step_r = 1 + ((int)(frand01() * 4.0f) % 4);
            g.rand_fill_pick = RPOOL[(cur_idx + step_r) % 5];
            g.rand_fill_bar = bar;
        }
        eff_fill = (g.rand_fill_pick >= FILL_SUBTLE && g.rand_fill_pick <= FILL_TOM_ROLL)
                 ? g.rand_fill_pick : FILL_CLUB_ROLL;
    }

    bool small_fill = false, big_fill = false;
    if (eff_fill == FILL_SUBTLE) {
        small_fill = is_small_bar && s >= 15;
        big_fill   = is_big_bar   && s >= 13;
    } else if (eff_fill == FILL_DROPOUT) {
        small_fill = is_small_bar && s >= 14;
        big_fill   = is_big_bar   && s >= 10;
    } else if (eff_fill != FILL_OFF) {
        small_fill = is_small_bar && s >= 13;
        big_fill   = is_big_bar   && s >= 8;
    }

    bool section_b = bar8 >= 4;
    g.in_fill = (eff_fill != FILL_OFF) && ((is_small_bar && s >= 12) || big_fill);
    bool dropout_mute = (eff_fill == FILL_DROPOUT) && (small_fill || (big_fill && s < 15));

    if (g.breakdown) {
        if (band_chords && (s & 7) == 0) trigger_chord(g.chord_slot, 0.8f);
    } else if (g.backing != BACKING_SOLO) {
        if (s == 0 && is_crash_bar && eff_fill != FILL_OFF) {
            spawn_drum(DRUM_HAT, eff_fill == FILL_SUBTLE ? 0.62f : 0.80f, DF_CRASH);
        }

        if (eff_fill == FILL_DROPOUT && (small_fill || big_fill)) {
            /* Drop-out turnaround: tape-cut silence, then a crisp pickup snap on step 15 */
            if (big_fill && s == 15) {
                spawn_drum(DRUM_SNARE, 0.88f, 0);
                spawn_drum(DRUM_CLAP, 0.72f, 0);
            }
        } else if (eff_fill == FILL_BREAK_CHOP && (small_fill || big_fill)) {
            if (big_fill) {
                if (s == 8 || s == 11) spawn_drum(DRUM_KICK, 0.92f, 0);
                if (s == 9 || s == 13) spawn_drum(DRUM_SNARE, 0.40f, 0);
                else if (s == 10 || s == 12 || s == 14 || s == 15) {
                    DrumVoice *dv = spawn_drum(DRUM_SNARE, s >= 14 ? 0.92f : 0.84f, 0);
                    dv->pitch = (s >= 14) ? (1.10f + 0.08f * (float)(s - 14)) : 1.04f;
                }
                if (s == 10) spawn_drum(DRUM_HAT, 0.65f, DF_OPEN);
                else if (s == 8 || s == 12) spawn_drum(DRUM_HAT, 0.50f, 0);
            } else {
                if (s == 13) spawn_drum(DRUM_SNARE, 0.36f, 0);
                else if (s == 14) spawn_drum(DRUM_SNARE, 0.82f, 0);
                else if (s == 15) spawn_drum(DRUM_KICK, 0.82f, 0);
                play_char(DRUM_HAT, pat_at(c->hat, st));
            }
        } else if (eff_fill == FILL_TOM_ROLL && (small_fill || big_fill)) {
            play_char(DRUM_KICK, pat_at(c->kick, st));
            if (big_fill) {
                if (s != 11) {
                    DrumVoice *dv = spawn_drum(DRUM_SNARE, 0.55f + 0.40f * (float)(s - 8) / 7.0f, 0);
                    dv->pitch = 1.48f - 0.76f * (float)(s - 8) / 7.0f;
                }
                if (s >= 14) spawn_drum(DRUM_KICK, 0.82f, 0);
            } else {
                DrumVoice *dv = spawn_drum(DRUM_SNARE, 0.55f + 0.15f * (float)(s - 13), 0);
                dv->pitch = 1.32f - 0.22f * (float)(s - 13);
            }
        } else if (eff_fill == FILL_SUBTLE && (small_fill || big_fill)) {
            play_char(DRUM_KICK, pat_at(c->kick, st));
            if (big_fill) {
                if (s == 13) spawn_drum(DRUM_SNARE, 0.36f, 0);
                else if (s == 14) spawn_drum(DRUM_HAT, 0.58f, DF_OPEN);
                else if (s == 15) spawn_drum(DRUM_SNARE, 0.72f, 0);
            } else {
                spawn_drum(DRUM_SNARE, 0.40f, 0);
            }
            if (s != 14) play_char(DRUM_HAT, pat_at(c->hat, st));
            play_char(DRUM_CLAP, pat_at(c->clap, st));
        } else {
            /* FILL_CLUB_ROLL or FILL_OFF (normal pattern) */
            play_char(DRUM_KICK, pat_at(c->kick, st));
            if (big_fill) {
                spawn_drum(DRUM_SNARE, 0.35f + 0.65f * (float)(s - 8) / 7.0f, 0);
                if (s >= 14) spawn_drum(DRUM_KICK, 0.8f, 0);
            } else if (small_fill) {
                spawn_drum(DRUM_SNARE, 0.35f + 0.2f * (float)(s - 13), 0);
            } else {
                char sn = pat_at(c->snare, st);
                play_char(DRUM_SNARE, sn);
                float gprob = c->ghost_busy ? 0.28f : 0.08f;
                if (c->ghost_snares && (s & 1) && sn == '.' && frand01() < gprob) {
                    spawn_drum(DRUM_SNARE, c->ghost_busy ? 0.26f : 0.20f, 0);
                }
            }
            if (!big_fill) {
                char h = pat_at(c->hat, st);
                if (h == '.' && section_b && (s & 1) && !brk && eff_fill != FILL_OFF) h = 'g';
                play_char(DRUM_HAT, h);
            }
            play_char(DRUM_CLAP, pat_at(c->clap, st));
        }
    }

    /* The band steps aside for whatever you're playing or have looped (unless inside Cartridge Studio) */
    if (g.backing == BACKING_FULL && !g.breakdown) {
        if (band_chords) {
            char cc = pat_at(c->comp, st);
            /* In 1/2-BAR chord pace, mirror beat-1 chord hits onto beat 3 when step 8 is empty */
            if (cc == '.' && c->bars_per_chord < 0 && s == 8 && pat_at(c->comp, st - 8) == 'C') {
                cc = 'C';
            }
            if (cc != '.') {
                int c_root = chord_root_cart(g.cart_id, g.chord_slot);
                bool oct_up = false;
                if (cc >= '1' && cc <= '7') {
                    c_root = (int)(cc - '1');
                    g.seq_chord_root = c_root;
                } else {
                    g.seq_chord_root = -99;
                    if (cc == 'H' || cc == 'h') oct_up = true;
                }

                char ca = c->comp_art ? pat_at(c->comp_art, st) : '.';
                int artic = -1;
                if (ca == 'k' || ca == 'K' || cc == 'K' || cc == 'k') artic = CHORD_ART_CHOP;
                else if (ca == 'u' || ca == 'U' || cc == 'U' || cc == 'u') artic = CHORD_ART_STRUM_UP;
                else if (ca == 'd' || ca == 'D' || cc == 'D' || cc == 'd') artic = CHORD_ART_STRUM_DOWN;
                else if (ca == 'r' || ca == 'R') artic = CHORD_ART_ROLL;
                else if (ca == 's' || ca == 'S' || cc == 'S' || cc == 's') artic = CHORD_ART_SWELL;
                if (artic < 0) {
                    switch (c->chord_feel) {
                    case CHORD_FEEL_CHOP:       artic = CHORD_ART_CHOP; break;
                    case CHORD_FEEL_STRUM_UP:   artic = CHORD_ART_STRUM_UP; break;
                    case CHORD_FEEL_STRUM_DOWN: artic = CHORD_ART_STRUM_DOWN; break;
                    case CHORD_FEEL_STRUM_ALT:
                        artic = (g.chord_strum_flip & 1) ? CHORD_ART_STRUM_DOWN : CHORD_ART_STRUM_UP;
                        g.chord_strum_flip++;
                        break;
                    case CHORD_FEEL_ROLL:       artic = CHORD_ART_ROLL; break;
                    case CHORD_FEEL_SWELL:      artic = CHORD_ART_SWELL; break;
                    default:                    artic = CHORD_ART_STRAIGHT; break;
                    }
                }
                trigger_chord_step(c_root, oct_up, (s & 3) == 0 ? 0.96f : 0.86f, artic);
            }
            bool push_on = (c->song_form == SONG_FORM_AB_PUSH) ||
                           (c->song_form == SONG_FORM_AUTO && c->late_chord_hit);
            if ((section_b || g.chord_slot >= 4) && s == 14 && push_on && pat_has_any(c->comp)) {
                trigger_chord(g.chord_slot, 0.60f);
            }
        }
        char bn = pat_at(c->bass, st);
        if (bn != '.' && !band_bass_replaced() && !dropout_mute) {
            char bw = c->bass_wob ? pat_at(c->bass_wob, st) : '.';
            trigger_bass_ex(bn, bw);
        }
    }

    /* Drum kit: holding a pad repeats it in time (hat/snare on 16ths, kick/clap on 8ths) */
    if (g.pad_mode == PADMODE_DRUMKIT) {
        static const DrumId KIT[PAD_COUNT] = {DRUM_CLAP, DRUM_KICK, DRUM_HAT, DRUM_SNARE};
        for (int p = 0; p < PAD_COUNT; p++) {
            if (!g.pad_down[p] || g.pad_t[p] < 0.3f) continue;
            bool fast = KIT[p] == DRUM_HAT || KIT[p] == DRUM_SNARE;
            if (fast || (s & 1) == 0) {
                spawn_drum(KIT[p], (s & 3) == 0 ? 0.9f : 0.6f, 0);
                g.viz_pads[p] = 1.0f;
                record_loop_bit(KIT[p]);
            }
        }
    }
    if (g.pad_mode == PADMODE_FX && g.pad_down[PAD_BOOM] && g.pad_t[PAD_BOOM] > 0.25f && (s & 1) == 0) {
        g.laser_on = true;
        g.laser_t = 0.0f;
        g.viz_pads[PAD_BOOM] = 1.0f;
    }

    if (g.studio_mode) {
        if (ARPS[g.arp_mode].rate == 4) arp_tick(st);
        return;
    }

    uint8_t m = g.loop_drums[s32] & (uint8_t)~g.loop_skip[s32];
    g.loop_skip[s32] = 0;
    int live = live_track();
    int cback = 0;
    LoopNote *ccover = chord_cover_at(s32, &cback);
    bool bass_live = g.pbass_gate || (g.arp_on && g.dpad_mode == DPAD_BASS);
    bool chord_live = (live == DPAD_CHORDS) || (g.arp_on && g.dpad_mode == DPAD_CHORDS);
    bool chord_holding = ccover && !chord_live;

    if (!g.breakdown) {
        for (int d = 0; d < DRUM_COUNT; d++) {
            if (m & (1u << d)) spawn_drum((DrumId)d, 0.9f, 0);
        }
        if ((m & (1u << LOOP_BOOM_BIT)) && !g.pad_down[PAD_BOOM]) {
            uint8_t bl = g.loop_boom_len[s32];
            if (bl < 1) bl = 1;
            boom_trigger(0.9f, bl >= 2);
            g.pad_loop_left[1] = bl >= 2 ? bl : 0;
        }
    }
    /* A-pad stabs are their own lane — don't fire them on top of a held D-pad chord */
    if ((m & (1u << LOOP_STAB_BIT)) && !g.pad_down[PAD_STAB] && !chord_holding) {
        uint8_t sl = g.loop_stab_len[s32];
        if (sl < 1) sl = 1;
        stab_trigger(0.85f, sl >= 2);
        if (sl >= 2) {
            g.stab.hold_t = 0.2f;
            g.stab.env = 0.85f;
            g.stab.level = 0.85f;
            g.pad_loop_left[0] = sl;
        } else {
            g.pad_loop_left[0] = 0;
        }
    }

    /* Lead, Bass, and independent Arp tracks (Chords use covering sustain below) */
    for (int t = 0; t < LOOPTRK_COUNT; t++) {
        if (t == LOOPTRK_CHORDS) continue;
        LoopNote *n = &g.trk[t][s32];
        if (n->idx < 0) continue;
        if (n->skip) {
            n->skip = false;
            continue;
        }
        /* Live input pauses its matching loop track (live Lead plays over locked Lead unless overdubbing) */
        if (t == live && (t != LOOPTRK_LEAD || g.loop_rec)) continue;
        float dur = (n->is_arp && n->gate_pct > 0)
                  ? (step_sec * ((float)n->gate_pct * 0.01f))
                  : ((float)n->len * step_sec * 0.95f);
        float nvel = (n->vel_pct > 0) ? ((float)n->vel_pct * 0.01f) : 1.0f;
        float baked = n->echo > 0 ? (float)n->echo / 255.0f : 0.0f;
        int deg = idx_to_degree(((n->idx % 7) + 7) % 7);

        if (t == LOOPTRK_BASS || (t == LOOPTRK_ARP && n->dpad_src == DPAD_BASS)) {
            if (bass_live || g.breakdown) continue;
            if (t == LOOPTRK_ARP && g.trk[LOOPTRK_BASS][s32].idx >= 0) continue;
            bass_note_on(n->idx, n->oct, n->slide);
            g.pbass.env = nvel;
            g.pbass.echo_amt = baked;
            g.pbass_gate_timer = dur;
        } else if (t == LOOPTRK_ARP && n->dpad_src == DPAD_CHORDS) {
            if (chord_live || chord_holding) continue;
            stab_set_root(n->idx);
            g.player_root = n->idx;
            g.since_player_chord = 0.0f;
            if (n->oct) {
                for (int k = 0; k < 5; k++) g.stab.freq[k] *= 2.0f;
            }
            g.stab.env = 0.85f * nvel;
            g.stab.fenv = (s32 & 3) == 0 ? 1.0f : 0.72f;
            g.stab.hold_t = 0.0f;
            g.stab.follow = false;
            g.stab.gate = false;
            g.stab.gate_timer = dur;
            g.stab.echo_amt = baked;
            g.viz_chord = nvel;
        } else {
            SynthVoice *sv = (t == LOOPTRK_ARP) ? &g.seq_arp : &g.seq;
            if (sv->engine != n->engine) memset(sv, 0, sizeof(*sv));
            sv->engine = n->engine;
            sv->arp_style = n->is_arp;
            synth_note_on(sv, n->idx, deg, n->oct, n->slide);
            sv->vel = nvel;
            if (n->is_arp && (s32 & 3) != 0) sv->fenv *= 0.82f;
            sv->echo_amt = (n->is_arp && baked < 0.01f) ? 0.14f : baked;
            sv->gate_timer = dur;
        }
        if (deg >= 0) g.viz_notes[deg] = fmaxf(g.viz_notes[deg], 0.7f);
    }

    /* Chord track: every step covered by a recorded hold keeps the gate up (like a held finger) */
    if (chord_holding) {
        float baked = ccover->echo > 0 ? (float)ccover->echo / 255.0f : 0.0f;
        if (cback == 0 && ccover->skip) {
            ccover->skip = false;
        } else if (cback == 0) {
            chord_play(ccover->idx, ccover->oct);
            g.stab.echo_amt = baked;
            g.stab.follow = false;
            if (ccover->is_arp && ccover->gate_pct > 0) {
                g.stab.gate = false;
                g.stab.gate_timer = step_sec * ((float)ccover->gate_pct * 0.01f);
                g.stab.env = 0.85f * ((ccover->vel_pct > 0) ? ((float)ccover->vel_pct * 0.01f) : 1.0f);
            } else {
                g.stab.gate = true;
                g.stab.gate_timer = 0.0f;
            }
            if (ccover->len >= 2) {
                g.stab.hold_t = 0.2f;
                g.stab.env = 0.85f;
                g.stab.level = 0.85f;
                g.stab.fenv = 0.55f;
            }
            int deg = idx_to_degree(ccover->idx);
            if (deg >= 0) g.viz_notes[deg] = fmaxf(g.viz_notes[deg], 0.7f);
        } else {
            g.stab.gate = true;
            g.stab.follow = false;
            g.stab.gate_timer = 0.0f;
            g.stab.echo_amt = baked;
            if (g.stab.hold_t < 0.2f) g.stab.hold_t = 0.2f;
            if (g.stab.env < 0.45f) g.stab.env = 0.6f;
            if (g.stab.level < 0.45f) g.stab.level = 0.6f;
            g.player_root = ccover->idx;
            g.since_player_chord = 0.0f;
        }
    } else if (!chord_live && g.trk_has[DPAD_CHORDS] && g.stab.gate && !g.stab.follow) {
        /* Left the held region — release like lifting your finger */
        g.stab.gate = false;
    }

    if (ARPS[g.arp_mode].rate == 4) arp_tick(st);
}

int quantize_loop_step(bool *future) {
    int lsteps = active_loop_steps();
    double q = g.beats * 4.0;
    int nearest = (int)floor(q + 0.5);
    *future = nearest > (int)floor(q);
    return nearest & (lsteps - 1);
}

/* Post-build / post-roll / post-breakdown drop landing character */
void drop_impact(void) {
    const Cartridge *c = cart_active();
    bool soft_kit = (c->kit_extra == KIT_EXTRA_NONE) && c->soft_hats && !c->break_drums;
    bool pad_bed = c->pulse_beats > 0.0f;

    int style = c->drop_style;
    if (style == IMPACT_RANDOM) {
        static const int POOL[5] = {
            IMPACT_CLUB_SMASH, IMPACT_808_BLOOM, IMPACT_SUB_DIVE, IMPACT_DUB_SIREN, IMPACT_LASER_RAVE
        };
        int pick = POOL[(int)(frand01() * 5.0f) % 5];
        if (pick == g.last_rand_impact) {
            pick = POOL[((int)(frand01() * 4.0f) + 1) % 5];
            if (pick == g.last_rand_impact) pick = IMPACT_CLUB_SMASH;
        }
        g.last_rand_impact = pick;
        style = pick;
    } else if (style == IMPACT_AUTO) {
        style = (soft_kit || c->soft_drop) ? IMPACT_808_BLOOM : IMPACT_CLUB_SMASH;
    }

    switch (style) {
    case IMPACT_DRY_CUT:
        /* Pure tight cut back to the groove without extra boom/cymbal wash */
        g.sidechain = 0.35f;
        break;
    case IMPACT_SUB_DIVE:
        /* Deep seismic 808 + sub-kick dive, zero bright crash or clap */
        boom_trigger(1.0f, false);
        spawn_drum(DRUM_KICK, 1.15f, DF_BOOM | DF_DROP);
        g.sidechain = 0.95f;
        break;
    case IMPACT_DUB_SIREN:
        /* Dub siren splash into ping-pong delay + punchy kick + dub chord hit */
        spawn_drum(DRUM_KICK, 1.1f, DF_BOOM | DF_DROP);
        spawn_drum(DRUM_HAT, 0.65f, DF_OPEN);
        g.siren_env = 0.95f;
        g.siren_lfo = 0.0f;
        if (g.backing == BACKING_FULL && !pad_bed) trigger_chord(g.chord_slot, 0.95f);
        g.sidechain = 0.80f;
        break;
    case IMPACT_LASER_RAVE:
        /* Rave laser zap + chord stab + hard smash kick & crash */
        spawn_drum(DRUM_KICK, 1.2f, DF_BOOM | DF_DROP);
        spawn_drum(DRUM_HAT, 0.85f, DF_CRASH);
        spawn_drum(DRUM_SNARE, 0.95f, 0);
        g.laser_on = true;
        g.laser_t = 0.0f;
        if (!pad_bed) stab_trigger(0.85f, false);
        g.sidechain = 0.95f;
        break;
    case IMPACT_808_BLOOM:
        boom_trigger(soft_kit ? 0.65f : 0.85f, false);
        spawn_drum(DRUM_KICK, soft_kit ? 0.95f : 1.1f, DF_DROP);
        spawn_drum(DRUM_HAT, soft_kit ? 0.55f : 0.70f, soft_kit ? DF_OPEN : DF_CRASH);
        if (!soft_kit) spawn_drum(DRUM_CLAP, 0.55f, 0);
        if (g.backing == BACKING_FULL) trigger_chord(g.chord_slot, soft_kit ? 0.85f : 1.0f);
        if (!pad_bed) stab_trigger(0.8f, false);
        g.sidechain = soft_kit ? 0.50f : 0.72f;
        break;
    case IMPACT_CLUB_SMASH:
    default:
        spawn_drum(DRUM_KICK, 1.2f, DF_BOOM | DF_DROP);
        spawn_drum(DRUM_HAT, 0.9f, DF_CRASH);
        spawn_drum(DRUM_CLAP, 0.8f, 0);
        g.sidechain = 1.0f;
        break;
    }
}


void finish_drop(void) {
    g.drop_pending = false;
    g.hold_stutter = g.hold_roll = g.hold_break = false;
    g.stutter_on = g.build_held;
    g.riser_t = 0.0f;
    g.riser_amt = 0.0f;
    /* snap the riser HP shut — after a long build it was still wide open and ate the boom */
    g.smooth_riser = 0.0f;
    g.rolling = false;
    g.roll_amt = 0.0f;
    g.roll_div = 0;
    g.breakdown = false;
    g.viz_drop_flash = 1.0f;
    g.drop_punch_event = true;
    drop_impact();
}

/* Drops land on the next bar line. Letting go a little late still lands now. */
void schedule_drop(int src) {
    if (!g.playing) return;
    double phase = fmod(g.beats, 4.0);
    if (phase < 0.3 && !g.drop_pending) {
        finish_drop();
        return;
    }
    if (!g.drop_pending) {
        g.drop_pending = true;
        g.drop_at = (floor(g.beats / 4.0) + 1.0) * 4.0;
    }
    if (src & DROP_BUILD) g.hold_stutter = true;
    if (src & DROP_ROLL) g.hold_roll = true;
    if (src & DROP_BREAK) g.hold_break = true;
}

void cancel_drop(void) {
    g.drop_pending = false;
    g.hold_stutter = g.hold_roll = g.hold_break = false;
    g.stutter_on = g.build_held;
    if (!g.build_held) {
        g.riser_t = 0.0f;
        g.riser_amt = 0.0f;
        g.smooth_riser = 0.0f;
    }
    if (!(g.pad_mode == PADMODE_PERFORM && g.pad_down[PAD_ROLL])) {
        g.rolling = false;
        g.roll_amt = 0.0f;
        g.roll_div = 0;
    }
}
