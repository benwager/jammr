/* Four-bar looper: overdub bookkeeping, undo, and clearing a part. */
#include "audio_internal.h"

static void push_undo_snapshot(void) {
    if (g.undo_n >= UNDO_MAX) {
        memmove(&g.undo[0], &g.undo[1], sizeof(g.undo[0]) * (UNDO_MAX - 1));
        g.undo_n = UNDO_MAX - 1;
    }
    struct LoopSnap *s = &g.undo[g.undo_n++];
    s->loop_steps = active_loop_steps();
    memcpy(s->drums, g.loop_drums, sizeof(s->drums));
    memcpy(s->stab_len, g.loop_stab_len, sizeof(s->stab_len));
    memcpy(s->boom_len, g.loop_boom_len, sizeof(s->boom_len));
    memcpy(s->trk, g.trk, sizeof(s->trk));
    memcpy(s->trk_has, g.trk_has, sizeof(s->trk_has));
    s->arp_has_bass = g.arp_has_bass;
    s->arp_has_chords = g.arp_has_chords;
    memcpy(s->hist, g.rec_hist, sizeof(s->hist));
    s->hist_n = g.rec_hist_n;
}

void go_live_rec(void) {
    push_undo_snapshot();
    g.loop_rec_arm = false;
    g.loop_rec = true;
}

void audio_set_loop_rec(bool rec) {
    lock_audio();
    if (!rec) {
        rec_close();
        rec_pad_close();
        g.loop_rec_arm = false;
    }
    g.loop_rec = rec;
    unlock_audio();
}

void audio_arm_loop_rec(void) {
    lock_audio();
    if (g.loop_rec) {
        unlock_audio();
        return;
    }
    go_live_rec();
    unlock_audio();
}

bool audio_arm_loop_rec_bar(void) {
    lock_audio();
    if (g.loop_rec) {
        unlock_audio();
        return false;
    }
    double phase = fmod(g.beats, 4.0);
    if (!g.playing || phase < 0.14) {
        go_live_rec();
        unlock_audio();
        return false;
    }
    g.loop_rec_arm = true;
    g.rec_arm_at = (floor(g.beats / 4.0) + 1.0) * 4.0;
    unlock_audio();
    return true;
}

void audio_cancel_loop_rec_arm(void) {
    lock_audio();
    g.loop_rec_arm = false;
    unlock_audio();
}

void audio_set_loop_bars(int bars) {
    if (bars != 2 && bars != 4 && bars != 8) bars = 4;
    int new_steps = bars * 16;
    lock_audio();
    int old_steps = active_loop_steps();
    if (new_steps == old_steps) {
        g.loop_steps = new_steps;
        unlock_audio();
        return;
    }
    bool has_any = false;
    for (int t = 0; t < LOOPTRK_COUNT; t++) if (g.trk_has[t]) has_any = true;
    for (int i = 0; i < old_steps && !has_any; i++) {
        if (g.loop_drums[i]) has_any = true;
    }
    if (has_any) {
        push_undo_snapshot();
        if (new_steps > old_steps) {
            for (int dst = old_steps; dst < new_steps; dst++) {
                int src = dst % old_steps;
                g.loop_drums[dst] = g.loop_drums[src];
                g.loop_skip[dst] = 0;
                g.loop_stab_len[dst] = g.loop_stab_len[src];
                g.loop_boom_len[dst] = g.loop_boom_len[src];
                for (int t = 0; t < LOOPTRK_COUNT; t++) {
                    g.trk[t][dst] = g.trk[t][src];
                    g.trk[t][dst].skip = false;
                }
            }
        }
    } else if (new_steps > old_steps) {
        for (int dst = old_steps; dst < new_steps; dst++) {
            g.loop_drums[dst] = 0;
            g.loop_skip[dst] = 0;
            g.loop_stab_len[dst] = 0;
            g.loop_boom_len[dst] = 0;
            for (int t = 0; t < LOOPTRK_COUNT; t++) {
                g.trk[t][dst].idx = -1;
                g.trk[t][dst].skip = false;
            }
        }
    }
    g.loop_steps = new_steps;
    unlock_audio();
}

int audio_loop_bars(void) {
    lock_audio();
    int bars = active_loop_steps() / 16;
    unlock_audio();
    return bars;
}

