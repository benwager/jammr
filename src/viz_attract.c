/* Attract / idle LCD. */
#include "viz_internal.h"
#include "input.h"

void draw_attract_display(SDL_Renderer *r, const AppState *app) {
    draw_display_frame(r);
    float t = app->attract_t;
    int cx = SCR_X + SCR_W / 2;

    SDL_Point pts[150];
    for (int pass = 0; pass < 3; pass++) {
        for (int i = 0; i < 150; i++) {
            float fx = (float)i / 149.0f;
            float env = sinf(fx * PI_F);
            float pf = (float)pass;
            float s = sinf(fx * 18.0f + t * (1.6f + pf * 0.7f) + pf * 1.3f) * env;
            s += 0.35f * sinf(fx * 41.0f - t * 2.3f) * env;
            pts[i].x = SCR_X + 8 + (int)(fx * (float)(SCR_W - 16));
            pts[i].y = SCR_Y + 168 + (int)(s * 5.0f);
        }
        set_col(r, pass == 0 ? C_ORANGE : C_LCD_DIM, 255);
        SDL_RenderDrawLines(r, pts, 150);
    }

    text(r, F_HERO, "JAMMR", cx, SCR_Y + 28, C_BONE, 1);
    text(r, F_LCD, "POCKET JAM STATION", cx, SCR_Y + 58, C_LCD_DIM, 1);
    if (fmodf(t, 1.2f) < 0.8f) {
        rect(r, cx - 110, SCR_Y + 74, 220, 24, C_ORANGE, 255);
        text(r, F_LCD_L, "PRESS ANY BUTTON", cx, SCR_Y + 86, C_SCREEN, 1);
    }

    if (app->quit_arm > 0.0f) {
        text(r, F_LCD, "PRESS AGAIN TO QUIT", cx, SCR_Y + 112, C_ORANGE, 1);
    } else {
        char cart[64];
        snprintf(cart, sizeof(cart), "%s   %d BPM",
                 audio_cart_name(app->cart_id), (int)roundf(app->bpm));
        text(r, F_LCD, cart, cx, SCR_Y + 112, C_BONE, 1);
    }
    text(r, F_LCD_S, "ORANGE KEYS FIT THE CHORD", cx, SCR_Y + 132, C_ORANGE, 1);
    if (input_pad_connected())
        text(r, F_LCD_S, "HOLD L2  DROP LOCKS TO THE BAR", cx, SCR_Y + 148, C_BONE, 1);
    else
        text(r, F_LCD_S, "TAB LOOPER · ENTER REC · M MENU · L2 DROP", cx, SCR_Y + 148, C_BONE, 1);
    draw_scanlines(r);
}
