#ifndef JAMMR_VERIFY_H
#define JAMMR_VERIFY_H

#include "common.h"
#include <SDL.h>

/* Headless audio self-test and screenshot pass. Returns 0 when every check passes. */
int run_verification(SDL_Renderer *ren, AppState *app, const char *dir);

#endif