bool audio_undo_loop(void) {
    lock_audio();
    if (g.undo_n <= 0) {
        unlock_audio();
        return false;
    }
    struct LoopSnap *s = &g.undo[--g.undo_n];
    if (s->loop_steps == 32 || s->loop_steps == 64 || s->loop_steps == 128) {
        g.loop_steps = s->loop_steps;
        if (g.app) g.app->loop_bars = s->loop_steps / 16;
    }
    memcpy(g.loop_drums, s->drums, sizeof(g.loop_drums));
    memcpy(g.loop_stab_len, s->stab_len, sizeof(g.loop_stab_len));
    memcpy(g.loop_boom_len, s->boom_len, sizeof(g.loop_boom_len));
    memcpy(g.trk, s->trk, sizeof(g.trk));
    memcpy(g.trk_has, s->trk_has, sizeof(g.trk_has));
    g.arp_has_bass = s->arp_has_bass;
    g.arp_has_chords = s->arp_has_chords;
    memcpy(g.rec_hist, s->hist, sizeof(g.rec_hist));
    g.rec_hist_n = s->hist_n;
    memset(g.loop_skip, 0, sizeof(g.loop_skip));
    rec_close();
    rec_pad_close();
    if (!g.trk_has[LOOPTRK_LEAD]) g.seq.gate_timer = 0.0f;
    if (!g.trk_has[LOOPTRK_ARP]) g.seq_arp.gate_timer = 0.0f;
    if (!g.trk_has[LOOPTRK_BASS] && !(g.trk_has[LOOPTRK_ARP] && g.arp_has_bass) &&
        !g.pbass_gate && !(g.arp_on && g.dpad_mode == DPAD_BASS)) {
        g.player_bass_active = false;
        g.pbass_gate_timer = 0.0f;
    }
    if (!g.trk_has[LOOPTRK_CHORDS] && !(g.trk_has[LOOPTRK_ARP] && g.arp_has_chords) &&
        !(g.stab.gate && !g.stab.follow) && !(g.arp_on && g.dpad_mode == DPAD_CHORDS)) {
        g.player_root = -1;
        if (!g.stab.follow && !(g.dpad_mode == DPAD_CHORDS && g.dpad_degree >= 0)) {
            g.stab.gate = false;
            g.stab.gate_timer = 0.0f;
        }
    }
    unlock_audio();
    return true;
}

static void clear_track(int t) {
    for (int s = 0; s < LOOP_STEPS_MAX; s++) {
        g.trk[t][s].idx = -1;
        g.trk[t][s].skip = false;
    }
    g.trk_has[t] = false;
    if (g.rec_track == t) g.rec_track = -1;
    if (t == LOOPTRK_LEAD) g.seq.gate_timer = 0.0f;
    if (t == LOOPTRK_ARP) {
        g.seq_arp.gate_timer = 0.0f;
        g.arp_has_bass = false;
        g.arp_has_chords = false;
    }
    if ((t == LOOPTRK_BASS || t == LOOPTRK_ARP) && !g.trk_has[LOOPTRK_BASS] &&
        !(g.trk_has[LOOPTRK_ARP] && g.arp_has_bass) &&
        !g.pbass_gate && !(g.arp_on && g.dpad_mode == DPAD_BASS)) {
        g.player_bass_active = false;
        g.pbass_gate_timer = 0.0f;
    }
    if ((t == LOOPTRK_CHORDS || t == LOOPTRK_ARP) && !g.trk_has[LOOPTRK_CHORDS] &&
        !(g.trk_has[LOOPTRK_ARP] && g.arp_has_chords) &&
        !(g.arp_on && g.dpad_mode == DPAD_CHORDS)) {
        if (!(g.dpad_mode == DPAD_CHORDS && g.dpad_degree >= 0)) {
            g.player_root = -1;
            if (!g.stab.follow) {
                g.stab.gate = false;
                g.stab.gate_timer = 0.0f;
            }
        }
    }
}

static bool part_has_data(LoopPart part) {
    if (part == LOOPPART_LEAD) return g.trk_has[LOOPTRK_LEAD];
    if (part == LOOPPART_ARP) return g.trk_has[LOOPTRK_ARP];
    if (part == LOOPPART_BASS) return g.trk_has[LOOPTRK_BASS];
    if (part == LOOPPART_CHORDS) return g.trk_has[LOOPTRK_CHORDS];
    int bit = loop_part_bit(part);
    if (bit < 0) return false;
    int lsteps = active_loop_steps();
    for (int i = 0; i < lsteps; i++) {
        if (g.loop_drums[i] & (1u << bit)) return true;
    }
    return false;
}

LoopPart loop_part_for_bit(int bit) {
    switch (bit) {
    case DRUM_KICK:     return LOOPPART_KICK;
    case DRUM_SNARE:    return LOOPPART_SNARE;
    case DRUM_HAT:      return LOOPPART_HAT;
    case DRUM_CLAP:     return LOOPPART_CLAP;
    case LOOP_STAB_BIT: return LOOPPART_STAB;
    case LOOP_BOOM_BIT: return LOOPPART_BOOM;
    default:            return LOOPPART_ALL;
    }
}

