#ifndef JAMMR_AUDIO_ENGINE_H
#define JAMMR_AUDIO_ENGINE_H

/* Cartridge tables, voices, and the shared Engine singleton. */

#include "audio.h"
#include "audio_dsp.h"

#include <SDL.h>
#include <stddef.h>
#include <stdint.h>

/* Bass voice character */
enum {
    BASS_CLASSIC = 0,
    BASS_SUB,
    BASS_WOBBLE,
    BASS_REESE,
    BASS_SQUARE,
    BASS_FM,
    BASS_SLAP,
    BASS_GROWLER,
    BASS_PICKED,
    BASS_STYLE_COUNT
};
/* D-pad chord colour (L2 tap while in chords mode) */
enum {
    CHORD_STAB = 0,
    CHORD_WARM,
    CHORD_GLASS,
    CHORD_DEEP,
    CHORD_BRASS,
    CHORD_ORGAN,
    CHORD_STYLE_COUNT
};
/* Band chord comping articulations (per-step or cartridge default) */
enum {
    CHORD_ART_STRAIGHT = 0,
    CHORD_ART_CHOP,
    CHORD_ART_STRUM_UP,
    CHORD_ART_STRUM_DOWN,
    CHORD_ART_SWELL,
    CHORD_ART_ROLL,
    CHORD_ART_COUNT
};
enum {
    CHORD_FEEL_STRAIGHT = 0,
    CHORD_FEEL_CHOP,
    CHORD_FEEL_STRUM_UP,
    CHORD_FEEL_STRUM_ALT,
    CHORD_FEEL_SWELL,
    CHORD_FEEL_STRUM_DOWN,
    CHORD_FEEL_ROLL,
    CHORD_FEEL_COUNT
};
/* Non-ambient band chord timbre (0 = use rhodes flag: saw vs rhodes) */
enum {
    CHORD_TIMBRE_DEFAULT = 0,
    CHORD_TIMBRE_ORGAN,
    CHORD_TIMBRE_STRINGS,
    CHORD_TIMBRE_WURLI,
    CHORD_TIMBRE_CLAV,
    CHORD_TIMBRE_COUNT
};
/* Extra drum kit characters beyond club / break / brushed */
enum {
    KIT_EXTRA_NONE = 0,
    KIT_EXTRA_808,
    KIT_EXTRA_CRUNCH,
    KIT_EXTRA_LINN,
    KIT_EXTRA_INDUS,
    KIT_EXTRA_ACOUSTIC,
    KIT_EXTRA_COUNT
};
/* Post-build / post-roll / post-breakdown drop landing character */
enum {
    IMPACT_AUTO = 0,
    IMPACT_CLUB_SMASH,
    IMPACT_808_BLOOM,
    IMPACT_SUB_DIVE,
    IMPACT_DUB_SIREN,
    IMPACT_LASER_RAVE,
    IMPACT_DRY_CUT,
    IMPACT_RANDOM,
    IMPACT_COUNT
};
/* Cartridge progression form */
enum {
    SONG_FORM_AUTO = 0,
    SONG_FORM_AB,
    SONG_FORM_AB_PUSH,
    SONG_FORM_LOOP_A,
    SONG_FORM_LOOP_B,
    SONG_FORM_COUNT
};
/* Drum turnaround fill style & phrase interval */
enum {
    FILL_AUTO = 0,
    FILL_OFF,
    FILL_SUBTLE,
    FILL_CLUB_ROLL,
    FILL_BREAK_CHOP,
    FILL_DROPOUT,
    FILL_TOM_ROLL,
    FILL_RANDOM,
    FILL_MODE_COUNT
};
enum {
    FILL_INT_4_8 = 0,
    FILL_INT_8_ONLY,
    FILL_INT_4_ALL,
    FILL_INT_16,
    FILL_INT_COUNT
};

/* Shared scalar parameter groups across Cartridge (ROM/runtime view) and UserCart (on-disk v6). */
#define CART_HEAD_SCALARS(X) \
    X(float, bpm) \
    X(float, swing) \
    X(SynthEngine, synth) \
    X(ScaleId, scale_id)

