/* User cartridge bank, catalog views, and carts.dat persistence. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "cart_store.h"
#include "audio_internal.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <dirent.h>
#endif

#define CART_FILE_MAGIC         0x4A414D43u /* 'JAMC' bank */
#define CART_FILE_MAGIC_LEG1    0x50554C43u /* legacy 'PULC' bank */
#define CART_FILE_MAGIC_LEG2    0x52494643u /* legacy 'RIFC' bank */
#define CART_SINGLE_MAGIC       0x4A414D31u /* 'JAM1' single .cart file */
#define CART_SINGLE_MAGIC_LEG1  0x50554C31u /* legacy 'PUL1' single .cart file */
#define CART_SINGLE_MAGIC_LEG2  0x52494631u /* legacy 'RIF1' single .cart file */
#define CART_FILE_VER           6 /* v6: drop_style, song_form, kit_extra, chord_timbre, ghost_busy, echo_send, master_drive */

/* Legacy v2 on-disk layout so existing user carts upgrade seamlessly */
typedef struct {
    char name[CART_NAME_MAX];
    char code[CART_CODE_MAX];
    char kick[CART_PAT_MAX];
    char snare[CART_PAT_MAX];
    char hat[CART_PAT_MAX];
    char clap[CART_PAT_MAX];
    char bass[CART_PAT_MAX];
    char comp[CART_PAT_MAX];
    float bpm;
    float swing;
    SynthEngine synth;
    ScaleId scale_id;
    int prog[2][4];
    int arp[8];
    float chord_decay;
    float chord_bright;
    bool rhodes;
    float bass_decay;
    float bass_res;
    float bass_env;
    float bass_glide;
    float pulse_beats;
    float pulse_depth;
    int bars_per_chord;
    float space;
    int bass_style;
    float wobble_rate;
    bool break_drums;
    bool short_soft_snare;
    bool ghost_snares;
    bool late_chord_hit;
    bool soft_drop;
    bool vinyl;
    bool soft_hats;
    float vinyl_dust;
    float vinyl_hiss;
    float vinyl_rate;
    float bass_fenv_pb;
    float bass_fenv_band;
    float bed_thick;
    float bed_detune;
    float kick_life;
    float snare_life;
    float hat_closed_life;
    float kick_duck;
    float kick_fsub;
    float snare_cut;
    float hat_soft_gain;
} UserCartV2;

typedef struct {
    UserCartV2 base;
    char bass_wob[CART_PAT_MAX];
    float mix_drums;
    float mix_bass;
    float mix_chords;
    float mix_lead;
    uint8_t chord_feel;
} UserCartV3;

typedef struct {
    UserCartV2 base;
    char bass_wob[CART_PAT_MAX];
    float mix_drums;
    float mix_bass;
    float mix_chords;
    float mix_lead;
    uint8_t chord_feel;
    uint8_t fill_mode;
    uint8_t fill_interval;
} UserCartV4;

typedef struct {
    UserCartV2 base;
    char bass_wob[CART_PAT_MAX];
    char comp_art[CART_PAT_MAX];
    float mix_drums;
    float mix_bass;
    float mix_chords;
    float mix_lead;
    uint8_t chord_feel;
    uint8_t fill_mode;
    uint8_t fill_interval;
} UserCartV5;

typedef struct {
    char name[CART_NAME_MAX];
    char code[CART_CODE_MAX];
    char kick[CART_PAT_MAX];
    char snare[CART_PAT_MAX];
    char hat[CART_PAT_MAX];
    char clap[CART_PAT_MAX];
    char bass[CART_PAT_MAX];
    char comp[CART_PAT_MAX];
    char bass_wob[CART_PAT_MAX];
    char comp_art[CART_PAT_MAX];
} UserViewBufs;

static UserCart g_users[USER_CART_MAX];
static int g_user_count;
static Cartridge g_user_view[USER_CART_MAX];
static UserViewBufs g_user_bufs[USER_CART_MAX];
static Engine g_export_saved_engine;

const char *cart_scale_name(ScaleId id) {
    static const char *N[SCALE_COUNT] = {
        "MAJOR", "MINOR", "DORIAN", "LYDIAN", "MIXOLYDIAN",
        "PHRYGIAN", "HARM MINOR", "PHRYG DOM", "MELODIC MIN"
    };
    if (id < 0 || id >= SCALE_COUNT) id = SCALE_MAJOR;
    return N[id];
}

static float clean_float(float v, float lo, float hi, float def) {
    if (!isfinite(v)) return def;
    return clampf(v, lo, hi);
}

static void clean_str_buf(char *buf, size_t cap) {
    if (cap == 0) return;
    buf[cap - 1] = '\0';
}

static void clean_pat_buf(char *buf, size_t cap, const char *fallback) {
    clean_str_buf(buf, cap);
    if (!buf[0] && fallback) snprintf(buf, cap, "%s", fallback);
    for (size_t i = 0; buf[i]; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c < 32 || c > 126) buf[i] = '.';
    }
}

static void format_user_code(char out[CART_CODE_MAX], int slot_one_based) {
    int c = slot_one_based < 1 ? 1 : (slot_one_based > 99 ? 99 : slot_one_based);
    snprintf(out, CART_CODE_MAX, "U%d", c);
}

