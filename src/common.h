#ifndef JAMMR_COMMON_H
#define JAMMR_COMMON_H

#include <stdint.h>
#include <stdbool.h>

#define JAMMR_VERSION "0.1.0"

#define SCREEN_W 640
#define SCREEN_H 480
#define SAMPLE_RATE 44100
#define AUDIO_SAMPLES 256
#define SCOPE_SAMPLES 256
#define LOOP_STEPS 64
#define LOOP_STEPS_MAX 128

#define PI_F 3.14159265358979323846f
#define TAU_F 6.28318530717958647692f

static inline float clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

typedef enum {
    VIBE_HOUSE = 0,
    VIBE_ACID,
    VIBE_LOFI,
    VIBE_FUNK,
    VIBE_DUB,
    VIBE_JUNGLE,
    VIBE_DRIFT,     /* ambient: breathing pad, no drums */
    VIBE_TIDES,     /* ambient: slow swells, heartbeat kick */
    VIBE_AURORA,    /* ambient: pulsing 8th-note pad, soft pulse */
    VIBE_LIQUID,    /* drum & bass: rhodes, rolling sub */
    VIBE_JUMPUP,    /* drum & bass: wobble bass, two-step */
    VIBE_ANTHEM,    /* drum & bass: reese bass, big stabs */
    VIBE_BOOMBAP,   /* old-school hip hop: swung boom bap */
    VIBE_TRIPHOP,   /* trip hop: dusty, slow, heavy swing */
    VIBE_NEON,      /* disco: four-on-floor glitter */
    VIBE_GARAGE,    /* UK garage: 2-step swing */
    VIBE_COUNT
} Vibe;

/* Playable cartridge id: 0..VIBE_COUNT-1 = core presets; VIBE_COUNT+i = user slot i */
typedef int CartId;
#define USER_CART_MAX 24
#define CART_NAME_MAX 24
#define CART_CODE_MAX 8
#define CART_PAT_MAX  288 /* room for 16×16 patterns + NUL (Jump Up bass is 256 chars) */
#define CART_ID_NONE  (-1)

typedef enum {
    SCALE_MAJOR = 0,
    SCALE_MINOR,
    SCALE_DORIAN,
    SCALE_LYDIAN,
    SCALE_MIXOLYDIAN,
    SCALE_PHRYGIAN,
    SCALE_HARM_MINOR,
    SCALE_PHRYG_DOM,
    SCALE_MELODIC_MIN,
    SCALE_COUNT
} ScaleId;

typedef enum {
    SYNTH_JUNO = 0,
    SYNTH_ACID303,
    SYNTH_FM_BELL,
    SYNTH_TALKBOX,
    SYNTH_DUB_CHORD,
    SYNTH_HOOVER,
    SYNTH_HALO,
    SYNTH_PLUCK,     /* short plucked decay */
    SYNTH_BRASS,     /* filtered brass stab */
    SYNTH_CHIP,      /* 8-bit duty pulse + 4-bit tri sub */
    SYNTH_SUPERSAW,  /* 7-osc stereo trance detune */
    SYNTH_FLUTE,     /* breathy wooden pipe + chiff */
    SYNTH_SYNC_LEAD, /* hard-sync swept analog lead */
    SYNTH_COUNT
} SynthEngine;

typedef enum {
    KEY_C = 0,
    KEY_DB,
    KEY_D,
    KEY_EB,
    KEY_E,
    KEY_F,
    KEY_FS,
    KEY_G,
    KEY_AB,
    KEY_A,
    KEY_BB,
    KEY_B,
    KEY_COUNT
} MusicKey;

typedef enum {
    METRO_OFF = 0,
    METRO_SOLO,
    METRO_REC,
    METRO_ON,
    METRO_COUNT
} MetronomeMode;

typedef enum {
    BACKING_FULL = 0,
    BACKING_DRUMS,
    BACKING_SOLO,
    BACKING_COUNT
} BackingMode;

typedef enum {
    DRUM_KICK = 0,
    DRUM_SNARE,
    DRUM_HAT,
    DRUM_CLAP,
    DRUM_COUNT
} DrumId;

/* Face-button performance pads: tap = hit, hold = bigger move */
typedef enum {
    PAD_STAB = 0,  /* A: chord stab, hold = sustained pad */
    PAD_BOOM,      /* B: 808 tuned to the chord, hold = let it ring */
    PAD_ROLL,      /* X: snare, hold = accelerating roll, release = drop */
    PAD_BREAK,     /* Y: clap, hold = breakdown, release = slam back in */
    PAD_COUNT
} PadId;