#define CART_TONE_SCALARS(X) \
    X(float, chord_decay) \
    X(float, chord_bright) \
    X(bool, rhodes) \
    X(float, bass_decay) \
    X(float, bass_res) \
    X(float, bass_env) \
    X(float, bass_glide) \
    X(float, pulse_beats) \
    X(float, pulse_depth) \
    X(int, bars_per_chord) \
    X(float, space) \
    X(int, bass_style) \
    X(float, wobble_rate) \
    X(bool, break_drums) \
    X(bool, short_soft_snare) \
    X(bool, ghost_snares) \
    X(bool, late_chord_hit) \
    X(bool, soft_drop) \
    X(bool, vinyl) \
    X(bool, soft_hats) \
    X(float, vinyl_dust) \
    X(float, vinyl_hiss) \
    X(float, vinyl_rate) \
    X(float, bass_fenv_pb) \
    X(float, bass_fenv_band) \
    X(float, bed_thick) \
    X(float, bed_detune) \
    X(float, kick_life) \
    X(float, snare_life) \
    X(float, hat_closed_life) \
    X(float, kick_duck) \
    X(float, kick_fsub) \
    X(float, snare_cut) \
    X(float, hat_soft_gain)

#define CART_MIX_SCALARS(X) \
    X(float, mix_drums) \
    X(float, mix_bass) \
    X(float, mix_chords) \
    X(float, mix_lead) \
    X(uint8_t, chord_feel) \
    X(uint8_t, fill_mode) \
    X(uint8_t, fill_interval) \
    X(uint8_t, drop_style) \
    X(uint8_t, song_form) \
    X(uint8_t, kit_extra) \
    X(uint8_t, chord_timbre) \
    X(uint8_t, ghost_busy) \
    X(float, echo_send) \
    X(float, master_drive)

#define CART_DECL_FIELD(type, name) type name;

typedef struct {
    const char *name;
    const char *code;
    CART_HEAD_SCALARS(CART_DECL_FIELD)
    int prog[2][4];       /* chord roots as scale indices, A and B sections */
    /* Patterns are 1, 2, 4, 8 or 16 bars of 16 steps and repeat. Drums: X loud, x normal, h soft, g ghost */
    const char *kick;
    const char *snare;
    const char *hat;      /* also o = open */
    const char *clap;
    const char *bass;     /* r root, o octave, f fifth, b seventh, d root an octave down; upper = accent */
    const char *comp;     /* C = chord hit */
    int arp[8];           /* scale-step offsets, -1 = rest */
    CART_TONE_SCALARS(CART_DECL_FIELD)
    const char *bass_wob; /* optional per-step wobble speed ('1','2','3','4','6','h'=hold, '.'=auto) */
    const char *comp_art; /* optional per-step chord articulation ('k'=chop,'u'=up,'d'=down,'s'=swell,'.'=auto) */
    CART_MIX_SCALARS(CART_DECL_FIELD)
} Cartridge;

/* The lead sits under the band rather than on top of it */
#define LEAD_LEVEL 0.6f


/* Arp patterns as scale-step offsets from the held note; 7 = octave.
 * rate is notes per beat (4 = swung 16ths, 3 = 8th-note triplets). */
typedef struct {
    const char *name;
    int rate;
    int len;
    int steps[8];
    float gate;
} ArpPattern;

/* =========================================================================
 * Voices
 * ========================================================================= */

enum { DF_OPEN = 1, DF_CRASH = 2, DF_BOOM = 4, DF_DROP = 8 };

#define MAX_DRUM_VOICES 20
typedef struct {
    bool active;
    DrumId id;
    int flags;
    float vel, age, life, pitch;
    float choke;          /* > 0: cut short by a newer kick, fading out fast */
    float ph1, ph2;
    float cym[6];
    SvfState svf;
} DrumVoice;

