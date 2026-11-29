/* Cartridge Studio sequencers: 6-lane Beat grid, pattern tools, and Harmony tab. */
#include "app_cart_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static char g_paint_char = 'x';
static int g_seed_idx[BEAT_LANES];

static char *studio_user_pat_buf(UserCart *u, int row) {
    switch (row) {
    case 0: return u->kick;
    case 1: return u->snare;
    case 2: return u->hat;
    case 3: return u->clap;
    case 4: return u->bass;
    default: return u->comp;
    }
}

const char *studio_cart_pat_ptr(const Cartridge *c, int row) {
    switch (row) {
    case 0: return c->kick;
    case 1: return c->snare;
    case 2: return c->hat;
    case 3: return c->clap;
    case 4: return c->bass;
    default: return c->comp;
    }
}

int studio_clean_pat_bars(const char *p) {
    int len = p ? (int)strlen(p) : 0;
    if (len <= 16) return 1;
    if (len <= 32) return 2;
    if (len <= 64) return 4;
    if (len <= 128) return 8;
    return 16;
}

static void studio_normalize_pat(char *p, int target_bars) {
    int old_len = (int)strlen(p);
    if (target_bars < 1) target_bars = 1;
    if (target_bars > 16) target_bars = 16;
    int new_len = target_bars * 16;
    if (old_len == 0) {
        memset(p, '.', (size_t)new_len);
        p[new_len] = '\0';
        return;
    }
    for (int i = 0; i < old_len; i++) {
        if (!p[i]) p[i] = '.';
    }
    if (old_len < new_len) {
        int src_len = studio_clean_pat_bars(p) * 16;
        if (src_len > old_len) {
            for (int i = old_len; i < src_len; i++) p[i] = '.';
        }
        for (int i = src_len; i < new_len; i++) {
            p[i] = p[i % src_len];
        }
    }
    p[new_len] = '\0';
}

void studio_normalize_all_user_pats(UserCart *u) {
    if (!u) return;
    for (int r = 0; r < BEAT_LANES; r++) {
        char *p = studio_user_pat_buf(u, r);
        studio_normalize_pat(p, studio_clean_pat_bars(p));
    }
    studio_normalize_pat(u->bass_wob, studio_clean_pat_bars(u->bass));
    studio_normalize_pat(u->comp_art, studio_clean_pat_bars(u->comp));
}

static int chord_char_to_artic(const UserCart *u, char ch, char ca) {
    char a = (ca != '.' && ca != '\0') ? (char)(ca | 0x20) : 0;
    if (!a && (ch == 'K' || ch == 'k' || ch == 'U' || ch == 'u' || ch == 'D' || ch == 'd' || ch == 'S' || ch == 's')) {
        a = (char)(ch | 0x20);
    }
    if (a == 'k') return CHORD_ART_CHOP;
    if (a == 'u') return CHORD_ART_STRUM_UP;
    if (a == 'd') return CHORD_ART_STRUM_DOWN;
    if (a == 'r') return CHORD_ART_ROLL;
    if (a == 's') return CHORD_ART_SWELL;
    if (u) {
        switch (u->chord_feel) {
        case CHORD_FEEL_CHOP:       return CHORD_ART_CHOP;
        case CHORD_FEEL_STRUM_UP:
        case CHORD_FEEL_STRUM_ALT:  return CHORD_ART_STRUM_UP;
        case CHORD_FEEL_STRUM_DOWN: return CHORD_ART_STRUM_DOWN;
        case CHORD_FEEL_ROLL:       return CHORD_ART_ROLL;
        case CHORD_FEEL_SWELL:      return CHORD_ART_SWELL;
        default: break;
        }
    }
    return CHORD_ART_STRAIGHT;
}

static void audition_lane_char(const AppState *app, int row, char ch) {
    if (ch == '.') return;
    if (row == 0) audio_trigger_drum(DRUM_KICK, ch == 'X' ? 1.0f : 0.78f, false);
    else if (row == 1) audio_trigger_drum(DRUM_SNARE, ch == 'X' ? 1.0f : (ch == 'g' ? 0.35f : 0.75f), false);
    else if (row == 2) {
        if (ch == 'o') audio_trigger_hat_open(0.75f);
        else audio_trigger_drum(DRUM_HAT, ch == 'X' ? 0.95f : 0.65f, false);
    } else if (row == 3) audio_trigger_drum(DRUM_CLAP, ch == 'X' ? 1.0f : 0.75f, false);
    else if (row == 4) {
        char wc = studio_bass_wob_char(app->cart_edit_id, app->cart_edit_pat_bar, app->cart_edit_pat_step & 15);
        audio_preview_bass_step(ch, wc);
    } else if (row == 5) {
        const UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
        char ca = studio_comp_art_char(app->cart_edit_id, app->cart_edit_pat_bar, app->cart_edit_pat_step & 15);
        int slot = (app->playing && !app->cart_paused) ? app->viz.chord_idx : 0;
        int root = (ch >= '1' && ch <= '7') ? (int)(ch - '1') : studio_prog_degree(app->cart_edit_id, slot);
        bool oct_up = (ch == 'H' || ch == 'h');
        audio_preview_chord_step(root, oct_up, chord_char_to_artic(u, ch, ca));
    }
}