typedef enum {
    PADMODE_PERFORM = 0,  /* A/B/X/Y = stab, 808, roll, breakdown */
    PADMODE_DRUMKIT,      /* A/B/X/Y = clap, kick, hat, snare; hold = repeat */
    PADMODE_FX,           /* A/B/X/Y = air horn, laser, siren, rewind */
    PADMODE_COUNT
} PadMode;

typedef enum {
    DPAD_LEAD = 0,        /* scale notes on the lead synth */
    DPAD_BASS,            /* you play the bassline */
    DPAD_CHORDS,          /* each direction is a full chord */
    DPAD_COUNT
} DpadMode;

/* Melodic looper tracks: 3 D-pad tracks + independent Arp lane */
typedef enum {
    LOOPTRK_LEAD = 0,
    LOOPTRK_BASS = 1,
    LOOPTRK_CHORDS = 2,
    LOOPTRK_ARP = 3,
    LOOPTRK_COUNT = 4
} LoopTrackId;

typedef enum {
    SHOULDER_FX = 0,      /* L1 octave, L2 build, R1 arp, R2 filter */
    SHOULDER_DJ,          /* L1 kill lows, L2 build, R1 echo throw, R2 low-pass */
    SHOULDER_EXPRESS,     /* L1 bend, L2 harmony, R1 vibrato, R2 trance gate */
    SHOULDER_COUNT
} ShoulderMode;

/* Everything the shoulders and D-pad are doing this frame */
typedef struct {
    int degree;           /* -1 = none, 0..7 */
    bool octave_up, arp_on, build, filter_open, tape_stop;
    bool kill_low, echo_throw, lowpass;
    bool bend, vibrato, harmony, gate;
} Performance;

typedef enum {
    MENU_CART = 0,
    MENU_MANAGE_CARTS,
    MENU_SYNTH,
    MENU_KEY,
    MENU_TEMPO,
    MENU_BACKING,
    MENU_VOLUME,
    MENU_DPAD,
    MENU_PADS,
    MENU_SHOULDERS,
    MENU_CLEAR,
    MENU_LOOP_LEN,
    MENU_LOOP_SYNC,
    MENU_METRONOME,
    MENU_QUIT,
    MENU_CLOSE,
    MENU_COUNT
} MenuItem;

/* Cartridge studio workspaces (switched with L1 / R1) */
typedef enum {
    CART_PAGE_BEAT = 0,
    CART_PAGE_HARMONY,
    CART_PAGE_SYNTH,
    CART_PAGE_DRUMS,
    CART_PAGE_MIX,
    CART_PAGE_COUNT
} CartEditPage;

/* One loop lane the clear menus can wipe. Order is the menu order. */
typedef enum {
    LOOPPART_ALL = 0,
    LOOPPART_LEAD,
    LOOPPART_ARP,
    LOOPPART_BASS,
    LOOPPART_CHORDS,
    LOOPPART_KICK,
    LOOPPART_SNARE,
    LOOPPART_HAT,
    LOOPPART_CLAP,
    LOOPPART_STAB,        /* A pad: chord stab */
    LOOPPART_BOOM,        /* B pad: 808 */
    LOOPPART_COUNT
} LoopPart;

typedef enum {
    ARP_UP = 0,
    ARP_UPDOWN,
    ARP_TRANCE,
    ARP_ALBERTI,
    ARP_TRIPLET,
    ARP_GROOVE,
    ARP_COUNT
} ArpMode;

/* Extra looper bits beyond the four DrumId bits */
#define LOOP_STAB_BIT 4
#define LOOP_BOOM_BIT 5

/* Full RG35XX+ / RG35XX-2024 control surface */
typedef enum {
    BTN_A = 0,
    BTN_B,
    BTN_X,
    BTN_Y,
    BTN_UP,
    BTN_DOWN,
    BTN_LEFT,
    BTN_RIGHT,
    BTN_L1,
    BTN_R1,
    BTN_L2,
    BTN_R2,
    BTN_SELECT,
    BTN_START,
    BTN_MENU,
    BTN_COUNT
} BtnId;

typedef struct {
    bool down[BTN_COUNT];
    bool pressed[BTN_COUNT];
    bool released[BTN_COUNT];
    bool mouse_down;
    bool mouse_pressed;
    bool mouse_released;
    int mouse_x;
    int mouse_y;
    int wheel_y;
    char typed[8];
    bool key_backspace;
    bool key_return;
    bool key_escape;
} InputState;

/* Distinguishes a quick tap from a hold on dual-purpose buttons. */
typedef struct {
    float held_for;
    bool used;      /* became a hold, or was combined with something else */
    bool fired;     /* hold action already triggered */
} HoldTracker;