typedef struct {
    bool active;
    bool attacking;
    bool arp_style;   /* snappy arp envelope/pitch rules (live arp or looped arp playback) */
    float gate_timer;
    float min_hold;
    int degree;
    int midi;
    float freq, target;
    float pitch_env;
    float env, fenv, ienv;
    float vel;
    float ph[7];
    float sub_ph, mod_ph, lfo_ph, pwm_ph;
    float cfreq[4], cph[4];
    float f1, f2, tf1, tf2;
    SvfState fl, fr, fa, fb, fc;
    SynthEngine engine;
    float echo_amt;   /* < 0 = live (follow R2); >= 0 = baked send for looped notes */
} SynthVoice;

typedef struct {
    float freq[4];
    float ph[4];
    float env;
    float fenv;
    float v_env[4];
    float v_lvl[4];
    float v_delay[4];
    float decay_mul;
    float bright_boost;
    float att_rate;
    SvfState l, r;
} ChordSynth;

/* A pad: big detuned chord stab that turns into a held pad */
typedef struct {
    float freq[5];
    float ph[5][2];
    float env, level, fenv, hold_t;
    bool gate;
    bool follow;   /* re-voice with the band's chord changes (A pad) */
    float gate_timer;  /* looped chords hold for their recorded length */
    float echo_amt;    /* < 0 = live player chords (follow R2); 0 = dry A-pad; > 0 = loop bake */
    SvfState l, r;
} StabSynth;

/* B pad: 808 sub tuned to the chord root */
typedef struct {
    bool active, gate;
    float ph, freq, env, age;
} BoomVoice;

typedef struct {
    float ph, ph2, wob_ph;
    float freq, target;
    float env, fenv;
    float wob_override; /* < 0 = cart default; 0 = hold (no LFO); > 0 = wobbles/beat */
    bool accent;
    float echo_amt;   /* < 0 = live (follow R2); >= 0 = baked send for looped bass */
    SvfState svf;
} BassSynth;

/* One looped note: scale index (-1 = empty), length in 16th steps, synth/mode it was played on */
typedef struct {
    int8_t idx;
    uint8_t len;
    bool oct;
    bool skip;       /* recorded just ahead of the playhead this pass: don't double it */
    bool is_arp;     /* recorded from arpeggiator: preserve snappy arp gate & articulation */
    bool slide;      /* 303 slide step in recorded arp */
    uint8_t dpad_src;/* DpadMode active when recorded (for ARP lane bass/chord/lead playback) */
    uint8_t gate_pct;/* arp gate percent (e.g. 55 = 0.55 step), 0 = normal held len */
    uint8_t vel_pct; /* velocity percent (100 = 1.0), 0 = 100% */
    SynthEngine engine;
    uint8_t echo;    /* 0 = dry; 1..255 = delay send baked in when R2 was open at record */
} LoopNote;

#define BED_VOICES 6
#define BED_LEVEL 0.095f
#define UNDO_MAX 8
#define DELAY_MAX 65536
#define STUT_MAX 32768
#define TAPE_MAX (1 << 18)
#define COMB_1 1557
#define COMB_2 1617
#define COMB_3 1491
#define COMB_4 1422
#define AP_1 225
#define AP_2 556