static char default_step_on_char(int row, int step) {
    if (row == 0) return (step % 4 == 0) ? 'X' : 'x';
    if (row == 1 || row == 3) return (step == 4 || step == 12) ? 'X' : 'x';
    if (row == 2) return 'x';
    if (row == 4) return (step % 4 == 0) ? 'R' : 'r';
    return 'C';
}

static void write_bass_wob_step(AppState *app, int bar, int step, char wc, bool save_disk) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    int bars = studio_clean_pat_bars(u->bass);
    studio_normalize_pat(u->bass_wob, bars);
    if (bar < 0) bar = 0;
    if (bar >= bars) bar = bars - 1;
    u->bass_wob[bar * 16 + (step & 15)] = wc;
    audio_cart_sync_live(app->cart_edit_id, save_disk);
}

static void write_comp_art_step(AppState *app, int bar, int step, char ac, bool save_disk) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    int bars = studio_clean_pat_bars(u->comp);
    studio_normalize_pat(u->comp_art, bars);
    if (bar < 0) bar = 0;
    if (bar >= bars) bar = bars - 1;
    u->comp_art[bar * 16 + (step & 15)] = ac;
    audio_cart_sync_live(app->cart_edit_id, save_disk);
}

static void write_pat_step(AppState *app, int row, int bar, int step, char ch, bool save_disk) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u || row < 0 || row >= BEAT_LANES) return;
    char *p = studio_user_pat_buf(u, row);
    int bars = studio_clean_pat_bars(p);
    studio_normalize_pat(p, bars);
    if (bar < 0) bar = 0;
    if (bar >= bars) bar = bars - 1;
    p[bar * 16 + (step & 15)] = ch;
    if (row == 4) {
        studio_normalize_pat(u->bass_wob, bars);
        if (ch == '.') u->bass_wob[bar * 16 + (step & 15)] = '.';
    } else if (row == 5) {
        studio_normalize_pat(u->comp_art, bars);
        if (ch == '.') u->comp_art[bar * 16 + (step & 15)] = '.';
    }
    audio_cart_sync_live(app->cart_edit_id, save_disk);
}

static void toggle_pat_step(AppState *app) {
    int row = app->cart_edit_pat_row;
    if (row < 0 || row >= BEAT_LANES) return;
    studio_push_undo(app);
    int step = app->cart_edit_pat_step & 15;
    char cur = studio_lane_step_char(app->cart_edit_id, row, app->cart_edit_pat_bar, step);
    char next = (cur == '.') ? default_step_on_char(row, step) : '.';
    write_pat_step(app, row, app->cart_edit_pat_bar, step, next, true);
    if (next != '.' && (app->cart_paused || row >= 4)) audition_lane_char(app, row, next);
}

static void cycle_pat_flavor(AppState *app) {
    int row = app->cart_edit_pat_row;
    if (row < 0 || row >= BEAT_LANES) return;
    studio_push_undo(app);
    int step = app->cart_edit_pat_step & 15;
    char cur = studio_lane_step_char(app->cart_edit_id, row, app->cart_edit_pat_bar, step);
    char next = '.';
    if (row == 2) {
        static const char H[4] = {'x', 'X', 'o', 'g'};
        int idx = -1;
        for (int i = 0; i < 4; i++) if (H[i] == cur) idx = i;
        next = H[(idx + 1) & 3];
    } else if (row <= 3) {
        static const char D[4] = {'x', 'X', 'g', 'h'};
        int idx = -1;
        for (int i = 0; i < 4; i++) if (D[i] == cur) idx = i;
        next = D[(idx + 1) & 3];
    } else if (row == 4) {
        static const char B[10] = {'r', 'n', 'm', 'p', 'f', 'b', 'o', 'd', 'l', 'v'};
        bool acc = (cur == '.') ? (step % 4 == 0) : (cur >= 'A' && cur <= 'Z');
        char lo = (cur == '.') ? 0 : (char)(cur | 0x20);
        int idx = -1;
        for (int i = 0; i < 10; i++) if (B[i] == lo) idx = i;
        char base = B[(idx + 1) % 10];
        next = acc ? (char)(base - 32) : base;
    } else {
        static const char C[9] = {'C', 'H', '1', '2', '3', '4', '5', '6', '7'};
        int idx = -1;
        for (int i = 0; i < 9; i++) if (C[i] == cur) idx = i;
        next = C[(idx + 1) % 9];
    }
    write_pat_step(app, row, app->cart_edit_pat_bar, step, next, true);
    audition_lane_char(app, row, next);
}