static void sanitize_user_cart(UserCart *u, int slot_idx) {
    clean_str_buf(u->name, sizeof(u->name));
    clean_str_buf(u->code, sizeof(u->code));
    if (!u->code[0]) format_user_code(u->code, slot_idx + 1);
    if (!u->name[0]) snprintf(u->name, sizeof(u->name), "USER %s", u->code);

    clean_pat_buf(u->kick,     sizeof(u->kick),     "................");
    clean_pat_buf(u->snare,    sizeof(u->snare),    "................");
    clean_pat_buf(u->hat,      sizeof(u->hat),      "................");
    clean_pat_buf(u->clap,     sizeof(u->clap),     "................");
    clean_pat_buf(u->bass,     sizeof(u->bass),     "................");
    clean_pat_buf(u->comp,     sizeof(u->comp),     "................");
    clean_pat_buf(u->bass_wob, sizeof(u->bass_wob), "................");
    clean_pat_buf(u->comp_art, sizeof(u->comp_art), "................");

    u->bpm   = clean_float(u->bpm,   60.0f, 200.0f, 120.0f);
    u->swing = clean_float(u->swing, 0.50f, 0.72f,  0.54f);
    if ((int)u->synth < 0 || (int)u->synth >= SYNTH_COUNT) u->synth = SYNTH_JUNO;
    if ((int)u->scale_id < 0 || (int)u->scale_id >= SCALE_COUNT) u->scale_id = SCALE_MAJOR;

    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 4; c++) {
            if (u->prog[r][c] < -14 || u->prog[r][c] > 14) u->prog[r][c] = 0;
        }
    }
    for (int i = 0; i < 8; i++) {
        if (u->arp[i] < -1 || u->arp[i] > 14) u->arp[i] = -1;
    }

    u->chord_decay     = clean_float(u->chord_decay,     0.15f, 10.0f, 2.5f);
    u->chord_bright    = clean_float(u->chord_bright,    0.05f, 1.2f,  0.55f);
    u->bass_decay      = clean_float(u->bass_decay,      0.15f, 10.0f, 4.0f);
    u->bass_res        = clean_float(u->bass_res,        0.0f,  0.95f, 0.30f);
    u->bass_env        = clean_float(u->bass_env,        0.0f,  3000.0f, 780.0f);
    u->bass_glide      = clean_float(u->bass_glide,      1.0f,  100.0f, 40.0f);
    u->pulse_beats     = clean_float(u->pulse_beats,     0.0f,  16.0f, 0.0f);
    u->pulse_depth     = clean_float(u->pulse_depth,     0.0f,  1.0f,  0.0f);
    if (u->bars_per_chord < -1 || u->bars_per_chord > 16) u->bars_per_chord = 1;
    u->space           = clean_float(u->space,           0.0f,  1.0f,  0.25f);
    if (u->bass_style < 0 || u->bass_style >= BASS_STYLE_COUNT) u->bass_style = BASS_CLASSIC;
    u->wobble_rate     = clean_float(u->wobble_rate,     0.0f,  12.0f, 0.0f);
    u->vinyl_dust      = clean_float(u->vinyl_dust,      0.0f,  0.5f,  0.0f);
    u->vinyl_hiss      = clean_float(u->vinyl_hiss,      0.0f,  0.02f, 0.0f);
    u->vinyl_rate      = clean_float(u->vinyl_rate,      0.0f,  0.01f, 0.0f);
    u->bass_fenv_pb    = clean_float(u->bass_fenv_pb,    1.0f,  25.0f, 6.0f);
    u->bass_fenv_band  = clean_float(u->bass_fenv_band,  1.0f,  25.0f, 7.0f);
    u->bed_thick       = clean_float(u->bed_thick,       0.2f,  2.5f,  1.0f);
    u->bed_detune      = clean_float(u->bed_detune,      0.0f,  0.02f, 0.0f);
    u->kick_life       = clean_float(u->kick_life,       0.08f, 1.0f,  0.36f);
    u->snare_life      = clean_float(u->snare_life,      0.08f, 0.8f,  0.24f);
    u->hat_closed_life = clean_float(u->hat_closed_life, 0.02f, 0.5f,  0.075f);
    u->kick_duck       = clean_float(u->kick_duck,       0.0f,  1.0f,  0.88f);
    u->kick_fsub       = clean_float(u->kick_fsub,       25.0f, 90.0f, 45.0f);
    u->snare_cut       = clean_float(u->snare_cut,       600.0f, 8000.0f, 3400.0f);
    u->hat_soft_gain   = clean_float(u->hat_soft_gain,   0.0f,  1.0f,  0.0f);

    u->mix_drums       = clean_float(u->mix_drums,       0.0f,  2.0f,  1.0f);
    u->mix_bass        = clean_float(u->mix_bass,        0.0f,  2.0f,  1.0f);
    u->mix_chords      = clean_float(u->mix_chords,      0.0f,  2.0f,  1.0f);
    u->mix_lead        = clean_float(u->mix_lead,        0.0f,  2.0f,  1.0f);
    if (u->chord_feel >= CHORD_FEEL_COUNT) u->chord_feel = 0;
    if (u->fill_mode >= FILL_MODE_COUNT) u->fill_mode = 0;
    if (u->fill_interval >= FILL_INT_COUNT) u->fill_interval = 0;
    if (u->drop_style >= IMPACT_COUNT) u->drop_style = 0;
    if (u->song_form >= SONG_FORM_COUNT) u->song_form = 0;
    if (u->kit_extra >= KIT_EXTRA_COUNT) u->kit_extra = 0;
    if (u->chord_timbre >= CHORD_TIMBRE_COUNT) u->chord_timbre = 0;
    u->ghost_busy      = u->ghost_busy ? 1 : 0;
    u->echo_send       = clean_float(u->echo_send,       0.0f,  1.0f,  0.0f);
    u->master_drive    = clean_float(u->master_drive,    0.0f,  1.0f,  0.0f);
}

