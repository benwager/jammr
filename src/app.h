#ifndef JAMMR_APP_H
#define JAMMR_APP_H

#include "common.h"

void show_toast(AppState *app, const char *msg);
void set_cart(AppState *app, CartId id);
void set_cartridge(AppState *app, Vibe v); /* preset convenience */
void send_performance(AppState *app, const Performance *p);

#endif