static void flip_pat_secondary(AppState *app) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    int row = app->cart_edit_pat_row;
    if (row < 0 || row >= BEAT_LANES) return;
    studio_push_undo(app);
    int step = app->cart_edit_pat_step & 15;
    int bar = app->cart_edit_pat_bar;
    char cur = studio_lane_step_char(app->cart_edit_id, row, bar, step);
    if (row == 2) {
        char next = (cur == 'o') ? 'x' : 'o';
        write_pat_step(app, row, bar, step, next, true);
        audition_lane_char(app, row, next);
    } else if (row <= 3) {
        char next = (cur == 'g') ? 'X' : 'g';
        write_pat_step(app, row, bar, step, next, true);
        audition_lane_char(app, row, next);
    } else if (row == 4) {
        static const char WCODES[8] = {'.', '.', '1', '2', '3', '4', '6', 'h'};
        if (cur == '.') {
            bool wob_cart = (u->bass_style == BASS_WOBBLE || u->bass_style == BASS_REESE || u->bass_style == BASS_GROWLER);
            write_pat_step(app, row, bar, step, 'R', false);
            write_bass_wob_step(app, bar, step, wob_cart ? '2' : '.', true);
            audition_lane_char(app, row, 'R');
        } else {
            char wc = studio_bass_wob_char(app->cart_edit_id, bar, step);
            bool acc = (cur >= 'A' && cur <= 'Z');
            char lo = (char)(cur | 0x20);
            int state = 0;
            if (wc == '1') state = 2;
            else if (wc == '2') state = 3;
            else if (wc == '3') state = 4;
            else if (wc == '4') state = 5;
            else if (wc == '6') state = 6;
            else if (wc == 'h' || wc == 'H') state = 7;
            else state = acc ? 1 : 0;

            int next_s = (state + 1) & 7;
            bool next_acc = (next_s >= 1 && next_s <= 6);
            char next_ch = next_acc ? (char)(lo - 32) : lo;
            write_pat_step(app, row, bar, step, next_ch, false);
            write_bass_wob_step(app, bar, step, WCODES[next_s], true);
            audition_lane_char(app, row, next_ch);
        }
    } else {
        static const char ACODES[6] = {'.', 'k', 'u', 'd', 'r', 's'};
        if (cur == '.') {
            write_pat_step(app, row, bar, step, 'C', false);
            write_comp_art_step(app, bar, step, 'k', true);
            audition_lane_char(app, row, 'C');
        } else {
            char ca = studio_comp_art_char(app->cart_edit_id, bar, step);
            if (ca == '.' && (cur == 'K' || cur == 'U' || cur == 'D' || cur == 'S')) {
                ca = (char)(cur | 0x20);
                write_pat_step(app, row, bar, step, 'C', false);
                cur = 'C';
            }
            int idx = 0;
            for (int i = 0; i < 6; i++) if (ACODES[i] == ca) idx = i;
            write_comp_art_step(app, bar, step, ACODES[(idx + 1) % 6], true);
            audition_lane_char(app, row, cur);
        }
    }
}

static void rotate_16_slice(char *slice16, int dir) {
    char tmp[16];
    for (int i = 0; i < 16; i++) {
        int src = ((i - dir) % 16 + 16) % 16;
        tmp[i] = slice16[src];
    }
    memcpy(slice16, tmp, 16);
}

void studio_rotate_active_bar(AppState *app, int dir) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    int row = (app->cart_edit_pat_row >= 0 && app->cart_edit_pat_row < BEAT_LANES)
              ? app->cart_edit_pat_row : app->cart_edit_field;
    if (row < 0 || row >= BEAT_LANES) row = 0;
    studio_push_undo(app);
    char *p = studio_user_pat_buf(u, row);
    int bars = studio_clean_pat_bars(p);
    studio_normalize_pat(p, bars);
    int bar = app->cart_edit_pat_bar % bars;
    int step_dir = (dir >= 0) ? 1 : -1;
    rotate_16_slice(p + bar * 16, step_dir);
    if (row == 4) {
        studio_normalize_pat(u->bass_wob, bars);
        rotate_16_slice(u->bass_wob + bar * 16, step_dir);
    } else if (row == 5) {
        studio_normalize_pat(u->comp_art, bars);
        rotate_16_slice(u->comp_art + bar * 16, step_dir);
    }
    audio_cart_notify_edited(app->cart_edit_id);
    char msg[48];
    snprintf(msg, sizeof(msg), "%s  SHIFTED %s", studio_lane_name(row), step_dir > 0 ? "RIGHT >>" : "<< LEFT");
    show_toast(app, msg);
}