/* Fill the playable Cartridge view for user slot i (caller holds lock_audio or is in init).
 * Copies strings into dedicated audio-owned snapshot buffers so UI edits cannot race pat_at(). */
static void rebuild_user_view(int i) {
    if (i < 0 || i >= g_user_count) return;
    const UserCart *u = &g_users[i];
    UserViewBufs *b = &g_user_bufs[i];
    Cartridge *c = &g_user_view[i];

    memcpy(b->name,     u->name,     sizeof(b->name));
    memcpy(b->code,     u->code,     sizeof(b->code));
    memcpy(b->kick,     u->kick,     sizeof(b->kick));
    memcpy(b->snare,    u->snare,    sizeof(b->snare));
    memcpy(b->hat,      u->hat,      sizeof(b->hat));
    memcpy(b->clap,     u->clap,     sizeof(b->clap));
    memcpy(b->bass,     u->bass,     sizeof(b->bass));
    memcpy(b->comp,     u->comp,     sizeof(b->comp));
    memcpy(b->bass_wob, u->bass_wob, sizeof(b->bass_wob));
    memcpy(b->comp_art, u->comp_art, sizeof(b->comp_art));

    c->name = b->name;
    c->code = b->code;
    c->kick = b->kick;
    c->snare = b->snare;
    c->hat = b->hat;
    c->clap = b->clap;
    c->bass = b->bass;
    c->comp = b->comp;
    c->bass_wob = b->bass_wob;
    c->comp_art = b->comp_art;
    memcpy(c->prog, u->prog, sizeof(c->prog));
    memcpy(c->arp, u->arp, sizeof(c->arp));

#define COPY_TO_VIEW(type, field) c->field = u->field;
    CART_HEAD_SCALARS(COPY_TO_VIEW)
    CART_TONE_SCALARS(COPY_TO_VIEW)
    CART_MIX_SCALARS(COPY_TO_VIEW)
#undef COPY_TO_VIEW
}

static void rebuild_all_views(void) {
    for (int i = 0; i < g_user_count; i++) rebuild_user_view(i);
}

static void copy_cart_to_user(UserCart *dst, const Cartridge *src, const char *name, const char *code) {
    memset(dst, 0, sizeof(*dst));
    snprintf(dst->name, sizeof(dst->name), "%s", name ? name : src->name);
    snprintf(dst->code, sizeof(dst->code), "%s", code ? code : src->code);
    snprintf(dst->kick, sizeof(dst->kick), "%s", src->kick ? src->kick : "");
    snprintf(dst->snare, sizeof(dst->snare), "%s", src->snare ? src->snare : "");
    snprintf(dst->hat, sizeof(dst->hat), "%s", src->hat ? src->hat : "");
    snprintf(dst->clap, sizeof(dst->clap), "%s", src->clap ? src->clap : "");
    snprintf(dst->bass, sizeof(dst->bass), "%s", src->bass ? src->bass : "");
    snprintf(dst->comp, sizeof(dst->comp), "%s", src->comp ? src->comp : "");
    memcpy(dst->prog, src->prog, sizeof(dst->prog));
    memcpy(dst->arp, src->arp, sizeof(dst->arp));

#define COPY_TO_USER(type, field) dst->field = src->field;
    CART_HEAD_SCALARS(COPY_TO_USER)
    CART_TONE_SCALARS(COPY_TO_USER)
    CART_MIX_SCALARS(COPY_TO_USER)
#undef COPY_TO_USER

    if (src->bass_wob && src->bass_wob[0]) {
        snprintf(dst->bass_wob, sizeof(dst->bass_wob), "%s", src->bass_wob);
    } else {
        int blen = (int)strlen(dst->bass);
        if (blen < 16) blen = 16;
        if (blen >= CART_PAT_MAX) blen = CART_PAT_MAX - 1;
        memset(dst->bass_wob, '.', (size_t)blen);
        dst->bass_wob[blen] = '\0';
    }
    if (src->comp_art && src->comp_art[0]) {
        snprintf(dst->comp_art, sizeof(dst->comp_art), "%s", src->comp_art);
    } else {
        int clen = (int)strlen(dst->comp);
        if (clen < 16) clen = 16;
        if (clen >= CART_PAT_MAX) clen = CART_PAT_MAX - 1;
        memset(dst->comp_art, '.', (size_t)clen);
        dst->comp_art[clen] = '\0';
    }
}

static void path_pref(char *out, size_t n) {
    char *p = SDL_GetPrefPath("jammr", "jammr");
    if (p) {
        snprintf(out, n, "%scarts.dat", p);
        SDL_free(p);
    } else {
        out[0] = '\0';
    }
}

static void path_fallback(char *out, size_t n) {
    snprintf(out, n, "userdata/carts.dat");
}

static void make_dir_portable(const char *dir) {
#ifdef _WIN32
    mkdir(dir);
#else
    mkdir(dir, 0755);
#endif
}

static bool write_atomic_file(const char *path, const void *hdr, size_t hdr_sz,
                              const void *body, size_t body_sz) {
    char tmp[1056];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = true;
    if (hdr && hdr_sz > 0 && fwrite(hdr, 1, hdr_sz, f) != hdr_sz) ok = false;
    if (ok && body && body_sz > 0 && fwrite(body, 1, body_sz, f) != body_sz) ok = false;
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        remove(tmp);
        return false;
    }
#ifdef _WIN32
    remove(path);
