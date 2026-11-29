/* LCD bezel chrome shared by play / menu / attract screens. */
#include "viz_internal.h"

void draw_display_frame(SDL_Renderer *r) {
    rect(r, DISP_X - 1, DISP_Y - 1, DISP_W + 2, DISP_H + 2, C_SEAM, 255);
    rect(r, DISP_X, DISP_Y, DISP_W, DISP_H, C_BEZEL, 255);
    hline(r, DISP_X, DISP_X + DISP_W - 1, DISP_Y + DISP_H, C_CHASSIS_HI, 255);
    rect(r, SCR_X, SCR_Y, SCR_W, SCR_H, C_SCREEN, 255);
}

void draw_scanlines(SDL_Renderer *r) {
    for (int y = SCR_Y; y < SCR_Y + SCR_H; y += 2) {
        hline(r, SCR_X, SCR_X + SCR_W - 1, y, (SDL_Color){0, 0, 0, 255}, 46);
    }
}