typedef struct {
    float drums[DRUM_COUNT];
    float pads[PAD_COUNT];     /* hit flash per face pad */
    float breakdown_amt;       /* 0..1 while Y held */
    float roll_amt;            /* 0..1 while X roll builds */
    int roll_div;              /* 0, 8, 16 or 32 */
    float drop_in;             /* beats until a scheduled drop, < 0 = none */
    bool rewinding;
    float notes[8];
    float chord_flash;
    float bass_energy;
    float beat_phase;
    int step32;                /* 0..loop_steps-1 current loop step */
    int loop_steps;            /* active loop length in 16th steps (32, 64, or 128) */
    int song_step;             /* 0..255 current 16-bar song step */
    int bar_in_phrase;         /* 0..7 in 8-bar dynamic song arc */
    uint8_t fill_bar_mask;     /* bit i = 1 if bar i (0..7) has any drum turnaround */
    uint8_t fill_big_mask;     /* bit i = 1 if bar i (0..7) has the main phrase turnaround */
    bool in_fill;              /* true during bar-4 / bar-8 drum turnaround */
    int chord_idx;             /* 0..7 current chord slot */
    uint8_t chord_tone_mask;   /* bit i = 1 if D-pad degree i is in current chord */
    int active_note;           /* -1 or 0..7 */
    int active_midi;           /* MIDI note sounding on synth */
    int pbass_style;           /* active BASS_* timbre for D-pad bass */
    int chord_style;           /* active CHORD_* timbre for D-pad chords */
    SynthEngine synth_engine;  /* live lead synth engine on audio side */
    float filter_cutoff;       /* 0..1 */
    float riser_amt;           /* 0..1 build-up tension when L2 held */
    float tape_speed;          /* 1.0 normal, -> 0.0 during tape-stop */
    float vu_l;                /* 0..1 left VU meter */
    float vu_r;                /* 0..1 right VU meter */
    float stem_vu[4];          /* 0..1 post-fader stem meters: chords, bass, drums, lead */
    float drop_flash;          /* 1..0 screen punch after a drop lands */
    bool drop_punch;           /* one-shot: rumble this frame */
    float rec_in;              /* beats until bar-synced REC starts; < 0 = none */
    bool loop_rec_live;        /* audio is actually recording (after countdown) */
    int undo_depth;            /* how many loop undos are available */
    uint8_t loop_drums[LOOP_STEPS_MAX]; /* bitmask of overdubbed drums per step */
    uint8_t loop_stab_len[LOOP_STEPS_MAX]; /* A-pad hold length at hit start (0 = empty) */
    uint8_t loop_boom_len[LOOP_STEPS_MAX]; /* B-pad 808 hold length at hit start */
    int8_t loop_notes[LOOPTRK_COUNT][LOOP_STEPS_MAX]; /* per track: -1 or scale index of a looped note */
    uint8_t loop_lens[LOOPTRK_COUNT][LOOP_STEPS_MAX]; /* note length in steps */
    bool loop_track_has[LOOPTRK_COUNT];
    bool loop_drums_has;
    bool loop_has_data;
    LoopPart loop_last_part;   /* most recently recorded part, or LOOPPART_ALL if none */
    int player_chord;          /* scale index of the chord you're driving, -1 = band's progression */
    char player_chord_name[12];
    bool band_bass_replaced;   /* your bassline (live or looped) has taken over */
    float scope_l[SCOPE_SAMPLES];
    float scope_r[SCOPE_SAMPLES];
} VizSnapshot;

