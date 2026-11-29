#ifndef JAMMR_INPUT_H
#define JAMMR_INPUT_H

#include "common.h"
#include <SDL.h>

void input_init(void);
bool input_pad_connected(void);
void input_shutdown(void);
void input_handle_event(const SDL_Event *e, SDL_Renderer *ren);
void input_update(InputState *in, SDL_Renderer *ren);

/* Returns -1 if neutral, or 0..7 compass index from D-pad (including diagonals) */
int input_dpad_degree(const InputState *in);

/* Subtle haptic pulse on supported handhelds/controllers */
void input_rumble(uint16_t low_freq, uint16_t high_freq, uint32_t ms);

/* Desktop text capture while renaming a cartridge (arrows + pad still navigate) */
void input_set_text_mode(bool on);
bool input_text_mode(void);

#endif
