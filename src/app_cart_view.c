/* Read-only Cartridge Studio view-model queries and parameter formatters. */
#include "app_cart_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

const char *app_cart_edit_page_name(int page) {
    static const char *N[CART_PAGE_COUNT] = {
        "1 BEAT", "2 HARMONY", "3 SYNTH", "4 DRUMS", "5 MIX"
    };
    if (page < 0 || page >= CART_PAGE_COUNT) page = 0;
    return N[page];
}

const char *studio_lane_name(int row) {
    static const char *N[BEAT_LANES] = {"KICK", "SNARE", "HI-HAT", "CLAP", "BASS", "CHORDS"};
    if (row < 0 || row >= BEAT_LANES) return "KICK";
    return N[row];
}

int studio_lane_bars(CartId id, int row) {
    const Cartridge *c = cart_get(id);
    return studio_clean_pat_bars(studio_cart_pat_ptr(c, row));
}

char studio_lane_step_char(CartId id, int row, int bar, int step) {
    const Cartridge *c = cart_get(id);
    const char *p = studio_cart_pat_ptr(c, row);
    if (!p || !p[0]) return '.';
    int len = (int)strlen(p);
    int bars = studio_clean_pat_bars(p);
    if (bar < 0) bar = 0;
    if (bar >= bars) bar = bar % bars;
    int idx = bar * 16 + (step & 15);
    if (idx >= len || !p[idx]) return '.';
    return p[idx];
}

char studio_bass_wob_char(CartId id, int bar, int step) {
    const Cartridge *c = cart_get(id);
    const char *p = c->bass_wob;
    if (!p || !p[0]) return '.';
    int len = (int)strlen(p);
    int bars = studio_clean_pat_bars(c->bass);
    if (bar < 0) bar = 0;
    if (bar >= bars) bar = bar % bars;
    int idx = bar * 16 + (step & 15);
    if (idx >= len || !p[idx]) return '.';
    return p[idx];
}

char studio_comp_art_char(CartId id, int bar, int step) {
    const Cartridge *c = cart_get(id);
    const char *p = c->comp_art;
    if (!p || !p[0]) return '.';
    int len = (int)strlen(p);
    int bars = studio_clean_pat_bars(c->comp);
    if (bar < 0) bar = 0;
    if (bar >= bars) bar = bar % bars;
    int idx = bar * 16 + (step & 15);
    if (idx >= len || !p[idx]) return '.';
    return p[idx];
}

int studio_palette_count(int row) {
    if (row == 4) return 10; /* Bass: 1, 2, 3, 4, 5, 7, +8, -8, -7, -5 */
    if (row == 5) return 9;  /* Chords: PROG, +8, I, II, III, IV, V, VI, VII */
    return 5;                /* Drums / Hat: 5 levels */
}

const char *studio_palette_label(int row, int idx, char *code_out) {
    if (row == 2) {
        static const char *L[5] = {"OFF", "GHOST", "CLOSED", "ACCENT", "OPEN"};
        static const char C[5]  = {'.', 'g', 'x', 'X', 'o'};
        int i = (idx >= 0 && idx < 5) ? idx : 0;
        if (code_out) *code_out = C[i];
        return L[i];
    }
    if (row == 4) {
        static const char *L[10] = {"1", "2", "3", "4", "5", "7", "+8", "-8", "-7", "-5"};
        static const char C[10]  = {'r', 'n', 'm', 'p', 'f', 'b', 'o',  'd',  'l',  'v'};
        int i = (idx >= 0 && idx < 10) ? idx : 0;
        if (code_out) *code_out = C[i];
        return L[i];
    }
    if (row == 5) {
        static const char *L[9] = {"PROG", "+8", "I", "II", "III", "IV", "V", "VI", "VII"};
        static const char C[9]  = {'C',    'H',  '1', '2',  '3',   '4',  '5', '6',  '7'};
        int i = (idx >= 0 && idx < 9) ? idx : 0;
        if (code_out) *code_out = C[i];
        return L[i];
    }
    static const char *DL[5] = {"OFF", "GHOST", "SOFT", "HIT", "ACCENT"};
    static const char DC[5]  = {'.', 'g', 'h', 'x', 'X'};
    int i = (idx >= 0 && idx < 5) ? idx : 0;
    if (code_out) *code_out = DC[i];
    return DL[i];
}