#endif
    if (rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

static bool cart_store_save(void) {
    const char *override_p = SDL_getenv("JAMMR_CARTS_PATH");
    if (!override_p && SDL_getenv("JAMMR_OFFLINE")) {
        /* Headless --verify runs isolated in-memory unless an explicit test path is set. */
        return true;
    }

    uint32_t hdr[3];
    hdr[0] = CART_FILE_MAGIC;
    hdr[1] = CART_FILE_VER;
    hdr[2] = (uint32_t)g_user_count;
    size_t body_sz = (size_t)g_user_count * sizeof(UserCart);

    if (override_p && override_p[0]) {
        return write_atomic_file(override_p, hdr, sizeof(hdr), g_users, body_sz);
    }

    char path[1024];
    path_pref(path, sizeof(path));
    if (path[0] && write_atomic_file(path, hdr, sizeof(hdr), g_users, body_sz)) {
        return true;
    }
    path_fallback(path, sizeof(path));
    make_dir_portable("userdata");
    return write_atomic_file(path, hdr, sizeof(hdr), g_users, body_sz);
}

static bool cart_store_load(void) {
    const char *override_p = SDL_getenv("JAMMR_CARTS_PATH");
    if (!override_p && SDL_getenv("JAMMR_OFFLINE")) {
        g_user_count = 0;
        return true;
    }

    char path[1024];
    FILE *f = NULL;
    if (override_p && override_p[0]) {
        f = fopen(override_p, "rb");
    } else {
        path_pref(path, sizeof(path));
        f = path[0] ? fopen(path, "rb") : NULL;
        if (!f) {
            path_fallback(path, sizeof(path));
            f = fopen(path, "rb");
        }
    }
    if (!f) return false;
    uint32_t magic = 0, ver = 0;
    int32_t count = 0;
    if (fread(&magic, 4, 1, f) != 1 || fread(&ver, 4, 1, f) != 1 || fread(&count, 4, 1, f) != 1) {
        fclose(f);
        return false;
    }
    if ((magic != CART_FILE_MAGIC && magic != CART_FILE_MAGIC_LEG1 && magic != CART_FILE_MAGIC_LEG2) ||
        (ver < 2 || ver > CART_FILE_VER) || count < 0 || count > USER_CART_MAX) {
        fclose(f);
        return false;
    }
    g_user_count = 0;
    if (count > 0) {
        if (ver == CART_FILE_VER) {
            if (fread(g_users, sizeof(UserCart), (size_t)count, f) != (size_t)count) {
                fclose(f);
                g_user_count = 0;
                return false;
            }
        } else if (ver == 5) {
            for (int i = 0; i < count; i++) {
                UserCartV5 old_u;
                if (fread(&old_u, sizeof(old_u), 1, f) != 1) {
                    fclose(f);
                    g_user_count = 0;
                    return false;
                }
                memset(&g_users[i], 0, sizeof(UserCart));
                memcpy(&g_users[i], &old_u.base, sizeof(old_u.base));
                memcpy(g_users[i].bass_wob, old_u.bass_wob, sizeof(old_u.bass_wob));
                memcpy(g_users[i].comp_art, old_u.comp_art, sizeof(old_u.comp_art));
                g_users[i].mix_drums = old_u.mix_drums;
                g_users[i].mix_bass = old_u.mix_bass;
                g_users[i].mix_chords = old_u.mix_chords;
                g_users[i].mix_lead = old_u.mix_lead;
                g_users[i].chord_feel = old_u.chord_feel;
                g_users[i].fill_mode = old_u.fill_mode;
                g_users[i].fill_interval = old_u.fill_interval;
            }
        } else if (ver == 4) {
            for (int i = 0; i < count; i++) {
                UserCartV4 old_u;
                if (fread(&old_u, sizeof(old_u), 1, f) != 1) {
                    fclose(f);
                    g_user_count = 0;
                    return false;
                }
                memset(&g_users[i], 0, sizeof(UserCart));
                memcpy(&g_users[i], &old_u.base, sizeof(old_u.base));
                memcpy(g_users[i].bass_wob, old_u.bass_wob, sizeof(old_u.bass_wob));
                int clen = (int)strlen(g_users[i].comp);
                if (clen < 16) clen = 16;
                if (clen >= CART_PAT_MAX) clen = CART_PAT_MAX - 1;
                memset(g_users[i].comp_art, '.', (size_t)clen);
                g_users[i].comp_art[clen] = '\0';
                g_users[i].mix_drums = old_u.mix_drums;
                g_users[i].mix_bass = old_u.mix_bass;
                g_users[i].mix_chords = old_u.mix_chords;
                g_users[i].mix_lead = old_u.mix_lead;
                g_users[i].chord_feel = old_u.chord_feel;
                g_users[i].fill_mode = old_u.fill_mode;
                g_users[i].fill_interval = old_u.fill_interval;
            }
        } else if (ver == 3) {
            for (int i = 0; i < count; i++) {
                UserCartV3 old_u;
                if (fread(&old_u, sizeof(old_u), 1, f) != 1) {
                    fclose(f);
                    g_user_count = 0;
                    return false;
                }
                memset(&g_users[i], 0, sizeof(UserCart));
                memcpy(&g_users[i], &old_u.base, sizeof(old_u.base));
                memcpy(g_users[i].bass_wob, old_u.bass_wob, sizeof(old_u.bass_wob));
                int clen = (int)strlen(g_users[i].comp);
                if (clen < 16) clen = 16;
                if (clen >= CART_PAT_MAX) clen = CART_PAT_MAX - 1;
                memset(g_users[i].comp_art, '.', (size_t)clen);
                g_users[i].comp_art[clen] = '\0';
                g_users[i].mix_drums = old_u.mix_drums;
                g_users[i].mix_bass = old_u.mix_bass;
                g_users[i].mix_chords = old_u.mix_chords;
                g_users[i].mix_lead = old_u.mix_lead;
                g_users[i].chord_feel = old_u.chord_feel;
                g_users[i].fill_mode = FILL_AUTO;
                g_users[i].fill_interval = FILL_INT_4_8;
            }
        } else {
            for (int i = 0; i < count; i++) {
                UserCartV2 old_u;
                if (fread(&old_u, sizeof(old_u), 1, f) != 1) {
                    fclose(f);
                    g_user_count = 0;
                    return false;
                }
                memset(&g_users[i], 0, sizeof(UserCart));
                memcpy(&g_users[i], &old_u, sizeof(old_u));
                int blen = (int)strlen(g_users[i].bass);
                if (blen < 16) blen = 16;
                if (blen >= CART_PAT_MAX) blen = CART_PAT_MAX - 1;
                memset(g_users[i].bass_wob, '.', (size_t)blen);
                g_users[i].bass_wob[blen] = '\0';
                int clen = (int)strlen(g_users[i].comp);
                if (clen < 16) clen = 16;
                if (clen >= CART_PAT_MAX) clen = CART_PAT_MAX - 1;
                memset(g_users[i].comp_art, '.', (size_t)clen);
                g_users[i].comp_art[clen] = '\0';
                g_users[i].mix_drums = 1.0f;
                g_users[i].mix_bass = 1.0f;
                g_users[i].mix_chords = 1.0f;
                g_users[i].mix_lead = 1.0f;
                g_users[i].chord_feel = 0;
                g_users[i].fill_mode = FILL_AUTO;
                g_users[i].fill_interval = FILL_INT_4_8;
            }
        }
        g_user_count = count;
        for (int i = 0; i < g_user_count; i++) sanitize_user_cart(&g_users[i], i);
    }
    fclose(f);
    rebuild_all_views();
    return true;
}

void cart_store_init(void) {
    g_user_count = 0;
    memset(g_users, 0, sizeof(g_users));
    memset(g_user_view, 0, sizeof(g_user_view));
    memset(g_user_bufs, 0, sizeof(g_user_bufs));
    cart_store_load();
}

void cart_store_shutdown(void) {
    cart_store_save();
}

int audio_cart_user_count(void) { return g_user_count; }

int audio_cart_count(void) { return VIBE_COUNT + g_user_count; }

bool audio_cart_is_user(CartId id) {
    return id >= VIBE_COUNT && id < VIBE_COUNT + g_user_count;
}

bool audio_cart_valid(CartId id) {
    if (id < 0) return false;
    if (id < VIBE_COUNT) return true;
    return id < VIBE_COUNT + g_user_count;
}

CartId audio_cart_at(int index) {
    int n = audio_cart_count();
    if (n <= 0) return 0;
    if (index < 0) index = 0;
    if (index >= n) index = n - 1;
    return (CartId)index; /* dense: presets then users */
}

int audio_cart_index(CartId id) {
    if (!audio_cart_valid(id)) return 0;
    return (int)id;
}

const Cartridge *cart_get(CartId id) {
    if (id < 0) id = 0;
    if (id < VIBE_COUNT) return &CARTS[id];
    int u = id - VIBE_COUNT;
    if (u < 0 || u >= g_user_count) return &CARTS[0];
    /* View is rebuilt on duplicate/edit/load — do not rebuild here (audio race). */
    if (!g_user_view[u].kick) rebuild_user_view(u);
    return &g_user_view[u];
}

const Cartridge *cart_active(void) {
    return cart_get(g.cart_id);
}

const char *audio_cart_name(CartId id) { return cart_get(id)->name; }
const char *audio_cart_code(CartId id) { return cart_get(id)->code; }
const char *audio_cart_tag(CartId id) { return audio_cart_is_user(id) ? "USER" : "CORE"; }
float audio_cart_bpm(CartId id) { return cart_get(id)->bpm; }
float audio_cart_swing(CartId id) { return cart_get(id)->swing; }
SynthEngine audio_cart_default_synth(CartId id) { return cart_get(id)->synth; }

void audio_set_cart(CartId id) {
    if (!audio_cart_valid(id)) id = 0;
    lock_audio();
    g.cart_id = id;
    const Cartridge *c = cart_get(id);
    g.bpm = c->bpm;
    g.swing = c->swing;
    g.engine = c->synth;
    g.pbass_style = -1;
    g.bass.wob_override = -1.0f;
    g.pbass.wob_override = -1.0f;
    g.chord_strum_flip = 0;
    g.seq_chord_root = -99;
    g.rand_fill_bar = -1;
    g.lead.active = false;
    g.seq.active = false;
    g.seq_arp.active = false;
    g.harm.active = false;
    if (!g.trk_has[DPAD_BASS] && !g.pbass_gate) g.player_bass_active = false;
    if (!g.trk_has[DPAD_CHORDS] && !(g.stab.gate && !g.stab.follow)) g.player_root = -1;
    cancel_drop();
    if (g.app) {
        g.app->bpm = g.bpm;
        g.app->swing_pct = g.swing;
        g.app->synth_engine = g.engine;
        g.app->cart_id = id;
    }
    if (g.playing && g.backing == BACKING_FULL && c->pulse_beats <= 0.0f) trigger_chord(g.chord_slot, 0.85f);
    unlock_audio();
}

CartId audio_cart_duplicate(CartId src) {
    if (!audio_cart_valid(src)) return CART_ID_NONE;
    if (g_user_count >= USER_CART_MAX) return CART_ID_NONE;
    const Cartridge *c = cart_get(src);
    UserCart *dst = &g_users[g_user_count];
    char name[CART_NAME_MAX];
    char code[CART_CODE_MAX];
    format_user_code(code, g_user_count + 1);
    snprintf(name, sizeof(name), "%s", c->name);
    if ((int)strlen(name) >= CART_NAME_MAX) name[CART_NAME_MAX - 1] = '\0';
    lock_audio();
    copy_cart_to_user(dst, c, name, code);
    int idx = g_user_count++;
    rebuild_user_view(idx);
    unlock_audio();
    cart_store_save();
    return (CartId)(VIBE_COUNT + idx);
}

CartId audio_cart_create_blank(void) {
    if (g_user_count >= USER_CART_MAX) return CART_ID_NONE;
    UserCart *dst = &g_users[g_user_count];
    char name[CART_NAME_MAX];
    char code[CART_CODE_MAX];
    int slot1 = g_user_count + 1;
    if (slot1 < 1) slot1 = 1;
    if (slot1 > 99) slot1 = 99;
    format_user_code(code, slot1);
    snprintf(name, sizeof(name), "NEW BEAT %d", slot1);
    lock_audio();
    copy_cart_to_user(dst, &CARTS[VIBE_HOUSE], name, code);
    snprintf(dst->kick,  sizeof(dst->kick),  "X...X...X...X...");
    snprintf(dst->snare, sizeof(dst->snare), "................");
    snprintf(dst->hat,   sizeof(dst->hat),   "..x...x...x...x.");
    snprintf(dst->clap,  sizeof(dst->clap),  "....X.......X...");
    snprintf(dst->bass,  sizeof(dst->bass),  "R.......r.......");
    snprintf(dst->bass_wob, sizeof(dst->bass_wob), "................");
    snprintf(dst->comp,  sizeof(dst->comp),  "C.......C.......");
    snprintf(dst->comp_art, sizeof(dst->comp_art), "................");
    dst->bpm = 120.0f;
    dst->swing = 0.54f;
    dst->synth = SYNTH_JUNO;
    dst->scale_id = SCALE_MINOR;
    int def_prog[2][4] = {{0, 5, 3, 4}, {0, 5, 2, 6}};
    memcpy(dst->prog, def_prog, sizeof(dst->prog));
    int def_arp[8] = {0, 2, 4, 7, 4, 2, 0, -1};
    memcpy(dst->arp, def_arp, sizeof(dst->arp));
    dst->late_chord_hit = false;
    dst->soft_drop = false;
    dst->mix_chords = 1.15f;
    int idx = g_user_count++;
    rebuild_user_view(idx);
    unlock_audio();
    cart_store_save();
    return (CartId)(VIBE_COUNT + idx);
}

bool audio_cart_copy_into(CartId dst_id, CartId src_id) {
    if (!audio_cart_is_user(dst_id) || !audio_cart_valid(src_id)) return false;
    if (dst_id == src_id) return true;
    int u = dst_id - VIBE_COUNT;
    char keep_name[CART_NAME_MAX];
    char keep_code[CART_CODE_MAX];
    snprintf(keep_name, sizeof(keep_name), "%s", g_users[u].name);
    snprintf(keep_code, sizeof(keep_code), "%s", g_users[u].code);
    const Cartridge *src = cart_get(src_id);
    lock_audio();
    copy_cart_to_user(&g_users[u], src, keep_name, keep_code);
    rebuild_user_view(u);
    if (g.cart_id == dst_id) {
        const Cartridge *c = cart_get(dst_id);
        g.bpm = c->bpm;
        g.swing = c->swing;
        g.engine = c->synth;
        if (g.app) {
            g.app->bpm = g.bpm;
            g.app->swing_pct = g.swing;
            g.app->synth_engine = g.engine;
        }
    }
    unlock_audio();
    cart_store_save();
    return true;
}

bool audio_cart_delete(CartId id) {
    if (!audio_cart_is_user(id)) return false;
    int u = id - VIBE_COUNT;
    if (u < 0 || u >= g_user_count) return false;
    bool deleted_active = false;
    lock_audio();
    for (int i = u; i < g_user_count - 1; i++) {
        g_users[i] = g_users[i + 1];
    }
    g_user_count--;
    for (int i = 0; i < g_user_count; i++) {
        format_user_code(g_users[i].code, i + 1);
    }
    rebuild_all_views();
    if (g.cart_id == id) {
        g.cart_id = 0;
        deleted_active = true;
    } else if (g.cart_id > id) {
        g.cart_id--;
        if (g.app) g.app->cart_id = g.cart_id;
    }
    unlock_audio();
    if (deleted_active) {
        audio_set_cart(0);
        if (g.app) g.app->cart_id = 0;
    }
    cart_store_save();
    return true;
}

bool audio_cart_move(CartId id, int dir, CartId *new_id_out) {
    if (!audio_cart_is_user(id) || (dir != -1 && dir != 1)) return false;
    int u = id - VIBE_COUNT;
    int dst = u + dir;
    if (dst < 0 || dst >= g_user_count) return false;
    CartId dst_id = (CartId)(VIBE_COUNT + dst);

    lock_audio();
    UserCart tmp = g_users[u];
    g_users[u] = g_users[dst];
    g_users[dst] = tmp;
    for (int i = 0; i < g_user_count; i++) {
        format_user_code(g_users[i].code, i + 1);
    }
    rebuild_all_views();
    if (g.cart_id == id) g.cart_id = dst_id;
    else if (g.cart_id == dst_id) g.cart_id = id;
    if (g.app) g.app->cart_id = g.cart_id;
    unlock_audio();

    cart_store_save();
    if (new_id_out) *new_id_out = dst_id;
    return true;
}

static void resolve_export_dir(char *out, size_t n) {
    const char *env_dir = SDL_getenv("JAMMR_EXPORT_DIR");
    if (env_dir && env_dir[0]) {
        snprintf(out, n, "%s", env_dir);
        make_dir_portable(out);
        return;
    }
    FILE *probe = fopen("jammr.gptk", "rb");
    if (!probe) probe = fopen("assets/Display.ttf", "rb");
    if (probe) {
        fclose(probe);
        snprintf(out, n, "exports");
        make_dir_portable(out);
        return;
    }
    char *pref = SDL_GetPrefPath("jammr", "jammr");
    if (pref) {
        snprintf(out, n, "%sexports", pref);
        SDL_free(pref);
        make_dir_portable(out);
        return;
    }
    snprintf(out, n, "exports");
    make_dir_portable(out);
}

static void slugify_cart_name(const char *name, const char *code, char *out, size_t n) {
    char slug[32];
    size_t w = 0;
    for (size_t i = 0; name && name[i] && w + 1 < sizeof(slug); i++) {
        unsigned char c = (unsigned char)name[i];
        if (isalnum(c)) slug[w++] = (char)tolower(c);
        else if (w > 0 && slug[w - 1] != '_') slug[w++] = '_';
    }
    while (w > 0 && slug[w - 1] == '_') w--;
    slug[w] = '\0';
    if (!slug[0]) snprintf(slug, sizeof(slug), "cart");
    snprintf(out, n, "%s_%s", code && code[0] ? code : "00", slug);
}

bool audio_cart_export_file(CartId id, char *out_path, int out_n) {
    if (!audio_cart_valid(id)) return false;
    char dir[512], slug[48], path[640];
    resolve_export_dir(dir, sizeof(dir));
    const Cartridge *c = cart_get(id);
    slugify_cart_name(c->name, c->code, slug, sizeof(slug));
    snprintf(path, sizeof(path), "%s/%s.cart", dir, slug);

    UserCart u;
    copy_cart_to_user(&u, c, c->name, c->code);
    sanitize_user_cart(&u, 0);

    uint32_t hdr[2] = {CART_SINGLE_MAGIC, CART_FILE_VER};
    if (!write_atomic_file(path, hdr, sizeof(hdr), &u, sizeof(u))) return false;
    if (out_path && out_n > 0) snprintf(out_path, (size_t)out_n, "%s", path);
    return true;
}

CartId audio_cart_import_file(const char *path) {
    if (!path || !path[0] || g_user_count >= USER_CART_MAX) return CART_ID_NONE;
    FILE *f = fopen(path, "rb");
    if (!f) return CART_ID_NONE;
    uint32_t hdr[2] = {0, 0};
    UserCart u;
    bool ok = (fread(hdr, sizeof(hdr), 1, f) == 1) &&
              ((hdr[0] == CART_SINGLE_MAGIC || hdr[0] == CART_SINGLE_MAGIC_LEG1 || hdr[0] == CART_SINGLE_MAGIC_LEG2) &&
               hdr[1] == CART_FILE_VER) &&
              (fread(&u, sizeof(u), 1, f) == 1);
    fclose(f);
    if (!ok) return CART_ID_NONE;

    int idx = g_user_count;
    format_user_code(u.code, idx + 1);
    sanitize_user_cart(&u, idx);

    lock_audio();
    g_users[idx] = u;
    g_user_count++;
    rebuild_user_view(idx);
    unlock_audio();
    cart_store_save();
    return (CartId)(VIBE_COUNT + idx);
}

int audio_cart_import_dir_scan(char *last_name, int name_n) {
#ifdef _WIN32
    (void)last_name;
    (void)name_n;
    return 0;
#else
    char dir_path[512];
    resolve_export_dir(dir_path, sizeof(dir_path));
    DIR *d = opendir(dir_path);
    if (!d) return 0;
    int imported = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && g_user_count < USER_CART_MAX) {
        const char *fn = ent->d_name;
        size_t fl = strlen(fn);
        if (fl < 6 || strcmp(fn + fl - 5, ".cart") != 0) continue;
        char full[768];
        snprintf(full, sizeof(full), "%s/%s", dir_path, fn);
        FILE *f = fopen(full, "rb");
        if (!f) continue;
        uint32_t hdr[2] = {0, 0};
        UserCart peek;
        bool valid = (fread(hdr, sizeof(hdr), 1, f) == 1) &&
                     ((hdr[0] == CART_SINGLE_MAGIC || hdr[0] == CART_SINGLE_MAGIC_LEG1 || hdr[0] == CART_SINGLE_MAGIC_LEG2) &&
                      hdr[1] == CART_FILE_VER) &&
                     (fread(&peek, sizeof(peek), 1, f) == 1);
        fclose(f);
        if (!valid) continue;
        clean_str_buf(peek.name, sizeof(peek.name));
        bool exists = false;
        for (int i = 0; i < g_user_count; i++) {
            if (strcmp(g_users[i].name, peek.name) == 0) { exists = true; break; }
        }
        if (exists) continue;
        CartId cid = audio_cart_import_file(full);
        if (cid >= 0) {
            imported++;
            if (last_name && name_n > 0) snprintf(last_name, (size_t)name_n, "%s", audio_cart_name(cid));
        }
    }
    closedir(d);
    return imported;
#endif
}