typedef struct {
    SDL_AudioDeviceID dev;
    AppState *app;

    bool playing;
    bool seq_paused;      /* freezes sequencer clock in Studio while keeping voices live */
    bool studio_mode;     /* isolates Cartridge playback from Play Mode looper/chord overrides */
    int solo_stem;        /* 0=off, 1=chords, 2=bass, 3=drums, 4=lead */
    int chord_strum_flip; /* toggles up/down for CHORD_FEEL_STRUM_ALT */
    int seq_chord_root;   /* <= -50 = use bar progression; else per-step scale degree override */
    int rand_fill_bar;    /* bar index where rand_fill_pick was rolled */
    int rand_fill_pick;   /* latched FILL_* style for the current turnaround bar */
    int last_rand_impact; /* avoids repeating the same IMPACT_RANDOM drop twice */
    int crunch_cnt;       /* sample-and-hold counter for KIT_EXTRA_CRUNCH */
    float crunch_l, crunch_r;
    CartId cart_id;
    SynthEngine engine;
    MusicKey key;
    BackingMode backing;
    float bpm, swing;
    float master_vol;
    MetronomeMode metronome;
    float metro_env, metro_ph, metro_freq;

    int dpad_degree;
    bool octave_up, arp_on, stutter_on, filter_open, tape_stop;
    int arp_step;
    ArpMode arp_mode;
    int arp_tick3;

    bool pad_down[PAD_COUNT];
    float pad_t[PAD_COUNT];
    StabSynth stab;
    BoomVoice boom;
    bool rolling;
    double roll_start;
    int roll_i32;
    float roll_amt;
    int roll_div;
    bool breakdown;
    float smooth_break;
    float viz_pads[PAD_COUNT];

    PadMode pad_mode;
    DpadMode dpad_mode;

    /* Drops wait for the next bar line; the effect keeps building until then */
    bool drop_pending;
    double drop_at;
    bool hold_stutter, hold_roll, hold_break;
    bool build_held;
    float pitch_mul;
    SvfState horn_f, siren_f;

    /* D-pad bass: you take over the bassline while you play */
    BassSynth pbass;
    bool pbass_gate;
    float pbass_gate_timer;
    int pbass_midi;
    int pbass_style;   /* -1 = cartridge default; else BASS_* for your D-pad bass */
    int chord_style;   /* CHORD_* colour for D-pad chords */
    bool player_bass_active; /* live D-pad bass owns the bar until the next barline */
    float since_player_bass; /* seconds since most recent player bass note-on */

    /* Express shoulders */
    SynthVoice harm;
    bool bend, vibrato, harmony, gate_fx;
    float bend_amt, vib_amt, vib_ph, gate_env;

    /* DJ shoulders */
    bool kill_low, echo_throw, lowpass;
    float kill_amt, lp_amt, throw_amt;
    SvfState mhp_l, mhp_r, mlp_l, mlp_r;

    /* FX pads */
    float horn_t, horn_env, horn_ph[4];
    bool horn_on;
    float laser_t, laser_ph;
    bool laser_on;
    float siren_env, siren_ph, siren_lfo;
    bool rewinding;
    float rewind_speed, rewind_t;

    double beats;
    int last_step;
    int chord_slot;
    bool in_fill;

    bool loop_rec;
    bool loop_rec_arm;     /* waiting for the next bar line before REC goes live */
    double rec_arm_at;     /* beat time when armed REC becomes live */
    int loop_steps;        /* active loop length in 16th steps (32, 64, or 128) */
    uint8_t loop_drums[LOOP_STEPS_MAX];
    uint8_t loop_skip[LOOP_STEPS_MAX];
    LoopNote trk[LOOPTRK_COUNT][LOOP_STEPS_MAX];  /* LEAD, BASS, CHORDS, and independent ARP */
    bool trk_has[LOOPTRK_COUNT];
    bool arp_has_bass;     /* true when LOOPTRK_ARP contains bass-mode arp steps */
    bool arp_has_chords;   /* true when LOOPTRK_ARP contains chord-mode arp steps */
    /* Recency stack so CLEAR can undo the last recorded part */
    LoopPart rec_hist[8];
    int rec_hist_n;
    /* Full-loop undo snapshots (taken when a take goes live) — see LoopSnap */
    struct LoopSnap {
        int loop_steps;
        uint8_t drums[LOOP_STEPS_MAX];
        uint8_t stab_len[LOOP_STEPS_MAX];
        uint8_t boom_len[LOOP_STEPS_MAX];
        LoopNote trk[LOOPTRK_COUNT][LOOP_STEPS_MAX];
        bool trk_has[LOOPTRK_COUNT];
        bool arp_has_bass;
        bool arp_has_chords;
        LoopPart hist[8];
        int hist_n;
    } undo[UNDO_MAX];
    int undo_n;
    /* note being recorded right now, so its length can be written when it's released */
    int rec_track, rec_step;
    long rec_start;   /* absolute 16th index (rounded) when the note began */
    bool rec_pend_close; /* wait until next step so a 1-frame d-pad glitch doesn't chop a hold */

    /* A/B pad hold lengths while overdubbing (parallel to LOOP_STAB/BOOM bits) */
    uint8_t loop_stab_len[LOOP_STEPS_MAX];
    uint8_t loop_boom_len[LOOP_STEPS_MAX];
    int rec_pad;          /* -1, or 0=stab / 1=boom */
    int rec_pad_step;
    long rec_pad_start;
    int pad_loop_left[2]; /* sustain countdown on playback for stab/boom */

    /* Your chords drive the harmony: band chords step aside and the band bass follows your root */
    int player_root;
    float since_player_chord;

    DrumVoice drums[MAX_DRUM_VOICES];
    SynthVoice lead;
    SynthVoice seq;
    SynthVoice seq_arp;
    ChordSynth chords;
    /* Ambient cartridges: breathing pad bed on the current harmony */
    float bed_ph[BED_VOICES], bed_freq[BED_VOICES], bed_env, bed_duck;
    BassSynth bass;

    float sidechain;
    float smooth_filter;
    float riser_t, riser_amt, smooth_riser;
    SvfState riser_hp_l, riser_hp_r, riser_noise;

    float delay_l[DELAY_MAX], delay_r[DELAY_MAX];
    int delay_pos;
    float dlp_l, dlp_r;

    float comb1_l[COMB_1], comb1_r[COMB_1 + 23];
    float comb2_l[COMB_2], comb2_r[COMB_2 + 23];
    float comb3_l[COMB_3], comb3_r[COMB_3 + 23];
    float comb4_l[COMB_4], comb4_r[COMB_4 + 23];
    int c1l, c1r, c2l, c2r, c3l, c3r, c4l, c4r;
    float ap1_l[AP_1], ap1_r[AP_1 + 19];
    float ap2_l[AP_2], ap2_r[AP_2 + 19];
    int a1l, a1r, a2l, a2r;

    float stut_l[STUT_MAX], stut_r[STUT_MAX];
    int stut_write, stut_read, stut_len;
    bool stut_latched;

    float tape_l[TAPE_MAX], tape_r[TAPE_MAX];
    int tape_w;
    double tape_pos;
    float tape_speed, tape_fade;
    bool tape_engaged;

    float crackle;
    float attract_ph, ap1, ap2, ap3;

    float viz_drums[DRUM_COUNT];
    float viz_notes[8];
    float viz_chord, viz_bass;
    float vu_l, vu_r;
    float stem_vu[4];
    float scope_l[SCOPE_SAMPLES], scope_r[SCOPE_SAMPLES];
    int scope_w;
    float viz_drop_flash;
    bool drop_punch_event;

    uint32_t rng;
} Engine;