static const char *wob_code_desc(char w) {
    switch (w) {
    case '1': return "WOB 1X SLOW";
    case '2': return "WOB 2X 8TH";
    case '3': return "WOB 3X TRIP";
    case '4': return "WOB 4X 16TH";
    case '6': return "WOB 6X FAST";
    case 'h': case 'H': return "HOLD (NO WOB)";
    default:  return "WOB AUTO";
    }
}

static const char *comp_art_desc(char a) {
    switch (a | 0x20) {
    case 'k': return "TIGHT CHOP";
    case 'u': return "STRUM UP";
    case 'd': return "STRUM DOWN";
    case 'r': return "HARP ROLL";
    case 's': return "WARM SWELL";
    default:  return "FEEL AUTO";
    }
}

void studio_step_describe(const AppState *app, char *out, int n) {
    if (!out || n <= 0) return;
    int row = app->cart_edit_pat_row;
    if (row >= BEAT_LANES) {
        int lane = app->cart_edit_field;
        if (lane < 0 || lane >= BEAT_LANES) lane = 0;
        static const char *TL[BEAT_TOOL_COUNT] = {
            "A: CHANGE BARS (1->2->4->8->16)   X: ALL LANES",
            "A: COPY BAR -> NEXT   X: COPY ALL LANES",
            "A: SEED LANE GROOVE   X: SEED FULL KIT",
            "A: CLEAR CURRENT BAR   X: CLEAR ALL BARS",
            "A: SHIFT RIGHT >>   X: SHIFT << LEFT   Y: UNDO"
        };
        int t = app->cart_edit_pat_step;
        if (t < 0 || t >= BEAT_TOOL_COUNT) t = 0;
        snprintf(out, (size_t)n, "%s  ·  %s", studio_lane_name(lane), TL[t]);
        return;
    }
    int bars = studio_lane_bars(app->cart_edit_id, row);
    int bar = app->cart_edit_pat_bar;
    if (bar >= bars) bar = 0;
    int step = app->cart_edit_pat_step & 15;
    char ch = studio_lane_step_char(app->cart_edit_id, row, bar, step);
    const char *desc = "EMPTY";
    char extra[56] = "";
    if (row <= 3) {
        switch (ch) {
        case 'X': desc = "ACCENT HIT"; break;
        case 'x': desc = (row == 2) ? "CLOSED HAT" : "NORMAL HIT"; break;
        case 'h': desc = "SOFT HIT"; break;
        case 'g': desc = "GHOST NOTE"; break;
        case 'o': desc = "OPEN HI-HAT"; break;
        default:  desc = "REST"; break;
        }
    } else if (row == 4) {
        if (ch == '.') {
            desc = "REST  (A = ADD · X = PITCH · Y = WOBBLE)";
        } else {
            bool acc = (ch >= 'A' && ch <= 'Z');
            int off = 0;
            const char *lg = "ROOT (1)";
            audio_bass_step_info(ch, &off, NULL, NULL, &lg);
            char nn[12];
            int root = studio_prog_degree(app->cart_edit_id, 0);
            audio_format_scale_note(app->cart_edit_id, app->key, root + off, true, nn, sizeof(nn));
            char wc = studio_bass_wob_char(app->cart_edit_id, bar, step);
            snprintf(extra, sizeof(extra), "%s %s (%s) · %s",
                     acc ? "ACC" : "NOTE", lg, nn, wob_code_desc(wc));
            desc = extra;
        }
    } else {
        if (ch == '.') {
            desc = "REST  (A = ADD · X = CHORD · Y = STRUM)";
        } else {
            char ca = studio_comp_art_char(app->cart_edit_id, bar, step);
            if (ca == '.' && (ch == 'K' || ch == 'U' || ch == 'D' || ch == 'S')) ca = (char)(ch | 0x20);
            int slot = (app->playing && !app->cart_paused) ? app->viz.chord_idx : 0;
            int root = (ch >= '1' && ch <= '7') ? (int)(ch - '1') : studio_prog_degree(app->cart_edit_id, slot);
            char cname[16], roman[16];
            audio_format_chord_root(app->cart_edit_id, app->key, root, cname, sizeof(cname));
            studio_roman_degree(app->cart_edit_id, root, roman, sizeof(roman));
            if (ch >= '1' && ch <= '7') {
                snprintf(extra, sizeof(extra), "DEG %s (%s) · %s", roman, cname, comp_art_desc(ca));
            } else if (ch == 'H' || ch == 'h') {
                snprintf(extra, sizeof(extra), "HIGH +8 (%s) · %s", cname, comp_art_desc(ca));
            } else {
                snprintf(extra, sizeof(extra), "PROG (%s) · %s", cname, comp_art_desc(ca));
            }
            desc = extra;
        }
    }
    snprintf(out, (size_t)n, "%s · B%d/%d · S%d · %s",
             studio_lane_name(row), bar + 1, bars, step + 1, desc);
}