static void clear_hit_bit(int bit) {
    uint8_t mask = (uint8_t)~(1u << bit);
    for (int i = 0; i < LOOP_STEPS_MAX; i++) {
        g.loop_drums[i] &= mask;
        g.loop_skip[i] &= mask;
    }
    if (bit == LOOP_STAB_BIT) {
        memset(g.loop_stab_len, 0, sizeof(g.loop_stab_len));
        if (g.rec_pad == 0) g.rec_pad = -1;
        g.pad_loop_left[0] = 0;
        if (!g.pad_down[PAD_STAB]) g.stab.gate = false;
    } else if (bit == LOOP_BOOM_BIT) {
        memset(g.loop_boom_len, 0, sizeof(g.loop_boom_len));
        if (g.rec_pad == 1) g.rec_pad = -1;
        g.pad_loop_left[1] = 0;
        if (!g.pad_down[PAD_BOOM]) g.boom.gate = false;
    }
}

void note_loop_part(LoopPart part) {
    if (part == LOOPPART_ALL || part == LOOPPART_COUNT) return;
    if (g.rec_hist_n > 0 && g.rec_hist[g.rec_hist_n - 1] == part) return;
    if (g.rec_hist_n < (int)(sizeof(g.rec_hist) / sizeof(g.rec_hist[0]))) {
        g.rec_hist[g.rec_hist_n++] = part;
    } else {
        memmove(g.rec_hist, g.rec_hist + 1, sizeof(g.rec_hist) - sizeof(g.rec_hist[0]));
        g.rec_hist[g.rec_hist_n - 1] = part;
    }
}

static void purge_rec_hist(LoopPart part) {
    if (part == LOOPPART_ALL) {
        g.rec_hist_n = 0;
        return;
    }
    int w = 0;
    for (int i = 0; i < g.rec_hist_n; i++) {
        if (g.rec_hist[i] != part) g.rec_hist[w++] = g.rec_hist[i];
    }
    g.rec_hist_n = w;
}

LoopPart peek_last_loop_part(void) {
    for (int i = g.rec_hist_n - 1; i >= 0; i--) {
        if (part_has_data(g.rec_hist[i])) return g.rec_hist[i];
    }
    /* Fallback if hist was lost but data remains */
    static const LoopPart ORDER[] = {
        LOOPPART_CHORDS, LOOPPART_BASS, LOOPPART_ARP, LOOPPART_LEAD,
        LOOPPART_BOOM, LOOPPART_STAB, LOOPPART_CLAP, LOOPPART_HAT, LOOPPART_SNARE, LOOPPART_KICK
    };
    for (int i = 0; i < (int)(sizeof(ORDER) / sizeof(ORDER[0])); i++) {
        if (part_has_data(ORDER[i])) return ORDER[i];
    }
    return LOOPPART_ALL;
}

void audio_clear_loop_part(LoopPart part) {
    lock_audio();
    if (part != LOOPPART_ALL && !part_has_data(part)) {
        unlock_audio();
        return;
    }
    push_undo_snapshot();
    if (part == LOOPPART_ALL) {
        memset(g.loop_drums, 0, sizeof(g.loop_drums));
        memset(g.loop_skip, 0, sizeof(g.loop_skip));
        memset(g.loop_stab_len, 0, sizeof(g.loop_stab_len));
        memset(g.loop_boom_len, 0, sizeof(g.loop_boom_len));
        g.rec_pad = -1;
        g.pad_loop_left[0] = g.pad_loop_left[1] = 0;
        clear_track(LOOPTRK_LEAD);
        clear_track(LOOPTRK_ARP);
        clear_track(LOOPTRK_BASS);
        clear_track(LOOPTRK_CHORDS);
    } else if (part == LOOPPART_LEAD) {
        clear_track(LOOPTRK_LEAD);
    } else if (part == LOOPPART_ARP) {
        clear_track(LOOPTRK_ARP);
    } else if (part == LOOPPART_BASS) {
        clear_track(LOOPTRK_BASS);
    } else if (part == LOOPPART_CHORDS) {
        clear_track(LOOPTRK_CHORDS);
    } else {
        int bit = loop_part_bit(part);
        if (bit >= 0) clear_hit_bit(bit);
    }
    purge_rec_hist(part);
    unlock_audio();
}

void audio_clear_loop(void) {
    audio_clear_loop_part(LOOPPART_ALL);
}
