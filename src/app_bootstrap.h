#ifndef JAMMR_APP_BOOTSTRAP_H
#define JAMMR_APP_BOOTSTRAP_H

/* Minimal app surface for main.c — the rest of app_internal.h stays app-private. */

#include "common.h"
#include "input.h"

void app_locate_assets(void);
const char *app_asset_dir(void);
void app_frame_update(AppState *app, InputState *in, float dt);
bool app_quit_requested(const AppState *app);

#endif