static void beat_toolbar_action(AppState *app, int tool, bool alt_all) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    int row = (app->cart_edit_pat_row >= 0 && app->cart_edit_pat_row < BEAT_LANES)
              ? app->cart_edit_pat_row : app->cart_edit_field;
    if (row < 0 || row >= BEAT_LANES) row = 0;

    if (tool == 4) {
        studio_rotate_active_bar(app, alt_all ? -1 : 1);
        return;
    }

    studio_push_undo(app);

    if (tool == 0) {
        static const int BARS[5] = {1, 2, 4, 8, 16};
        int cur = studio_clean_pat_bars(studio_user_pat_buf(u, row));
        int bi = 0;
        for (int i = 0; i < 5; i++) if (BARS[i] == cur) bi = i;
        int next_b = BARS[(bi + 1) % 5];
        if (alt_all) {
            for (int r = 0; r < BEAT_LANES; r++) studio_normalize_pat(studio_user_pat_buf(u, r), next_b);
            studio_normalize_pat(u->bass_wob, next_b);
            studio_normalize_pat(u->comp_art, next_b);
        } else {
            studio_normalize_pat(studio_user_pat_buf(u, row), next_b);
            if (row == 4) studio_normalize_pat(u->bass_wob, next_b);
            if (row == 5) studio_normalize_pat(u->comp_art, next_b);
        }
        if (app->cart_edit_pat_bar >= next_b) app->cart_edit_pat_bar = next_b - 1;
        audio_cart_notify_edited(app->cart_edit_id);
        char msg[48];
        snprintf(msg, sizeof(msg), "%s  %d %s", alt_all ? "ALL LANES" : studio_lane_name(row),
                 next_b, next_b == 1 ? "BAR" : "BARS");
        show_toast(app, msg);
    } else if (tool == 1) {
        int r0 = alt_all ? 0 : row;
        int r1 = alt_all ? (BEAT_LANES - 1) : row;
        int dst_out = 0, src_out = 0;
        for (int r = r0; r <= r1; r++) {
            char *p = studio_user_pat_buf(u, r);
            int bars = studio_clean_pat_bars(p);
            int src_bar = app->cart_edit_pat_bar % bars;
            if (bars == 1) {
                studio_normalize_pat(p, 2);
                if (r == 4) studio_normalize_pat(u->bass_wob, 2);
                if (r == 5) studio_normalize_pat(u->comp_art, 2);
                bars = 2;
            }
            int dst_bar = (src_bar + 1) % bars;
            memcpy(p + dst_bar * 16, p + src_bar * 16, 16);
            if (r == 4) {
                studio_normalize_pat(u->bass_wob, bars);
                memcpy(u->bass_wob + dst_bar * 16, u->bass_wob + src_bar * 16, 16);
            } else if (r == 5) {
                studio_normalize_pat(u->comp_art, bars);
                memcpy(u->comp_art + dst_bar * 16, u->comp_art + src_bar * 16, 16);
            }
            if (r == row) { src_out = src_bar; dst_out = dst_bar; }
        }
        app->cart_edit_pat_bar = dst_out;
        audio_cart_notify_edited(app->cart_edit_id);
        char msg[48];
        snprintf(msg, sizeof(msg), "%sBAR %d -> BAR %d",
                 alt_all ? "ALL LANES  " : "COPIED ", src_out + 1, dst_out + 1);
        show_toast(app, msg);
    } else if (tool == 2) {
        static const char *SEEDS[BEAT_LANES][6] = {
            {"X...X...X...X...", "X.....x.X.......", "X.......X..x.X..", "X.........X.....", "X.X.......XX....", "X.......x......."},
            {"....X.......X...", "....X..g.g..X...", "....X..g....X..g", "................", ".g..X..g.g....X.", "....x.......x..."},
            {"g.o.g.o.g.o.g.og", "x.x.x.x.x.x.x.xo", "xgxgxgxgxgxgxoxg", "x.x...x.x.x.x.xo", "..g...g...g...g.", "..x...x...x...xx"},
            {"....X.......X...", "............X...", "....x.......g...", "....X..x....X...", "................", "..x...x...x...x."},
            {"..r...v...r...l.", "R.r.R.o.v...Rf.l", "R..R....V..L....", "R.....v.R...l...", "R.......v.o...d.", "R.......l......."},
            {"C.....C.....H...", "..C...H...C...H.", "1.....4.1...5.4.", "C..C..H.....C...", "1.......6...4...", "C.........H..C.."}
        };
        static const char *BASS_WOB_SEEDS[6] = {
            "................", "................", "2..3....1..4....", "................", "1.......3.6...h.", "................"
        };
        static const char *COMP_ART_SEEDS[6] = {
            "................", "..k...k...k...k.", "u.....d.u...k.d.", "k..k........k...", "s.......u...d...", "..........k..u.."
        };
        static const char *SNAMES[6] = {"HOUSE", "OFFBEAT CHOPS", "STRUM & VAMP", "FUNK CHOPS", "SWELL & WALK", "DUB / 2-STEP"};
        int si = g_seed_idx[row] % 6;
        g_seed_idx[row] = (si + 1) % 6;
        int r0 = alt_all ? 0 : row;
        int r1 = alt_all ? (BEAT_LANES - 1) : row;
        for (int r = r0; r <= r1; r++) {
            char *p = studio_user_pat_buf(u, r);
            int bars = studio_clean_pat_bars(p);
            studio_normalize_pat(p, bars);
            int bar = app->cart_edit_pat_bar % bars;
            memcpy(p + bar * 16, SEEDS[r][si], 16);
            if (r == 4) {
                studio_normalize_pat(u->bass_wob, bars);
                memcpy(u->bass_wob + bar * 16, BASS_WOB_SEEDS[si], 16);
            } else if (r == 5) {
                studio_normalize_pat(u->comp_art, bars);
                memcpy(u->comp_art + bar * 16, COMP_ART_SEEDS[si], 16);
            }
        }
        audio_cart_notify_edited(app->cart_edit_id);
        char msg[48];
        snprintf(msg, sizeof(msg), "%s · %s", alt_all ? "ALL LANES" : studio_lane_name(row), SNAMES[si]);
        show_toast(app, msg);
    } else if (tool == 3) {
        char *p = studio_user_pat_buf(u, row);
        int bars = studio_clean_pat_bars(p);
        studio_normalize_pat(p, bars);
        if (alt_all) {
            memset(p, '.', (size_t)(bars * 16));
            p[bars * 16] = '\0';
            if (row == 4) {
                memset(u->bass_wob, '.', (size_t)(bars * 16));
                u->bass_wob[bars * 16] = '\0';
            } else if (row == 5) {
                memset(u->comp_art, '.', (size_t)(bars * 16));
                u->comp_art[bars * 16] = '\0';
            }
        } else {
            int bar = app->cart_edit_pat_bar % bars;
            memset(p + bar * 16, '.', 16);
            if (row == 4) {
                studio_normalize_pat(u->bass_wob, bars);
                memset(u->bass_wob + bar * 16, '.', 16);
            } else if (row == 5) {
                studio_normalize_pat(u->comp_art, bars);
                memset(u->comp_art + bar * 16, '.', 16);
            }
        }
        audio_cart_notify_edited(app->cart_edit_id);
        show_toast(app, alt_all ? "LANE CLEARED" : "BAR CLEARED");
    }
}

