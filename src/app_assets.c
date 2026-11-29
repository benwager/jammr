/* Find the assets/ folder next to the binary or cwd. */
#include "app_internal.h"

#include <SDL.h>
#include <stdio.h>

static char g_asset_dir[512];

void app_locate_assets(void) {
    const char *candidates[] = { "assets", "../assets", "./jammr/assets", "./Jammr/assets" };
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        char probe[560];
        snprintf(probe, sizeof(probe), "%s/Display.ttf", candidates[i]);
        FILE *f = fopen(probe, "rb");
        if (f) {
            fclose(f);
            snprintf(g_asset_dir, sizeof(g_asset_dir), "%s", candidates[i]);
            return;
        }
    }
    char *base = SDL_GetBasePath();
    if (base) {
        const char *rel[] = { "assets", "../assets" };
        for (int i = 0; i < 2; i++) {
            char probe[560];
            snprintf(probe, sizeof(probe), "%s%s/Display.ttf", base, rel[i]);
            FILE *f = fopen(probe, "rb");
            if (f) {
                fclose(f);
                snprintf(g_asset_dir, sizeof(g_asset_dir), "%s%s", base, rel[i]);
                SDL_free(base);
                return;
            }
        }
        SDL_free(base);
    }
    snprintf(g_asset_dir, sizeof(g_asset_dir), "assets");
}

const char *app_asset_dir(void) {
    return g_asset_dir;
}
