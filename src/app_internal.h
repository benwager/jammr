#ifndef JAMMR_APP_INTERNAL_H
#define JAMMR_APP_INTERNAL_H

/* Private to the app modules. Public helpers stay in app.h. */

#include "app.h"
#include "audio.h"
#include "input.h"
#include "viz.h"

void app_locate_assets(void);
const char *app_asset_dir(void);

void app_frame_update(AppState *app, InputState *in, float dt);

bool app_quit_requested(const AppState *app);
void app_confirm_quit(AppState *app);

/* Mode / cartridge / session changes (settings + SELECT chords) */
void app_change_cartridge(AppState *app, int dir);
void app_change_synth(AppState *app, int dir);
void app_change_dpad_voice(AppState *app, int dir);
void app_change_key(AppState *app, int dir);
void app_change_backing(AppState *app, int dir);
void app_change_pad_mode(AppState *app, int dir);
void app_change_dpad_mode(AppState *app, int dir);
void app_change_shoulder_mode(AppState *app, int dir);
void app_change_tempo(AppState *app, int dir, bool coarse);
void app_reset_tempo(AppState *app);
void app_tap_tempo(AppState *app);
void app_change_volume(AppState *app, int dir);
void app_change_loop_bars(AppState *app, int dir);
void app_change_loop_sync(AppState *app);
void app_change_metronome(AppState *app, int dir);

void app_release_pads(void);
int app_step(int v, int n, int dir);
void app_reset_repeat(AppState *app);
bool app_repeat_btn(AppState *app, const InputState *in, BtnId b, float dt);

void app_update_menu(AppState *app, const InputState *in, float dt);

void app_open_cart_menu(AppState *app);
void app_exit_cart_studio(AppState *app);
void app_update_cart_menu(AppState *app, InputState *in, float dt);

void app_clear_loop_part(AppState *app);
void app_open_clear_menu(AppState *app);
void app_close_clear_menu(AppState *app);
void app_toggle_loop_rec(AppState *app);
void app_on_rec_went_live(AppState *app);
void app_toggle_loop_ui(AppState *app);
void app_undo_loop(AppState *app);

void app_update_instrument(AppState *app, InputState *in, float dt);

#endif