static void put_u16_le(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32_le(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

bool audio_cart_export_wav(CartId id, char *out_path, int out_n) {
    if (!audio_cart_valid(id)) return false;
    char dir[512], slug[48], path[640], tmp[672];
    resolve_export_dir(dir, sizeof(dir));
    const Cartridge *c = cart_get(id);
    slugify_cart_name(c->name, c->code, slug, sizeof(slug));
    snprintf(path, sizeof(path), "%s/%s.wav", dir, slug);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    float bpm = clampf(c->bpm, 60.0f, 200.0f);
    int total_frames = (int)llround((16.0 * 60.0 / (double)bpm) * (double)SAMPLE_RATE);
    if (total_frames < SAMPLE_RATE) total_frames = SAMPLE_RATE;

    FILE *f = fopen(tmp, "wb");
    if (!f) return false;

    uint32_t data_bytes = (uint32_t)total_frames * 4u;
    uint8_t whdr[44];
    memcpy(whdr + 0, "RIFF", 4);
    put_u32_le(whdr + 4, 36u + data_bytes);
    memcpy(whdr + 8, "WAVEfmt ", 8);
    put_u32_le(whdr + 16, 16u);
    put_u16_le(whdr + 20, 1u); /* PCM */
    put_u16_le(whdr + 22, 2u); /* stereo */
    put_u32_le(whdr + 24, (uint32_t)SAMPLE_RATE);
    put_u32_le(whdr + 28, (uint32_t)(SAMPLE_RATE * 4));
    put_u16_le(whdr + 32, 4u);
    put_u16_le(whdr + 34, 16u);
    memcpy(whdr + 36, "data", 4);
    put_u32_le(whdr + 40, data_bytes);

    bool ok = (fwrite(whdr, sizeof(whdr), 1, f) == 1);

    lock_audio();
    g_export_saved_engine = g;
    SDL_AudioDeviceID saved_dev = g.dev;
    MusicKey cur_key = g.key;

    memset(&g, 0, sizeof(g));
    g.dev = saved_dev;
    g.rng = 0xCAFEBABEu;
    g.cart_id = id;
    g.engine = c->synth;
    g.key = cur_key;
    g.backing = BACKING_FULL;
    g.bpm = bpm;
    g.swing = c->swing;
    g.master_vol = 1.0f;
    g.loop_steps = LOOP_STEPS;
    g.dpad_degree = -1;
    g.last_step = -1;
    g.smooth_filter = 0.15f;
    g.tape_speed = 1.0f;
    g.tape_fade = 1.0f;
    g.pitch_mul = 1.0f;
    g.gate_env = 1.0f;
    g.lead.echo_amt = g.harm.echo_amt = -1.0f;
    g.pbass.echo_amt = -1.0f;
    g.pbass.wob_override = -1.0f;
    g.bass.wob_override = -1.0f;
    g.seq_chord_root = -99;
    g.rand_fill_bar = -1;
    g.rand_fill_pick = FILL_CLUB_ROLL;
    g.player_root = -1;
    g.pbass_style = -1;
    g.rec_track = -1;
    g.rec_pad = -1;
    for (int t = 0; t < LOOPTRK_COUNT; t++) {
        for (int s = 0; s < LOOP_STEPS_MAX; s++) g.trk[t][s].idx = -1;
    }
    g.playing = true;

    float fbuf[1024 * 2];
    uint8_t pbuf[1024 * 4];
    int rem = total_frames;
    while (rem > 0 && ok) {
        int chunk = rem > 1024 ? 1024 : rem;
        render_engine_frames(fbuf, chunk);
        for (int i = 0; i < chunk * 2; i++) {
            float s = clampf(fbuf[i], -1.0f, 1.0f);
            int32_t q = (int32_t)lrintf(s * 32767.0f);
            if (q < -32768) q = -32768;
            if (q > 32767) q = 32767;
            put_u16_le(pbuf + i * 2, (uint16_t)(int16_t)q);
        }
        if (fwrite(pbuf, (size_t)(chunk * 4), 1, f) != 1) ok = false;
        rem -= chunk;
    }

    g = g_export_saved_engine;
    unlock_audio();

    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        remove(tmp);
        return false;
    }
#ifdef _WIN32
    remove(path);
#endif
    if (rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    if (out_path && out_n > 0) snprintf(out_path, (size_t)out_n, "%s", path);
    return true;
}

UserCart *audio_cart_user_mutable(CartId id) {
    if (!audio_cart_is_user(id)) return NULL;
    int u = id - VIBE_COUNT;
    if (u < 0 || u >= g_user_count) return NULL;
    return &g_users[u];
}

void audio_cart_sync_live(CartId id, bool save_disk) {
    if (!audio_cart_is_user(id)) return;
    int u = id - VIBE_COUNT;
    lock_audio();
    rebuild_user_view(u);
    if (g.cart_id == id) {
        const Cartridge *c = cart_get(id);
        g.bpm = c->bpm;
        g.swing = c->swing;
        g.engine = c->synth;
        if (g.app) {
            g.app->bpm = g.bpm;
            g.app->swing_pct = g.swing;
            g.app->synth_engine = g.engine;
        }
    }
    unlock_audio();
    if (save_disk) cart_store_save();
}

void audio_cart_notify_edited(CartId id) {
    audio_cart_sync_live(id, true);
}
