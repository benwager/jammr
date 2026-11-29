/* Cartridge tables, scales, and the names the screen shows. */
#include "audio_internal.h"

static const int SCALES[SCALE_COUNT][7] = {
    {0, 2, 4, 5, 7, 9, 11}, /* SCALE_MAJOR */
    {0, 2, 3, 5, 7, 8, 10}, /* SCALE_MINOR */
    {0, 2, 3, 5, 7, 9, 10}, /* SCALE_DORIAN */
    {0, 2, 4, 6, 7, 9, 11}, /* SCALE_LYDIAN */
    {0, 2, 4, 5, 7, 9, 10}, /* SCALE_MIXOLYDIAN */
    {0, 1, 3, 5, 7, 8, 10}, /* SCALE_PHRYGIAN */
    {0, 2, 3, 5, 7, 8, 11}, /* SCALE_HARM_MINOR */
    {0, 1, 4, 5, 7, 8, 10}, /* SCALE_PHRYG_DOM */
    {0, 2, 3, 5, 7, 9, 11}, /* SCALE_MELODIC_MIN */
};


/* Trailing Cartridge fields after wobble_rate, shared defaults for club carts:
 *   break,shortSn,ghost,lateCh,softDrop,vinyl,softHats,
 *   dust,hiss,rate, fenvPb,fenvBand, bedThick,bedDet,
 *   kickLife,snareLife,hatClosed,kickDuck,kickFsub,snareCut,hatSoftGain
 */
#define CART_MIX_DEFAULT NULL, NULL, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f

#define CART_KIT_DEFAULT \
    false, false, false, false, false, false, false, \
    0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f, \
    0.36f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, \
    CART_MIX_DEFAULT

const float WOBBLE_LFO_PHRASE[8] = {
    1.0f, 1.0f, 1.0f, 0.75f,
    1.0f, 1.0f, 1.5f, 0.5f
};