enum { DROP_BUILD = 1, DROP_ROLL = 2, DROP_BREAK = 4 };

extern Engine g;

static inline float frand01(void) {
    uint32_t x = g.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g.rng = x ? x : 0x9E3779B9u;
    return (float)(g.rng & 0xFFFFu) * (1.0f / 65535.0f);
}

static inline float white(void) {
    return frand01() * 2.0f - 1.0f;
}

static inline int active_loop_steps(void) {
    return (g.loop_steps == 32 || g.loop_steps == 64 || g.loop_steps == 128) ? g.loop_steps : LOOP_STEPS;
}

extern const Cartridge CARTS[VIBE_COUNT];
/* Shared 8-bar wobble/reese LFO rate phrase (Jump Up / Anthem) */
extern const float WOBBLE_LFO_PHRASE[8];
extern const int COMPASS_IDX[8];
extern const int KEY_BASE[KEY_COUNT];
extern const int ENGINE_OFFSET[SYNTH_COUNT];
extern const float ENV_ATT[SYNTH_COUNT];
extern const float ENV_SUS[SYNTH_COUNT];
extern const float ENV_DEC[SYNTH_COUNT];
extern const float ENV_REL[SYNTH_COUNT];
extern const float FENV_DEC[SYNTH_COUNT];
extern const float GLIDE[SYNTH_COUNT];
extern const float GAIN[SYNTH_COUNT];
extern const ArpPattern ARPS[ARP_COUNT];
extern const float VOWELS[8][2];


#endif