void studio_update_tab_beat(AppState *app, const InputState *in, float dt) {
    if (app->cart_edit_pat_row < 0 || app->cart_edit_pat_row > BEAT_LANES) app->cart_edit_pat_row = 0;
    int active_lane = app->cart_edit_pat_row < BEAT_LANES ? app->cart_edit_pat_row : app->cart_edit_field;
    if (active_lane < 0 || active_lane >= BEAT_LANES) active_lane = 0;
    int bars = studio_lane_bars(app->cart_edit_id, active_lane);
    if (app->cart_edit_pat_bar >= bars) app->cart_edit_pat_bar = bars - 1;
    if (app->cart_edit_pat_bar < 0) app->cart_edit_pat_bar = 0;

    if (studio_repeat_btn(app, in, BTN_L2, dt) && bars > 1) {
        app->cart_edit_pat_bar = app_step(app->cart_edit_pat_bar, bars, -1);
    }
    if (in->pressed[BTN_R2]) {
        if (bars > 1) {
            app->cart_edit_pat_bar = app_step(app->cart_edit_pat_bar, bars, 1);
        } else {
            beat_toolbar_action(app, 1, false);
        }
    }
    if (in->wheel_y != 0 && bars > 1) {
        app->cart_edit_pat_bar = app_step(app->cart_edit_pat_bar, bars, in->wheel_y > 0 ? 1 : -1);
    }

    if (studio_repeat_btn(app, in, BTN_UP, dt)) {
        if (app->cart_edit_pat_row == 0) {
            app->cart_edit_field = 0;
            app->cart_edit_pat_row = BEAT_LANES;
            app->cart_edit_pat_step = (app->cart_edit_pat_step * BEAT_TOOL_COUNT) / 16;
        } else if (app->cart_edit_pat_row == BEAT_LANES) {
            app->cart_edit_pat_row = BEAT_LANES - 1;
            int t = app->cart_edit_pat_step % BEAT_TOOL_COUNT;
            app->cart_edit_pat_step = (t * 16) / BEAT_TOOL_COUNT;
        } else {
            app->cart_edit_pat_row--;
            app->cart_edit_field = app->cart_edit_pat_row;
        }
    }
    if (studio_repeat_btn(app, in, BTN_DOWN, dt)) {
        if (app->cart_edit_pat_row == BEAT_LANES) {
            app->cart_edit_pat_row = 0;
            app->cart_edit_field = 0;
            int t = app->cart_edit_pat_step % BEAT_TOOL_COUNT;
            app->cart_edit_pat_step = (t * 16) / BEAT_TOOL_COUNT;
        } else if (app->cart_edit_pat_row + 1 == BEAT_LANES) {
            app->cart_edit_field = BEAT_LANES - 1;
            app->cart_edit_pat_row = BEAT_LANES;
            app->cart_edit_pat_step = (app->cart_edit_pat_step * BEAT_TOOL_COUNT) / 16;
        } else {
            app->cart_edit_pat_row++;
            app->cart_edit_field = app->cart_edit_pat_row;
        }
    }
    if (studio_repeat_btn(app, in, BTN_LEFT, dt)) {
        int n = app->cart_edit_pat_row == BEAT_LANES ? BEAT_TOOL_COUNT : 16;
        app->cart_edit_pat_step = app_step(app->cart_edit_pat_step, n, -1);
    }
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt)) {
        int n = app->cart_edit_pat_row == BEAT_LANES ? BEAT_TOOL_COUNT : 16;
        app->cart_edit_pat_step = app_step(app->cart_edit_pat_step, n, 1);
    }

    if (app->cart_edit_pat_row == BEAT_LANES) {
        int tool = app_step(app->cart_edit_pat_step, BEAT_TOOL_COUNT, 0);
        if (in->pressed[BTN_A]) beat_toolbar_action(app, tool, false);
        if (in->pressed[BTN_X]) beat_toolbar_action(app, tool, true);
        if (in->pressed[BTN_Y] || in->pressed[BTN_B]) studio_pop_undo(app);
    } else {
        app->cart_edit_field = app->cart_edit_pat_row;
        if (in->pressed[BTN_A]) toggle_pat_step(app);
        if (in->pressed[BTN_B]) {
            studio_push_undo(app);
            write_pat_step(app, app->cart_edit_pat_row, app->cart_edit_pat_bar, app->cart_edit_pat_step, '.', true);
        }
        if (in->pressed[BTN_X]) cycle_pat_flavor(app);
        if (in->pressed[BTN_Y]) flip_pat_secondary(app);
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        int pill_w = bars <= 8 ? 28 : 15;
        int pill_g = bars <= 8 ? 3 : 2;
        for (int b = 0; b < bars; b++) {
            int bx = 26 + b * (pill_w + pill_g);
            if (studio_pt_in(mx, my, bx, 74, pill_w, 20)) {
                app->cart_edit_pat_bar = b;
                return;
            }
        }
        for (int t = 0; t < BEAT_TOOL_COUNT; t++) {
            int tx = beat_tool_x(t);
            if (studio_pt_in(mx, my, tx, BEAT_TOOLS_Y, BEAT_TOOL_W, BEAT_TOOLS_H)) {
                app->cart_edit_pat_row = BEAT_LANES;
                app->cart_edit_pat_step = t;
                beat_toolbar_action(app, t, false);
                return;
            }
        }
        for (int r = 0; r < BEAT_LANES; r++) {
            int cy = beat_lane_y(r);
            if (studio_pt_in(mx, my, BEAT_LANE_X, cy, BEAT_LANE_W, BEAT_CELL_H)) {
                app->cart_edit_pat_row = r;
                app->cart_edit_field = r;
                audition_lane_char(app, r, default_step_on_char(r, 0));
                return;
            }
            if (my < cy || my >= cy + BEAT_CELL_H) continue;
            for (int s = 0; s < 16; s++) {
                int cx = beat_step_x(s);
                if (studio_pt_in(mx, my, cx, cy, BEAT_CELL_W, BEAT_CELL_H)) {
                    studio_push_undo(app);
                    app->cart_edit_pat_row = r;
                    app->cart_edit_field = r;
                    app->cart_edit_pat_step = s;
                    int rbars = studio_lane_bars(app->cart_edit_id, r);
                    if (app->cart_edit_pat_bar >= rbars) app->cart_edit_pat_bar = 0;
                    char cur = studio_lane_step_char(app->cart_edit_id, r, app->cart_edit_pat_bar, s);
                    g_paint_char = (cur == '.') ? default_step_on_char(r, s) : '.';
                    write_pat_step(app, r, app->cart_edit_pat_bar, s, g_paint_char, false);
                    studio_begin_drag(app, DRAG_BEAT_GRID, r);
                    return;
                }
            }
        }
    } else if (in->mouse_down && studio_drag_kind(app) == DRAG_BEAT_GRID) {
        int r = studio_drag_row(app);
        for (int s = 0; s < 16; s++) {
            int cx = beat_step_x(s);
            if (in->mouse_x >= cx && in->mouse_x < cx + BEAT_CELL_W) {
                if (app->cart_edit_pat_step != s) {
                    app->cart_edit_pat_step = s;
                    write_pat_step(app, r, app->cart_edit_pat_bar, s, g_paint_char, false);
                    studio_mark_drag_dirty(app);
                }
                break;
            }
        }
    }
}