const Cartridge CARTS[VIBE_COUNT] = {
    { "SUNSET HOUSE", "01", 122.0f, 0.57f, SYNTH_JUNO, SCALE_MAJOR,
      {{0, 5, 3, 4}, {3, 4, 2, 5}},
      "X...X...X...X...", "................", "g.o.g.o.g.o.g.og", "....X.......X...",
      "..r...r...r...o.", "C.....C.....C...",
      {0, 2, 4, 7, 4, 2, 0, 4}, 3.0f, 0.55f, false, 5.0f, 0.30f, 780.0f, 60.0f,
      0.0f, 0.0f, 1, 0.0f, BASS_CLASSIC, 0.0f,
      false, false, false, true, true, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.36f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    /* Acid: space in the bassline so the slides and accents can speak; hats stay tight 909 */
    { "WAREHOUSE 303", "02", 134.0f, 0.52f, SYNTH_ACID303, SCALE_MINOR,
      {{0, 5, 2, 6}, {0, 3, 0, 6}},
      "X...X...X...X...", "....x.......x...", "x.x.x.x.x.x.x.xo", "................",
      "R.r.R.o.r...Rf.r" "Ro.rR.r.f.b.R.Or",
      "C.........C.....",
      {0, 0, 7, 0, 2, 0, 4, 7}, 1.4f, 0.28f, false, 5.8f, 0.62f, 2000.0f, 38.0f,
      0.0f, 0.0f, 1, 0.0f, BASS_CLASSIC, 0.0f,
      false, false, false, false, false, false, false,
      0.0f, 0.0f, 0.0f, 9.0f, 11.0f, 1.0f, 0.0f,
      0.42f, 0.24f, 0.075f, 0.88f, 49.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    { "TOKYO TAPE", "03", 86.0f, 0.63f, SYNTH_FM_BELL, SCALE_MAJOR,
      {{1, 4, 0, 5}, {3, 2, 1, 4}},
      "X......x..X.....", "....X.......X..g", "x.x.x.x.x.x.x.xg", "................",
      "r......f..r.....", "C.........C.....",
      {0, 4, 2, 6, 4, 7, 2, 4}, 1.5f, 0.50f, true, 3.0f, 0.25f, 500.0f, 60.0f,
      0.0f, 0.0f, 1, 0.0f, BASS_CLASSIC, 0.0f,
      false, false, true, false, true, true, false,
      0.18f, 0.003f, 0.00025f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.36f, 0.24f, 0.075f, 0.88f, 45.0f, 2300.0f, 0.0f, CART_MIX_DEFAULT },
    { "TALKBOX BOOGIE", "04", 114.0f, 0.59f, SYNTH_TALKBOX, SCALE_DORIAN,
      {{0, 3, 0, 6}, {0, 6, 3, 0}},
      "X.....x...X..x..", "....X..g.g..X...", "xgxgxgxgxgxgxoxg", "....x.......x...",
      "R.o..rRo.f.Rr.o.", "C..C..C.....C...",
      {0, -1, 0, 2, -1, 4, 3, 2}, 7.0f, 0.80f, false, 6.0f, 0.45f, 1400.0f, 60.0f,
      0.0f, 0.0f, 1, 0.0f, BASS_CLASSIC, 0.0f,
      false, false, true, true, true, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.36f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    { "BERLIN DUB", "05", 125.0f, 0.56f, SYNTH_DUB_CHORD, SCALE_MINOR,
      {{0, 3, 5, 4}, {5, 6, 0, 0}},
      "X...X...X...X...", "................", "g.o.g.o.g.o.g.o.", "....g.......x...",
      "R..r..R...R..r..", "..C...C...C...C.",
      {0, -1, -1, 0, -1, -1, 0, -1}, 6.0f, 0.70f, false, 2.5f, 0.20f, 300.0f, 60.0f,
      0.0f, 0.0f, 1, 0.0f, BASS_CLASSIC, 0.0f,
      CART_KIT_DEFAULT },
    /* The four bars of the Amen Brother break, nearly straight. Fills and crashes are switched off
     * for this cart so the phrase is never overwritten. */
    { "AMEN JUNGLE", "06", 168.0f, 0.51f, SYNTH_HOOVER, SCALE_MINOR,
      {{0, 5, 3, 6}, {5, 6, 0, 4}},
      "X.X.......XX...." "X.X.......XX...." "X.X.......X....." "..XX......X.....",
      "....X..g.g..X..g" "....X..g.g..X..g" "....X..g.g....X." ".g..X..g.g....X.",
      "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.x." "x.x.x.x.x.x.x.o.",
      "................",
      "R.........R.....", "C...............",
      {0, 4, 7, 9, 7, 4, 2, 4}, 0.6f, 0.35f, false, 1.2f, 0.20f, 200.0f, 9.0f,
      0.0f, 0.0f, 1, 0.0f, BASS_SUB, 0.0f,
      true, true, false, false, false, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.18f, 0.24f, 0.085f, 0.35f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    /* --- Ambient: the attract-screen pad, one chord per breath --- */
    { "DRIFT", "07", 84.0f, 0.5f, SYNTH_HALO, SCALE_LYDIAN,
      {{0, 4, 5, 1}, {0, 2, 5, 4}},
      "................", "................", "................", "................",
      "................", "................",
      {0, 4, 7, 11, 9, 7, 4, 2}, 1.0f, 0.4f, true, 0.35f, 0.10f, 120.0f, 3.0f,
      4.0f, 1.0f, 2, 1.0f, BASS_CLASSIC, 0.0f,
      false, false, false, false, false, false, true,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.42f, 0.24f, 0.12f, 0.28f, 45.0f, 3400.0f, 0.30f, CART_MIX_DEFAULT },
    /* TIDES: thicker — soft sub breaths, warm chord blooms under the pad bed */
    { "TIDES", "08", 76.0f, 0.55f, SYNTH_FM_BELL, SCALE_DORIAN,
      {{0, 6, 3, 4}, {5, 3, 0, 6}},
      "X.......x.......", "................", "....g.......g...", "................",
      "R...............", "C.......C.......",
      {0, 2, 4, 7, 4, 2, 0, -1}, 0.55f, 0.55f, true, 0.45f, 0.12f, 180.0f, 4.0f,
      4.0f, 1.0f, 2, 1.0f, BASS_SUB, 0.0f,
      false, false, false, false, false, false, true,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.35f, 0.0018f,
      0.42f, 0.24f, 0.12f, 0.28f, 45.0f, 3400.0f, 0.30f, CART_MIX_DEFAULT },
    /* AURORA: denser pulse — soft kick, brushed hats, glass pad bed */
    { "AURORA", "09", 96.0f, 0.5f, SYNTH_JUNO, SCALE_MINOR,
      {{0, 5, 2, 6}, {3, 5, 0, 4}},
      "X.....x.X.......", "................", "g.g.g.g.g.g.g.og", "................",
      "r.......r.......", "C...C...C...C...",
      {0, 7, 4, 7, 2, 7, 4, 9}, 0.7f, 0.55f, true, 0.9f, 0.18f, 320.0f, 10.0f,
      2.0f, 1.0f, 1, 0.85f, BASS_SUB, 0.0f,
      false, false, false, false, false, false, true,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.35f, 0.0025f,
      0.42f, 0.24f, 0.12f, 0.28f, 45.0f, 3400.0f, 0.30f, CART_MIX_DEFAULT },
    /* --- Drum & bass, 174. Two-bar patterns: the second bar answers the first --- */
    { "LIQUID ROLLER", "10", 174.0f, 0.52f, SYNTH_FM_BELL, SCALE_MINOR,
      {{0, 5, 3, 4}, {5, 6, 2, 4}},
      "X.........X.....",
      "....X..g....X..." "....X..g.g..X..g",
      "x.xgx.x.x.xgx.x." "x.xgx.x.x.xgx.o.",
      "....g.......g...",
      "R.......r.o....." "R.......r.f...b.",
      "C.......C.......",
      {0, 2, 4, 7, 9, 7, 4, 2}, 0.8f, 0.60f, true, 1.2f, 0.10f, 300.0f, 30.0f,
      0.0f, 0.0f, 2, 0.45f, BASS_SUB, 0.0f,
      false, true, false, false, false, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.30f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    { "JUMP UP", "11", 174.0f, 0.5f, SYNTH_HOOVER, SCALE_MINOR,
      {{0, 0, 5, 6}, {0, 0, 3, 4}},
      "X.........X....." "X.....x...X.....",
      "....X.......X..." "....X.......X..g",
      "..x...x...x...xx", "....X.......X...",
      /* 16 bars, like the chords: on the last chord of the B section the bass drops an octave half way.
       * Phrase cells: A = "R..R......R.R..r", B = "R..R......o.b.f.", DROP = "R..R....D..D...." */
      "R..R......R.R..r" "R..R......o.b.f." "R..R......R.R..r" "R..R......o.b.f."
      "R..R......R.R..r" "R..R......o.b.f." "R..R......R.R..r" "R..R......o.b.f."
      "R..R......R.R..r" "R..R......o.b.f." "R..R......R.R..r" "R..R....D..D...."
      "R..R......R.R..r" "R..R......o.b.f." "R..R......R.R..r" "R..R....D..D....",
      "C...............",
      {0, 0, 7, 0, -1, 0, 3, 7}, 5.0f, 0.40f, false, 0.9f, 0.50f, 1400.0f, 20.0f,
      0.0f, 0.0f, 1, 0.1f, BASS_WOBBLE, 2.0f,
      false, false, false, false, false, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.30f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    /* Anthem reese: held roots; the filter triplets carry the movement, not octave jumps each chord */
    { "ANTHEM DNB", "12", 174.0f, 0.5f, SYNTH_DUB_CHORD, SCALE_MINOR,
      {{0, 5, 2, 6}, {3, 5, 6, 4}},
      "X.X.......X.....",
      "....X.......X..." "....X..g....X...",
      "h.x.h.x.h.x.h.x." "h.x.h.x.h.x.h.o.", "....x.......x...",
      "R..............." "R...............",
      "C.....C.....C...",
      {0, 4, 7, 4, 0, 4, 7, 9}, 2.2f, 0.75f, false, 0.42f, 0.28f, 720.0f, 14.0f,
      0.0f, 0.0f, 1, 0.3f, BASS_REESE, 2.0f,
      false, true, false, false, false, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.30f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    /* --- Hip hop --- */
    { "BOOM BAP", "13", 92.0f, 0.62f, SYNTH_FM_BELL, SCALE_MINOR,
      {{0, 5, 3, 4}, {5, 3, 0, 4}},
      "X.....x.X...x..." "X.......X..x.X..",
      "....X.......X..." "....X..g....X...",
      "x.x.xgx.x.x.xgx." "x.x.x.x.x.x.x.xo",
      "....g.......g...",
      "R.....r.R...f..." "R.....o.R..r.b..",
      "C.......C.......",
      {0, 2, 4, 7, 4, 2, 0, 5}, 2.0f, 0.45f, true, 2.8f, 0.28f, 520.0f, 35.0f,
      0.0f, 0.0f, 2, 0.30f, BASS_SUB, 0.0f,
      false, false, true, false, false, false, false,
      0.0f, 0.0f, 0.0f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.40f, 0.24f, 0.075f, 0.88f, 45.0f, 3400.0f, 0.0f, CART_MIX_DEFAULT },
    { "TRIP HOP", "14", 76.0f, 0.64f, SYNTH_HALO, SCALE_DORIAN,
      {{0, 5, 3, 6}, {5, 4, 0, 3}},
      "X.........X....." "X......x..X.....",
      "....X.......X..." "....X..g....X..g",
      "..g...g...g...g." "..g.....g...g.o.",
      "................",
      "R...........f..." "R.......r...b...",
      "C...............",
      {0, 4, 7, 11, 7, 4, 2, 0}, 0.9f, 0.35f, true, 1.4f, 0.18f, 280.0f, 18.0f,
      0.0f, 0.0f, 2, 0.90f, BASS_SUB, 0.0f,
      false, false, false, false, true, true, true,
      0.12f, 0.002f, 0.00018f, 6.0f, 7.0f, 1.0f, 0.0f,
      0.40f, 0.32f, 0.14f, 0.55f, 45.0f, 2300.0f, 0.22f, CART_MIX_DEFAULT },
    /* Disco glitter: four-on-floor, octave bass, pluck lead */
    { "NEON DISCO", "15", 118.0f, 0.54f, SYNTH_PLUCK, SCALE_MIXOLYDIAN,
      {{0, 5, 3, 4}, {5, 4, 0, 3}},
      "X...X...X...X...", "....X.......X...", "x.x.x.x.x.x.x.xo", "....x.......x...",
      "R.o.R.o.R.o.R.o.", "C.....C.....C...",
      {0, 2, 4, 7, 9, 7, 4, 2}, 4.5f, 0.70f, false, 6.5f, 0.35f, 900.0f, 50.0f,
      0.0f, 0.0f, 1, 0.25f, BASS_CLASSIC, 0.0f,
      CART_KIT_DEFAULT },
    /* UK garage 2-step: swung skippy drums, warm brass stabs */
    { "CLOUD GARAGE", "16", 132.0f, 0.60f, SYNTH_BRASS, SCALE_MINOR,
      {{0, 3, 5, 4}, {5, 6, 3, 0}},
      "X.....x.X.......", "....X..g....X...", "x.x...x.x.x.x.xo" "x...x.x.x...x.x.",
      "....x.......g...",
      "R.....o.R...f...", "C.......C.......",
      {0, -1, 4, 7, -1, 4, 2, 0}, 3.5f, 0.65f, false, 4.0f, 0.40f, 1100.0f, 45.0f,
      0.0f, 0.0f, 2, 0.35f, BASS_SUB, 0.0f,
      CART_KIT_DEFAULT },
};
#undef CART_KIT_DEFAULT
#undef CART_MIX_DEFAULT

static const char *SYNTH_NAMES[SYNTH_COUNT] = {
    "JUNO POLY", "TB-303 ACID", "DX7 FM BELL", "TALKBOX", "DUB CHORD", "HOOVER RAVE", "HALO PAD",
    "PLUCK", "BRASS STAB", "CHIP NES", "SUPERSAW", "AIR FLUTE", "SYNC LEAD"
};
static const char *SYNTH_DESCS[SYNTH_COUNT] = {
    "chorus saw + sub", "squelch + slide", "glass e-piano", "sings vowels",
    "4-note chord stabs", "detuned rave swoop", "slow glass swell",
    "short plucked decay", "filtered brass stab", "8-bit duty + tri sub",
    "7-osc stereo trance", "breathy wooden pipe", "hard-sync analog scream"
};

/* Chromatic bass-register roots: C2 .. B2 */
const int KEY_BASE[KEY_COUNT] = {36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47};
static const char *KEY_LABELS[KEY_COUNT] = {
    "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
};
static const char *BACKING_LABELS[BACKING_COUNT] = {"BAND", "BEAT", "SOLO"};
static const char *METRO_LABELS[METRO_COUNT] = {"OFF", "SOLO", "REC", "ON"};
static const char *NOTE_NAMES[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
static const char *NOTE_NAMES_SHARP[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"};

static const char *note_name(MusicKey k, int pc) {
    bool sharp_key = k == KEY_D || k == KEY_E || k == KEY_FS || k == KEY_G || k == KEY_A || k == KEY_B;
    return (sharp_key ? NOTE_NAMES_SHARP : NOTE_NAMES)[((pc % 12) + 12) % 12];
}

/* D-pad compass (0 DOWN, 1 DL, 2 LEFT, 3 UL, 4 UP, 5 UR, 6 RIGHT, 7 DR) -> scale index */
const int COMPASS_IDX[8] = {0, 1, 2, 3, 7, 6, 4, 5};

/* Register of each engine relative to the key's bass root */
const int ENGINE_OFFSET[SYNTH_COUNT] = {24, 12, 24, 12, 12, 12, 24, 24, 12, 24, 24, 24, 12};

const float ENV_ATT[SYNTH_COUNT]  = {80.0f, 400.0f, 500.0f, 40.0f, 600.0f, 25.0f, 5.0f, 900.0f, 120.0f, 950.0f, 160.0f, 18.0f, 280.0f};
const float ENV_SUS[SYNTH_COUNT]  = {1.0f, 1.0f, 0.35f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.55f, 0.72f, 0.92f, 0.88f, 0.85f};
const float ENV_DEC[SYNTH_COUNT]  = {0.0f, 0.0f, 2.2f, 0.0f, 4.5f, 0.0f, 0.0f, 8.0f, 3.5f, 4.2f, 1.2f, 1.4f, 2.5f};
const float ENV_REL[SYNTH_COUNT]  = {5.0f, 16.0f, 3.5f, 7.0f, 9.0f, 3.0f, 1.1f, 10.0f, 6.0f, 18.0f, 4.8f, 5.5f, 8.5f};
const float FENV_DEC[SYNTH_COUNT] = {3.0f, 8.0f, 6.0f, 2.0f, 6.0f, 2.0f, 1.2f, 10.0f, 5.0f, 9.0f, 3.8f, 4.5f, 5.2f};
const float GLIDE[SYNTH_COUNT]    = {40.0f, 16.0f, 300.0f, 22.0f, 300.0f, 14.0f, 10.0f, 80.0f, 35.0f, 400.0f, 45.0f, 24.0f, 26.0f};
const float GAIN[SYNTH_COUNT]     = {0.42f, 0.30f, 0.44f, 0.50f, 0.62f, 0.30f, 0.42f, 0.48f, 0.40f, 0.36f, 0.38f, 0.46f, 0.38f};

const ArpPattern ARPS[ARP_COUNT] = {
    {"UP",        4, 4, {0, 2, 4, 7, 0, 0, 0, 0},    0.55f},
    {"UP/DOWN",   4, 8, {0, 2, 4, 6, 7, 6, 4, 2},    0.56f},
    {"TRANCE",    4, 8, {0, 7, 4, 7, 0, 7, 6, 4},    0.42f},
    {"ALBERTI",   4, 8, {0, 4, 2, 4, 7, 4, 6, 4},    0.56f},
    {"TRIPLETS",  3, 6, {0, 2, 4, 7, 4, 2, 0, 0},    0.60f},
    {"GROOVE",    4, 8, {0, 0, 0, 0, 0, 0, 0, 0},    0.60f}, /* uses the cartridge's own phrase */
};

/* Talkbox vowel formants (F1, F2) per scale position: AH EH EE IH OH OO AE UH */
const float VOWELS[8][2] = {
    {730.0f, 1090.0f}, {530.0f, 1840.0f}, {300.0f, 2300.0f}, {400.0f, 2000.0f},
    {570.0f, 840.0f},  {320.0f, 800.0f},  {660.0f, 1720.0f}, {520.0f, 1190.0f}
};

int scale_semi(ScaleId id, int idx) {
    const int *sc = SCALES[(id >= 0 && id < SCALE_COUNT) ? id : SCALE_MAJOR];
    int oct = 0;
    while (idx < 0) {
        idx += 7;
        oct -= 1;
    }
    oct += idx / 7;
    return sc[idx % 7] + 12 * oct;
}

int chord_root_cart(CartId id, int slot) {
    const Cartridge *c = cart_get(id);
    return c->prog[(slot >> 2) & 1][slot & 3];
}

/* The chord everything else should fit: yours if you're playing or looping chords, else sequenced/bar chord */
int harmony_root(void) {
    if (!g.studio_mode && g.player_root >= 0) return g.player_root;
    if (g.seq_chord_root > -50) return g.seq_chord_root;
    return chord_root_cart(g.cart_id, g.chord_slot);
}

bool band_bass_replaced(void) {
    if (g.studio_mode) return false;
    if (g.arp_on && g.dpad_mode == DPAD_BASS) return true;
    return g.trk_has[LOOPTRK_BASS] || (g.trk_has[LOOPTRK_ARP] && g.arp_has_bass) || g.player_bass_active;
}

/* =========================================================================
 * Metadata
 * ========================================================================= */

const char *audio_vibe_name(Vibe v) { return CARTS[(v >= 0 && v < VIBE_COUNT) ? v : 0].name; }
const char *audio_synth_name(SynthEngine e) { return SYNTH_NAMES[(e >= 0 && e < SYNTH_COUNT) ? e : 0]; }
const char *audio_synth_desc(SynthEngine e) { return SYNTH_DESCS[(e >= 0 && e < SYNTH_COUNT) ? e : 0]; }
const char *audio_key_name(MusicKey k) { return KEY_LABELS[(k >= 0 && k < KEY_COUNT) ? k : 0]; }
const char *audio_backing_name(BackingMode b) { return BACKING_LABELS[(b >= 0 && b < BACKING_COUNT) ? b : 0]; }
const char *audio_metronome_name(MetronomeMode m) { return METRO_LABELS[(m >= 0 && m < METRO_COUNT) ? m : 0]; }
float audio_bpm_for(Vibe v) { return CARTS[(v >= 0 && v < VIBE_COUNT) ? v : 0].bpm; }

void audio_midi_note_name_key(MusicKey k, int midi, char out[8]) {
    if (midi < 0) {
        snprintf(out, 8, "-");
        return;
    }
    if (k < 0 || k >= KEY_COUNT) k = KEY_F;
    int oct = midi / 12 - 1;
    if (oct < -1) oct = -1;
    if (oct > 9) oct = 9;
    snprintf(out, 8, "%s%d", note_name(k, midi), oct);
}

void audio_midi_note_name(int midi, char out[8]) {
    audio_midi_note_name_key(g.key, midi, out);
}

void chord_name_for_root_cart(CartId id, MusicKey k, int root, char *out, size_t n) {
    ScaleId sc = cart_get(id)->scale_id;
    if (k < 0 || k >= KEY_COUNT) k = KEY_F;
    int r = scale_semi(sc, root);
    int third = scale_semi(sc, root + 2) - r;
    int fifth = scale_semi(sc, root + 4) - r;
    int sev = scale_semi(sc, root + 6) - r;
    const char *q = "";
    if (third == 4 && fifth == 7 && sev == 11) q = "maj7";
    else if (third == 3 && fifth == 7 && sev == 11) q = "mM7";
    else if (third == 3 && fifth == 7 && sev == 10) q = "m7";
    else if (third == 4 && fifth == 7 && sev == 10) q = "7";
    else if (third == 4 && fifth == 8) q = "+";
    else if (third == 3 && fifth == 6) q = "m7b5";
    snprintf(out, n, "%s%s", note_name(k, KEY_BASE[k] + r), q);
}

void audio_chord_name_buf(CartId id, MusicKey k, int slot, char *out, int n) {
    if (!out || n <= 0) return;
    int s = slot & 7;
    chord_name_for_root_cart(id, k, chord_root_cart(id, s), out, (size_t)n);
}

const char *audio_chord_name_cart(CartId id, MusicKey k, int slot) {
    static char bufs[8][12];
    int s = slot & 7;
    audio_chord_name_buf(id, k, s, bufs[s], (int)sizeof(bufs[s]));
    return bufs[s];
}

/* Fold the root into the bass register, then add the scale interval so UP (idx 7)
 * stays a true octave above DOWN (idx 0) instead of collapsing to the same pitch. */
int bass_midi_for_idx(int scale_idx, bool oct_up) {
    ScaleId sc = cart_active()->scale_id;
    int root = KEY_BASE[g.key] + scale_semi(sc, 0);
    while (root > 40) root -= 12;
    while (root < 28) root += 12;
    int interval = scale_semi(sc, scale_idx) - scale_semi(sc, 0);
    return root + interval + (oct_up ? 12 : 0);
}

void audio_dpad_label_cart_ex(DpadMode m, CartId id, SynthEngine eng, MusicKey k, int degree, bool oct_up, char out[12]) {
    int idx = COMPASS_IDX[degree & 7];
    const Cartridge *c = cart_get(id);
    if (k < 0 || k >= KEY_COUNT) k = KEY_F;
    if (m == DPAD_CHORDS) {
        chord_name_for_root_cart(id, k, idx, out, 12);
        return;
    }
    int midi;
    if (m == DPAD_BASS) {
        ScaleId sc = c->scale_id;
        int root = KEY_BASE[k] + scale_semi(sc, 0);
        while (root > 40) root -= 12;
        while (root < 28) root += 12;
        midi = root + (scale_semi(sc, idx) - scale_semi(sc, 0)) + (oct_up ? 12 : 0);
    } else {
        int e = (eng >= 0 && eng < SYNTH_COUNT) ? (int)eng : 0;
        midi = KEY_BASE[k] + ENGINE_OFFSET[e] + (oct_up ? 12 : 0) + scale_semi(c->scale_id, idx);
    }
    char tmp[8];
    audio_midi_note_name_key(k, midi, tmp);
    snprintf(out, 12, "%s", tmp);
}

void audio_dpad_label_cart(DpadMode m, CartId id, MusicKey k, int degree, bool oct_up, char out[12]) {
    audio_dpad_label_cart_ex(m, id, g.engine, k, degree, oct_up, out);
}

const char *audio_cart_scale_label(CartId id) {
    return cart_scale_name(cart_get(id)->scale_id);
}

void audio_cart_step_preview(CartId id, int lane, char out16[17]) {
    const Cartridge *c = cart_get(id);
    const char *p = c->kick;
    switch (lane) {
    case 1: p = c->snare; break;
    case 2: p = c->hat;   break;
    case 3: p = c->clap;  break;
    case 4: p = c->bass;  break;
    case 5: p = c->comp;  break;
    default: p = c->kick; break;
    }
    int n = p ? (int)strlen(p) : 0;
    for (int i = 0; i < 16; i++) {
        char ch = (i < n && p[i]) ? p[i] : '.';
        out16[i] = ch;
    }
    out16[16] = '\0';
}

void audio_format_chord_root(CartId id, MusicKey k, int root, char *out, int n) {
    if (!out || n <= 0) return;
    chord_name_for_root_cart(id, k, root, out, (size_t)n);
}

void audio_format_scale_note(CartId id, MusicKey k, int scale_idx, bool bass_reg, char *out, int n) {
    if (!out || n <= 0) return;
    const Cartridge *c = cart_get(id);
    ScaleId sc = c->scale_id;
    if (k < 0 || k >= KEY_COUNT) k = KEY_F;
    int midi;
    if (bass_reg) {
        int root = KEY_BASE[k] + scale_semi(sc, 0);
        while (root > 40) root -= 12;
        while (root < 28) root += 12;
        midi = root + (scale_semi(sc, scale_idx) - scale_semi(sc, 0));
    } else {
        midi = KEY_BASE[k] + ENGINE_OFFSET[c->synth] + scale_semi(sc, scale_idx);
    }
    char tmp[12];
    int oct = midi / 12 - 1;
    if (oct < -1) oct = -1;
    if (oct > 9) oct = 9;
    snprintf(tmp, sizeof(tmp), "%s%d", note_name(k, midi), oct);
    snprintf(out, (size_t)n, "%s", tmp);
}

const char *audio_loop_part_name(LoopPart part) {
    static const char *NAMES[LOOPPART_COUNT] = {
        "ALL", "LEAD", "ARP", "BASS", "CHORD", "KICK", "SNR", "HAT", "CLAP", "STAB", "808"
    };
    if (part < 0 || part >= LOOPPART_COUNT) part = LOOPPART_ALL;
    return NAMES[part];
}

bool audio_bass_step_info(char ch, int *scale_off, int *semi_shift, const char **short_lbl, const char **long_lbl) {
    if (semi_shift) *semi_shift = 0;
    if (ch == '.' || ch == '\0') {
        if (scale_off) *scale_off = 0;
        if (short_lbl) *short_lbl = ".";
        if (long_lbl)  *long_lbl  = "REST";
        return false;
    }
    char lo = (char)(ch | 0x20);
    int off = 0;
    const char *sh = "1", *lg = "ROOT (1)";
    switch (lo) {
    case 'n': off =  1; sh = "2";  lg = "SECOND (2)";    break;
    case 'm': off =  2; sh = "3";  lg = "THIRD (3)";     break;
    case 'p': off =  3; sh = "4";  lg = "FOURTH (4)";    break;
    case 'f': off =  4; sh = "5";  lg = "FIFTH (5)";     break;
    case 't': off =  5; sh = "6";  lg = "SIXTH (6)";     break;
    case 'b': off =  6; sh = "7";  lg = "SEVENTH (7)";   break;
    case 'o': off =  7; sh = "+8"; lg = "OCTAVE (+8)";   break;
    case 'd': off = -7; sh = "-8"; lg = "SUB OCT (-8)";  break;
    case 'l': off = -1; sh = "-7"; lg = "LOW SEV (-7)";  break;
    case 'u': off = -2; sh = "-6"; lg = "LOW SIX (-6)";  break;
    case 'v': off = -3; sh = "-5"; lg = "LOW FIFTH (-5)";break;
    case 'w': off = -4; sh = "-4"; lg = "LOW FOUR (-4)"; break;
    case 'r':
    default:  off =  0; sh = "1";  lg = "ROOT (1)";      break;
    }
    if (scale_off) *scale_off = off;
    if (short_lbl) *short_lbl = sh;
    if (long_lbl)  *long_lbl  = lg;
    return true;
}