typedef struct {
    bool playing;
    CartId cart_id;     /* core preset or user cart currently loaded */
    SynthEngine synth_engine;
    MusicKey key;
    BackingMode backing;
    float bpm;
    float swing_pct;
    float master_vol;   /* 0..1 master output volume (0 + !master_muted => 1.0 default) */
    bool master_muted;  /* true only when user explicitly turned volume down to 0% */
    int loop_bars;      /* 2, 4, or 8 bars (0 => default 4) */
    bool loop_count_in; /* false = immediate overdub; true = bar-synced ARM count-in */
    MetronomeMode metronome;

    /* Live Performance Controls */
    bool octave_up;     /* Hold L1 */
    bool arp_on;        /* Hold R1 or latched */
    bool arp_latched;   /* Quick-tap R1 latches hands-free arpeggio */
    ArpMode arp_mode;   /* Each R1 tap steps to the next pattern */
    PadMode pad_mode;
    DpadMode dpad_mode;
    ShoulderMode shoulder_mode;
    Performance perf;   /* last performance state sent to audio */
    bool menu_open;
    bool clear_menu_open; /* START hold: pick a lane, A clears it */
    bool cart_menu_open;  /* manage cartridges list */
    bool cart_edit_open;  /* edit a user cartridge */
    bool cart_rename_mode;
    int menu_sel;
    int menu_scroll;
    int cart_menu_sel;    /* index into playable catalog list (+ NEW slot) */
    int cart_menu_scroll;
    CartId cart_edit_id;
    int cart_edit_page;
    int cart_edit_field;
    int cart_edit_col;      /* active row band on Harmony tab (0..3) */
    int cart_edit_pat_row;  /* 0..5 = kick..comp, 6 = toolbar */
    int cart_edit_pat_bar;  /* which 16-step bar */
    int cart_edit_pat_step; /* 0..15 cursor (or toolbar button when row == 6) */
    int cart_rename_cursor; /* 0..39 keycap index on 4x10 rename keyboard */
    bool cart_arp_preview;  /* live audition of cart's 8-step groove arp */
    int cart_solo_stem;     /* 0=off, 1=chords, 2=bass, 3=drums, 4=lead */
    bool cart_paused;       /* pause/resume transport inside studio */
    int cart_undo_depth;    /* available undo steps in Cartridge Studio */
    float cart_delete_arm;  /* >0 = second press confirms user cart delete */
    float quit_arm;         /* >0 = second press confirms quit (menu A or Esc) */
    bool quit_requested;
    LoopPart clear_part;  /* which part CLEAR LOOP wipes */
    int latched_deg;    /* Degree held by arp latch */
    bool stutter_on;    /* Hold L2 */
    bool filter_open;   /* Hold R2 */
    bool tape_stop;     /* Hold L2 + R2 together */
    bool loop_rec;      /* START toggles overdub recording */
    bool loop_rec_armed;/* waiting for the next bar before REC goes live */
    bool loop_ui;       /* SELECT tap toggles the full looper roll */

    /* Controller gesture, repeat, tap-tempo & Studio session state */
    HoldTracker hold_l1, hold_r1, hold_start;
    bool face_block;
    bool select_used;
    bool studio_sel_used;
    float menu_cool;
    bool saved_backing_valid;
    BackingMode saved_backing;
    int studio_drag_kind;
    int studio_drag_row;
    bool studio_drag_dirty;
    float rep_hold[BTN_COUNT];
    float rep_next[BTN_COUNT];
    float tap_times[4];
    int tap_count;
    float tap_clock;

    float idle_timer;   /* Kiosk build only: seconds without input */
    int idle_warn_left; /* Last "SLEEP IN n" second already shown; 0 = none */
    float attract_t;
    float toast_timer;
    char toast_text[64];
    /* First-session coaching */
    float coach_timer;
    int coach_tip;          /* next tip index */
    uint8_t coach_done;     /* bit i = tip i already shown or learned */
    bool fill_nudged;
    float loop_lock_flash;  /* chassis LOOP LED celebration */
    float rec_flash;        /* brief red LCD punch when a take goes live */
    VizSnapshot viz;
} AppState;

/* Hit-bit for a drum or pad lane, or -1 for a note lane / everything. */
static inline int loop_part_bit(LoopPart part) {
    switch (part) {
    case LOOPPART_KICK:  return DRUM_KICK;
    case LOOPPART_SNARE: return DRUM_SNARE;
    case LOOPPART_HAT:   return DRUM_HAT;
    case LOOPPART_CLAP:  return DRUM_CLAP;
    case LOOPPART_STAB:  return LOOP_STAB_BIT;
    case LOOPPART_BOOM:  return LOOP_BOOM_BIT;
    default:             return -1;
    }
}

static inline bool loop_part_has(const VizSnapshot *v, LoopPart part) {
    if (!v) return false;
    if (part == LOOPPART_ALL) return v->loop_has_data;
    if (part == LOOPPART_LEAD) return v->loop_track_has[LOOPTRK_LEAD];
    if (part == LOOPPART_ARP) return v->loop_track_has[LOOPTRK_ARP];
    if (part == LOOPPART_BASS) return v->loop_track_has[LOOPTRK_BASS];
    if (part == LOOPPART_CHORDS) return v->loop_track_has[LOOPTRK_CHORDS];
    int bit = loop_part_bit(part);
    if (bit < 0) return false;
    int n = (v->loop_steps > 0 && v->loop_steps <= LOOP_STEPS_MAX) ? v->loop_steps : LOOP_STEPS;
    for (int s = 0; s < n; s++) {
        if (v->loop_drums[s] & (1u << bit)) return true;
    }
    return false;
}

#endif