static void nudge_harmony_item(AppState *app, int dir) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;
    int sec = app->cart_edit_col;
    int idx = app->cart_edit_field;

    if (sec == 0) {
        if (idx == 0) {
            u->scale_id = (ScaleId)app_step((int)u->scale_id, SCALE_COUNT, dir);
            audio_cart_notify_edited(app->cart_edit_id);
            audio_preview_chord(u->prog[0][0]);
        } else if (idx == 1) {
            static const int BP[5] = {-1, 1, 2, 4, 8};
            int bi = 1;
            int cur_bp = (u->bars_per_chord < 0) ? -1 : (u->bars_per_chord > 1 ? u->bars_per_chord : 1);
            for (int i = 0; i < 5; i++) if (cur_bp == BP[i]) bi = i;
            u->bars_per_chord = BP[app_step(bi, 5, dir)];
            audio_cart_notify_edited(app->cart_edit_id);
        } else if (idx == 2) {
            app_change_key(app, dir);
        } else {
            u->song_form = (uint8_t)app_step((int)u->song_form, SONG_FORM_COUNT, dir);
            audio_cart_notify_edited(app->cart_edit_id);
        }
    } else if (sec == 1 || sec == 2) {
        int r = sec - 1;
        int c = idx & 3;
        int v = u->prog[r][c] + dir;
        if (v < -7) v = 7;
        if (v > 7) v = -7;
        u->prog[r][c] = v;
        audio_cart_notify_edited(app->cart_edit_id);
        audio_preview_chord(v);
    } else if (sec == 3) {
        int s = idx & 7;
        int v = u->arp[s] + dir;
        if (v < -1) v = 11;
        if (v > 11) v = -1;
        u->arp[s] = v;
        audio_cart_notify_edited(app->cart_edit_id);
        if (v >= 0 && !app->cart_arp_preview) audio_preview_note(v);
    }
}