int studio_prog_degree(CartId id, int slot8) {
    const Cartridge *c = cart_get(id);
    int s = slot8 & 7;
    return c->prog[(s >> 2) & 1][s & 3];
}

int studio_bars_per_chord(CartId id) {
    int b = cart_get(id)->bars_per_chord;
    if (b < 0) return -1; /* 1/2 bar */
    return b > 1 ? b : 1;
}

const char *studio_song_form_label(CartId id) {
    static const char *SF[SONG_FORM_COUNT] = {
        "AA->BB", "A->B", "A->B PUSH", "LOOP A", "LOOP B"
    };
    int f = cart_get(id)->song_form;
    if (f < 0 || f >= SONG_FORM_COUNT) f = 0;
    return SF[f];
}

void studio_roman_degree(CartId id, int root, char *out, int n) {
    if (!out || n <= 0) return;
    char cname[16];
    audio_format_chord_root(id, KEY_C, root, cname, sizeof(cname));
    bool minor_q = strstr(cname, "m") != NULL && strstr(cname, "maj") == NULL;
    bool dim_q = strstr(cname, "b5") != NULL;
    int deg = ((root % 7) + 7) % 7;
    static const char *UP[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    static const char *LO[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    snprintf(out, (size_t)n, "%s%s%s",
             minor_q ? LO[deg] : UP[deg],
             dim_q ? "o" : "",
             root < 0 ? " LO" : "");
}

int studio_arp_step(CartId id, int step8) {
    const Cartridge *c = cart_get(id);
    return c->arp[step8 & 7];
}

int studio_chord_voice_mode(const UserCart *u) {
    if (u->pulse_beats <= 0.01f) {
        if (u->chord_timbre == CHORD_TIMBRE_ORGAN) return 2;
        if (u->chord_timbre == CHORD_TIMBRE_STRINGS) return 3;
        if (u->chord_timbre == CHORD_TIMBRE_WURLI) return 7;
        if (u->chord_timbre == CHORD_TIMBRE_CLAV) return 8;
        return u->rhodes ? 1 : 0;
    }
    if (u->pulse_beats <= 2.5f) return 5; /* 2-beat pulse */
    if (u->pulse_beats >= 6.0f) return 6; /* 8-beat deep swell */
    return 4;                             /* 4-beat swell */
}

int studio_drum_kit_mode(const UserCart *u) {
    if (u->kit_extra == KIT_EXTRA_808) return 3;
    if (u->kit_extra == KIT_EXTRA_CRUNCH) return 4;
    if (u->kit_extra == KIT_EXTRA_LINN) return 5;
    if (u->kit_extra == KIT_EXTRA_INDUS) return 6;
    if (u->kit_extra == KIT_EXTRA_ACOUSTIC) return 7;
    if (u->break_drums) return 1;
    if (u->soft_hats) return 2;
    return 0;
}

int studio_snare_ghost_mode(const UserCart *u) {
    if (!u->ghost_snares && !u->short_soft_snare) return 0;
    if (u->short_soft_snare) return 1;
    return u->ghost_busy ? 3 : 2;
}

void studio_query_synth_row(const AppState *app, int row, StudioParamView *out) {
    memset(out, 0, sizeof(*out));
    const UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;

    bool is_wob = (u->bass_style == BASS_WOBBLE || u->bass_style == BASS_REESE || u->bass_style == BASS_GROWLER);
    bool is_pad = (u->pulse_beats > 0.01f);

    switch (row) {
    case 0:
        out->label = "TEMPO";
        out->hint = "CARTRIDGE GROOVE SPEED";
        snprintf(out->value, sizeof(out->value), "%d BPM", (int)roundf(u->bpm));
        out->norm = studio_clamp01((u->bpm - 60.0f) / 140.0f);
        break;
    case 1:
        out->label = "SWING";
        out->hint = "50% STRAIGHT  ·  62%+ SHUFFLE";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->swing * 100.0f));
        out->norm = studio_clamp01((u->swing - 0.50f) / 0.20f);
        break;
    case 2:
        out->label = "LEAD SYNTH";
        out->hint = audio_synth_desc(u->synth);
        snprintf(out->value, sizeof(out->value), "%s", audio_synth_name(u->synth));
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    case 3: {
        static const char *BN[BASS_STYLE_COUNT] = {
            "CLASSIC SAW", "PURE SUB", "JUMP-UP WOBBLE", "DETUNED REESE",
            "ACID SQUARE", "FM DONK", "SLAP FUNK", "FM GROWLER", "WARM PICK"
        };
        int bs = (u->bass_style >= 0 && u->bass_style < BASS_STYLE_COUNT) ? u->bass_style : 0;
        out->label = "BASS ENGINE";
        out->hint = "CHARACTER FOR BAND & D-PAD BASS";
        snprintf(out->value, sizeof(out->value), "%s", BN[bs]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 4: {
        float nrm = studio_clamp01(1.0f - (u->bass_decay - 0.2f) / 7.8f);
        out->label = "BASS SUSTAIN";
        out->hint = "LOW = TIGHT PLUCK  ·  HIGH = LONG";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(nrm * 100.0f));
        out->norm = nrm;
        break;
    }
    case 5:
        out->label = "BASS FILTER BITE";
        out->hint = "ENVELOPE SWEEP ON EACH BASS HIT";
        snprintf(out->value, sizeof(out->value), "%d HZ", (int)roundf(u->bass_env));
        out->norm = studio_clamp01((u->bass_env - 50.0f) / 2450.0f);
        break;
    case 6:
        out->label = "BASS RESONANCE";
        out->hint = "ACID SQUELCH & FILTER PEAK";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->bass_res * 100.0f));
        out->norm = studio_clamp01((u->bass_res - 0.05f) / 0.85f);
        break;
    case 7:
        if (is_wob) {
            out->label = "WOBBLE SPEED";
            out->hint = "FILTER WOBBLES PER BEAT";
            if (u->wobble_rate <= 0.01f) snprintf(out->value, sizeof(out->value), "OFF");
            else snprintf(out->value, sizeof(out->value), "%.2gX", u->wobble_rate);
            out->norm = studio_clamp01(u->wobble_rate / 8.0f);
        } else {
            float nrm = studio_clamp01(1.0f - (u->bass_glide - 2.0f) / 62.0f);
            out->label = "BASS SLIDE";
            out->hint = "PORTAMENTO GLIDE BETWEEN NOTES";
            snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(nrm * 100.0f));
            out->norm = nrm;
        }
        break;
    case 8: {
        static const char *CM[9] = {
            "SAW STABS", "RHODES E-PIANO", "WARM ORGAN", "SUPER CHORUS",
            "AMBIENT SWELL 4B", "AMBIENT PULSE 2B", "DEEP SWELL 8B",
            "WURLI REED", "CLAV PLUCK"
        };
        out->label = "CHORD / PAD VOICE";
        out->hint = is_pad ? "BREATHING AMBIENT PAD BED" : "RHYTHMIC COMPING CHORDS";
        snprintf(out->value, sizeof(out->value), "%s", CM[studio_chord_voice_mode(u)]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 9: {
        static const char *CF[CHORD_FEEL_COUNT] = {
            "STRAIGHT", "TIGHT CHOPS", "STRUM UP", "ALT STRUM U/D",
            "SOFT SWELL", "STRUM DOWN", "HARP ROLL"
        };
        int cf = u->chord_feel < CHORD_FEEL_COUNT ? u->chord_feel : 0;
        out->label = "CHORD STRUM FEEL";
        out->hint = "DEFAULT FEEL FOR CHORD HITS";
        snprintf(out->value, sizeof(out->value), "%s", CF[cf]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 10:
        if (is_pad) {
            out->label = "PAD RICHNESS";
            out->hint = "BODY LEVEL & STEREO DETUNE";
            snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->bed_thick * 100.0f));
            out->norm = studio_clamp01((u->bed_thick - 0.50f) / 1.50f);
        } else {
            out->label = "CHORD BRIGHTNESS";
            out->hint = "LOW-PASS FILTER OPENNESS";
            snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->chord_bright * 100.0f));
            out->norm = studio_clamp01((u->chord_bright - 0.10f) / 0.90f);
        }
        break;
    default:
        if (is_pad) {
            out->label = "PAD BREATH";
            out->hint = "0% DRONE · 100% FULL SWELL";
            snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->pulse_depth * 100.0f));
            out->norm = studio_clamp01(u->pulse_depth);
        } else {
            float nrm = studio_clamp01(1.0f - (u->chord_decay - 0.2f) / 7.8f);
            out->label = "CHORD SUSTAIN";
            out->hint = "SHORT STAB TO LONG RING";
            snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(nrm * 100.0f));
            out->norm = nrm;
        }
        break;
    }
}

