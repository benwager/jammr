#ifndef JAMMR_VIZ_INTERNAL_H
#define JAMMR_VIZ_INTERNAL_H

/* Private to the viz modules. */

#include "viz.h"
#include "audio.h"

#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef enum {
    F_HERO = 0,
    F_BRAND,
    F_VALUE,
    F_LCD_L,
    F_LCD,
    F_LCD_S,
    F_KEY,
    F_KEY_S,
    F_SILK,
    F_PAD,
    F_COUNT
} FontId;

extern const SDL_Color C_CHASSIS;
extern const SDL_Color C_CHASSIS_HI;
extern const SDL_Color C_CHASSIS_LO;
extern const SDL_Color C_SEAM;
extern const SDL_Color C_INK;
extern const SDL_Color C_INK_DIM;
extern const SDL_Color C_BEZEL;
extern const SDL_Color C_SCREEN;
extern const SDL_Color C_BONE;
extern const SDL_Color C_LCD_DIM;
extern const SDL_Color C_LCD_FAINT;
extern const SDL_Color C_ORANGE;
extern const SDL_Color C_GRAPHITE;
extern const SDL_Color C_GRAPHITE_HI;
extern const SDL_Color C_OCHRE;
extern const SDL_Color C_CHALK;
extern const SDL_Color C_KEYCAP;
extern const SDL_Color C_SHADOW;
extern const SDL_Color C_LED_OFF;

extern float g_t;

SDL_Color mix(SDL_Color a, SDL_Color b, float t);
void set_col(SDL_Renderer *r, SDL_Color c, Uint8 a);
void rect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c, Uint8 a);
void frame(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c, Uint8 a);
void hline(SDL_Renderer *r, int x0, int x1, int y, SDL_Color c, Uint8 a);
void cap(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c);
void dot(SDL_Renderer *r, int cx, int cy, int rad, SDL_Color c);
int text(SDL_Renderer *r, FontId f, const char *s, int x, int y, SDL_Color c, int align);
int text_vcenter(SDL_Renderer *r, FontId f, const char *s, int x, int cy, SDL_Color c, int halign);
int text_measure_w(SDL_Renderer *r, FontId f, const char *s);

void key_rect(int deg, SDL_Rect *out);
void pad_rect(PadId id, SDL_Rect *out);
void fkey_rect(int idx, SDL_Rect *out);


/* LCD content rect inside the bezel */
#define SCR_X (DISP_X + 6)
#define SCR_Y (DISP_Y + 6)
#define SCR_W (DISP_W - 12)
#define SCR_H (DISP_H - 12)
#define MENU_INDEX_W 168
#define MENU_ROW_Y (SCR_Y + 23)
#define MENU_ROW_H 15
#define MENU_VISIBLE_ROWS 10
#define CLEAR_LIST_Y (SCR_Y + 28)
#define CLEAR_ROW_H  13

/* Play-mode LCD click bands. draw_display() uses the same anchors. */
#define PLAY_R1_Y0 50
#define PLAY_R1_Y1 70
#define PLAY_R2_Y0 70
#define PLAY_R2_Y1 92
#define PLAY_CART_X1 520   /* right of this is the BPM, not a control */
#define PLAY_SYNTH_X1 390
#define PLAY_KEY_X0 400
#define PLAY_KEY_X1 472
#define PLAY_BAND_X0 548
#define PLAY_LOOP_Y0 176
#define PLAY_LOOP_Y1 224
#define PLAY_KEY_ANCHOR 468
#define PLAY_SW_ANCHOR 544
#define PLAY_BAND_ANCHOR 610

void draw_display_frame(SDL_Renderer *r);
void draw_scanlines(SDL_Renderer *r);
void draw_loop_strip(SDL_Renderer *r, const AppState *app, int y, int h);

void draw_chassis(SDL_Renderer *r, const AppState *app);
void draw_chassis_surface(SDL_Renderer *r, int top_seam_y, int bot_seam_y);
void draw_display(SDL_Renderer *r, const AppState *app);
void draw_clear_menu_display(SDL_Renderer *r, const AppState *app);
void draw_cart_deck(SDL_Renderer *r, const AppState *app, const InputState *in);
void draw_cart_studio(SDL_Renderer *r, const AppState *app, const InputState *in);
void viz_draw_studio_beat(SDL_Renderer *r, const AppState *app);
void viz_draw_studio_harmony(SDL_Renderer *r, const AppState *app);
void viz_draw_studio_synth(SDL_Renderer *r, const AppState *app);
void viz_draw_studio_drums(SDL_Renderer *r, const AppState *app);
void viz_draw_studio_mix(SDL_Renderer *r, const AppState *app);
void draw_menu_display(SDL_Renderer *r, const AppState *app);
void draw_attract_display(SDL_Renderer *r, const AppState *app);
void draw_note_ring(SDL_Renderer *r, const AppState *app, const InputState *in, int held_deg);
void draw_fkeys(SDL_Renderer *r, const AppState *app, const InputState *in);
void draw_pads(SDL_Renderer *r, const AppState *app, const InputState *in);
void draw_footer(SDL_Renderer *r, const AppState *app);

#endif
