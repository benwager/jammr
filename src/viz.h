#ifndef JAMMR_VIZ_H
#define JAMMR_VIZ_H

#include "common.h"
#include <SDL.h>

/* Panel layout (640x480 logical) */
#define DISP_X 16
#define DISP_Y 40
#define DISP_W 608
#define DISP_H 190

/* Control panel columns sit symmetrically between the display seam (238) and footer seam (448). */
#define RING_CX 109
#define RING_CY 354
#define RING_R  56

/* Shoulders: sculpted 2x2 bumper/trigger bay centered at x=320 — L1 R1 / L2 R2 */
#define FKEY_X   230
#define FKEY_Y   280
#define FKEY_W   86
#define FKEY_H   68
#define FKEY_GAP 8

/* Face pads: symmetric circular well at x=531 with RG35XX diamond — X top, Y left, A right, B bottom */
#define PAD_CX  531
#define PAD_CY  354
#define PAD_W   52
#define PAD_H   40
#define PAD_DX  50
#define PAD_DY  49

int viz_init(SDL_Renderer *r, const char *asset_dir);
void viz_shutdown(void);

void viz_update(float dt, const AppState *app);
void viz_draw(SDL_Renderer *r, const AppState *app, const InputState *in);

/* Desktop mouse hit-testing */
int viz_hit_test_wheel(int mx, int my);   /* -1 or D-pad degree 0..7 */
int viz_hit_test_drum(int mx, int my);    /* -1 or PadId */
int viz_hit_test_fx(int mx, int my);      /* -1 or 0=L1, 1=L2, 2=R1, 3=R2 */
int viz_hit_test_menu(const AppState *app, int mx, int my); /* -1, a MenuItem, or MENU_COUNT for the value well */
int viz_hit_test_clear(int mx, int my);   /* -1 or LoopPart, while the clear list is open */
int viz_hit_test_header(const AppState *app, int mx, int my); /* -1, 0=cart, 1=key, 2=backing, 3=synth, 4=looper, 5=bpm */
int viz_hit_test_play_footer(int mx, int my); /* -1, 0=SELECT, 1=START, 2=MENU */

#endif