void studio_query_drums_row(const AppState *app, int row, StudioParamView *out) {
    memset(out, 0, sizeof(*out));
    const UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;

    switch (row) {
    case 0: {
        static const char *KM[8] = {
            "CLUB 909 KIT", "AMEN BREAK KIT", "BRUSHED SOFT KIT", "TR-808 SUB KIT",
            "12-BIT CRUNCH", "80S LINN KIT", "INDUSTRIAL RAVE", "STUDIO DRY KIT"
        };
        out->label = "KIT CHARACTER";
        out->hint = "DRUM TIMBRE & KIT VOICE";
        snprintf(out->value, sizeof(out->value), "%s", KM[studio_drum_kit_mode(u)]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 1: {
        static const char *FM[FILL_MODE_COUNT] = {
            "AUTO (BY KIT)", "OFF (PURE LOOP)", "SUBTLE PICKUP",
            "CLUB SNARE ROLL", "BREAK CHOP FILL", "DROP-OUT MUTE",
            "TOM PITCH ROLL", "RANDOM FILL"
        };
        int fm = u->fill_mode < FILL_MODE_COUNT ? u->fill_mode : 0;
        out->label = "TURNAROUND FILL";
        out->hint = (fm == FILL_RANDOM) ? "PICKS A FRESH FILL EACH TIME" : "DRUM FILL AT PHRASE END";
        snprintf(out->value, sizeof(out->value), "%s", FM[fm]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 2: {
        static const char *FI[FILL_INT_COUNT] = {
            "4B MINI + 8B BIG", "EVERY 8 BARS", "EVERY 4 BARS", "EVERY 16 BARS"
        };
        int fi = u->fill_interval < FILL_INT_COUNT ? u->fill_interval : 0;
        out->label = "FILL INTERVAL";
        out->hint = "BARS BETWEEN TURNAROUNDS";
        snprintf(out->value, sizeof(out->value), "%s", FI[fi]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 3: {
        static const char *IM[IMPACT_COUNT] = {
            "AUTO (BY KIT)", "CLUB SMASH", "808 + BLOOM", "SUB DIVE",
            "DUB SIREN", "LASER RAVE", "DRY CUT", "RANDOM DROP"
        };
        int ds = u->drop_style < IMPACT_COUNT ? u->drop_style : 0;
        if (ds == IMPACT_AUTO && u->soft_drop) ds = IMPACT_808_BLOOM;
        out->label = "DROP IMPACT";
        out->hint = (ds == IMPACT_RANDOM) ? "FRESH DROP LANDING EACH TIME" : "LANDING ON L2 / X / Y RELEASE";
        snprintf(out->value, sizeof(out->value), "%s", IM[ds]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    case 4:
        out->label = "KICK LENGTH";
        out->hint = "TIGHT PUNCH TO LONG 808 TAIL";
        snprintf(out->value, sizeof(out->value), "%d MS", (int)roundf(u->kick_life * 1000.0f));
        out->norm = studio_clamp01((u->kick_life - 0.10f) / 0.50f);
        break;
    case 5:
        out->label = "KICK SUB PITCH";
        out->hint = "FUNDAMENTAL SUB FREQUENCY";
        snprintf(out->value, sizeof(out->value), "%d HZ", (int)roundf(u->kick_fsub));
        out->norm = studio_clamp01((u->kick_fsub - 30.0f) / 30.0f);
        break;
    case 6:
        out->label = "SNARE LENGTH";
        out->hint = "CRISP SNAP TO FULL ROOM BODY";
        snprintf(out->value, sizeof(out->value), "%d MS", (int)roundf(u->snare_life * 1000.0f));
        out->norm = studio_clamp01((u->snare_life - 0.10f) / 0.40f);
        break;
    case 7:
        out->label = "SNARE TONE";
        out->hint = "WARM PAPER TO BRIGHT SIZZLE";
        snprintf(out->value, sizeof(out->value), "%.1f KHZ", u->snare_cut * 0.001f);
        out->norm = studio_clamp01((u->snare_cut - 1000.0f) / 4000.0f);
        break;
    case 8: {
        static const char *GM[4] = {
            "OFF", "TIGHT GRACE NOTES", "LOOSE OFFBEAT GHOSTS", "BUSY SHUFFLE GHOSTS"
        };
        out->label = "SNARE GHOSTS";
        out->hint = "SUBTLE GROOVE FILL NOTES";
        snprintf(out->value, sizeof(out->value), "%s", GM[studio_snare_ghost_mode(u)]);
        out->norm = -1.0f;
        out->is_choice = true;
        break;
    }
    default:
        out->label = "HI-HAT DECAY";
        out->hint = "SHORT TICK TO OPEN SHIMMER";
        snprintf(out->value, sizeof(out->value), "%d MS", (int)roundf(u->hat_closed_life * 1000.0f));
        out->norm = studio_clamp01((u->hat_closed_life - 0.04f) / 0.26f);
        break;
    }
}

void studio_query_mix_row(const AppState *app, int row, StudioParamView *out) {
    memset(out, 0, sizeof(*out));
    const UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;

    switch (row) {
    case 0:
        out->label = "CHORDS / PAD LVL";
        out->hint = "BOOST >100% TO LIFT CHORDS";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->mix_chords * 100.0f));
        out->norm = studio_clamp01(u->mix_chords * 0.5f);
        out->unity_norm = 0.5f;
        break;
    case 1:
        out->label = "BASS LEVEL";
        out->hint = "BAND & D-PAD BASS BALANCE";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->mix_bass * 100.0f));
        out->norm = studio_clamp01(u->mix_bass * 0.5f);
        out->unity_norm = 0.5f;
        break;
    case 2:
        out->label = "DRUMS LEVEL";
        out->hint = "OVERALL DRUM KIT VOLUME";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->mix_drums * 100.0f));
        out->norm = studio_clamp01(u->mix_drums * 0.5f);
        out->unity_norm = 0.5f;
        break;
    case 3:
        out->label = "LEAD SYNTH LVL";
        out->hint = "LIVE & LOOPED LEAD BALANCE";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->mix_lead * 100.0f));
        out->norm = studio_clamp01(u->mix_lead * 0.5f);
        out->unity_norm = 0.5f;
        break;
    case 4:
        out->label = "CHORD DUCKING";
        out->hint = "LOWER IF KICK DUCKS CHORDS";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->kick_duck * 100.0f));
        out->norm = studio_clamp01(u->kick_duck);
        break;
    case 5:
        out->label = "REVERB SPACE";
        out->hint = "STEREO ROOM & TAIL WASH";
        snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->space * 100.0f));
        out->norm = studio_clamp01(u->space);
        break;
    case 6:
        out->label = "DUB ECHO SEND";
        out->hint = "CHORDS & STABS INTO DELAY";
        if (u->echo_send <= 0.01f) snprintf(out->value, sizeof(out->value), "DRY (OFF)");
        else snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->echo_send * 100.0f));
        out->norm = studio_clamp01(u->echo_send);
        break;
    case 7:
        out->label = "MASTER DRIVE";
        out->hint = "WARM ANALOG BUS SATURATION";
        if (u->master_drive <= 0.01f) snprintf(out->value, sizeof(out->value), "CLEAN");
        else snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(u->master_drive * 100.0f));
        out->norm = studio_clamp01(u->master_drive);
        break;
    default: {
        float amt = u->vinyl ? studio_clamp01(u->vinyl_dust / 0.30f) : 0.0f;
        out->label = "VINYL & TAPE";
        out->hint = "WARM CRACKLE & ANALOG HISS";
        if (amt <= 0.01f) snprintf(out->value, sizeof(out->value), "CLEAN (OFF)");
        else snprintf(out->value, sizeof(out->value), "%d%%", (int)roundf(amt * 100.0f));
        out->norm = amt;
        break;
    }
    }
}

const char *studio_rename_key_label(int idx40) {
    static const char *K[40] = {
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "0",
        "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P",
        "A", "S", "D", "F", "G", "H", "J", "K", "L", "-",
        "Z", "X", "C", "V", "B", "N", "M", "SPC", "DEL", "OK"
    };
    if (idx40 < 0 || idx40 >= 40) return "";
    return K[idx40];
}