void studio_update_tab_harmony(AppState *app, const InputState *in, float dt) {
    UserCart *u = audio_cart_user_mutable(app->cart_edit_id);
    if (!u) return;

    int sec = app->cart_edit_col;
    if (sec < 0 || sec > 3) sec = 1;
    int counts[4] = {4, 4, 4, 8};
    if (app->cart_edit_field >= counts[sec]) app->cart_edit_field = counts[sec] - 1;
    if (app->cart_edit_field < 0) app->cart_edit_field = 0;

    if (studio_repeat_btn(app, in, BTN_UP, dt)) {
        int prev = app_step(sec, 4, -1);
        if (sec == 3) app->cart_edit_field /= 2;
        else if (prev == 3) app->cart_edit_field *= 2;
        sec = prev;
        if (app->cart_edit_field >= counts[sec]) app->cart_edit_field = counts[sec] - 1;
    }
    if (studio_repeat_btn(app, in, BTN_DOWN, dt)) {
        int next = app_step(sec, 4, 1);
        if (sec == 2 && next == 3) app->cart_edit_field *= 2;
        else if (sec == 3) app->cart_edit_field /= 2;
        sec = next;
        if (app->cart_edit_field >= counts[sec]) app->cart_edit_field = counts[sec] - 1;
    }
    if (studio_repeat_btn(app, in, BTN_LEFT, dt))  app->cart_edit_field = app_step(app->cart_edit_field, counts[sec], -1);
    if (studio_repeat_btn(app, in, BTN_RIGHT, dt)) app->cart_edit_field = app_step(app->cart_edit_field, counts[sec], 1);
    app->cart_edit_col = sec;

    if (in->pressed[BTN_A] || in->pressed[BTN_R2] || in->pressed[BTN_B] || in->pressed[BTN_L2]) {
        if (!(sec == 0 && app->cart_edit_field == 2)) studio_push_undo(app);
    }
    if (studio_repeat_btn(app, in, BTN_A, dt) || studio_repeat_btn(app, in, BTN_R2, dt)) nudge_harmony_item(app, 1);
    if (studio_repeat_btn(app, in, BTN_B, dt) || studio_repeat_btn(app, in, BTN_L2, dt)) nudge_harmony_item(app, -1);
    if (in->wheel_y != 0) {
        if (!(sec == 0 && app->cart_edit_field == 2)) studio_push_undo(app);
        nudge_harmony_item(app, in->wheel_y > 0 ? 1 : -1);
    }

    if (in->pressed[BTN_X]) {
        studio_push_undo(app);
        if (sec == 1 || sec == 2) {
            int r = sec - 1, c = app->cart_edit_field & 3;
            int v = u->prog[r][c];
            u->prog[r][c] = (v >= 0) ? (v - 7) : (v + 7);
            audio_cart_notify_edited(app->cart_edit_id);
            audio_preview_chord(u->prog[r][c]);
        } else if (sec == 3) {
            int s = app->cart_edit_field & 7;
            u->arp[s] = (u->arp[s] < 0) ? 0 : -1;
            audio_cart_notify_edited(app->cart_edit_id);
            if (u->arp[s] >= 0 && !app->cart_arp_preview) audio_preview_note(u->arp[s]);
        } else if (sec == 0 && app->cart_edit_field == 3) {
            memcpy(u->prog[1], u->prog[0], sizeof(u->prog[0]));
            audio_cart_notify_edited(app->cart_edit_id);
            show_toast(app, "COPIED SEC A -> SEC B");
        } else {
            nudge_harmony_item(app, 1);
        }
    }

    if (in->pressed[BTN_Y]) {
        if (app->cart_arp_preview) studio_stop_arp_preview(app);
        else app->cart_arp_preview = true;
        show_toast(app, app->cart_arp_preview ? "LIVE GROOVE ARP ON" : "GROOVE ARP OFF");
    }

    if (in->mouse_pressed) {
        int mx = in->mouse_x, my = in->mouse_y;
        if (studio_pt_in(mx, my, 440, 244, 172, 22)) {
            if (app->cart_arp_preview) studio_stop_arp_preview(app);
            else app->cart_arp_preview = true;
            show_toast(app, app->cart_arp_preview ? "LIVE GROOVE ARP ON" : "GROOVE ARP OFF");
            return;
        }
        for (int i = 0; i < 4; i++) {
            int cx = 26 + i * 148;
            if (studio_pt_in(mx, my, cx, HARM_TOP_Y, 142, HARM_TOP_H)) {
                app->cart_edit_col = 0;
                app->cart_edit_field = i;
                if (i != 2) studio_push_undo(app);
                nudge_harmony_item(app, mx < cx + 44 ? -1 : 1);
                return;
            }
        }
        for (int r = 0; r < 2; r++) {
            int cy = (r == 0) ? HARM_SECA_Y : HARM_SECB_Y;
            for (int c = 0; c < 4; c++) {
                int cx = HARM_CARD_X0 + c * HARM_CARD_DX;
                if (studio_pt_in(mx, my, cx, cy, HARM_CARD_W, HARM_CARD_H)) {
                    studio_push_undo(app);
                    app->cart_edit_col = r + 1;
                    app->cart_edit_field = c;
                    if (mx < cx + 34) nudge_harmony_item(app, -1);
                    else nudge_harmony_item(app, 1);
                    return;
                }
            }
        }
        for (int i = 0; i < 8; i++) {
            int ax = HARM_ARP_X0 + i * HARM_ARP_DX;
            if (studio_pt_in(mx, my, ax, HARM_ARP_Y, HARM_ARP_W, HARM_ARP_H)) {
                studio_push_undo(app);
                app->cart_edit_col = 3;
                app->cart_edit_field = i;
                int val = -1;
                if (my < HARM_ARP_Y + HARM_ARP_BAR_H) {
                    float t = 1.0f - (float)(my - HARM_ARP_Y) / (float)HARM_ARP_BAR_H;
                    val = (int)roundf(studio_clamp01(t) * 11.0f);
                }
                u->arp[i] = val;
                audio_cart_sync_live(app->cart_edit_id, false);
                if (val >= 0 && !app->cart_arp_preview) audio_preview_note(val);
                studio_begin_drag(app, DRAG_HARM_ARP, 0);
                return;
            }
        }
    } else if (in->mouse_down && studio_drag_kind(app) == DRAG_HARM_ARP) {
        int mx = in->mouse_x, my = in->mouse_y;
        for (int i = 0; i < 8; i++) {
            int ax = HARM_ARP_X0 + i * HARM_ARP_DX;
            if (mx >= ax && mx < ax + HARM_ARP_W) {
                int val = -1;
                if (my < HARM_ARP_Y + HARM_ARP_BAR_H) {
                    float t = 1.0f - (float)(my - HARM_ARP_Y) / (float)HARM_ARP_BAR_H;
                    val = (int)roundf(studio_clamp01(t) * 11.0f);
                }
                if (u->arp[i] != val) {
                    app->cart_edit_field = i;
                    u->arp[i] = val;
                    audio_cart_sync_live(app->cart_edit_id, false);
                    studio_mark_drag_dirty(app);
                }
                break;
            }
        }
    }
}
