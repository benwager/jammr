#ifndef JAMMR_CART_STORE_H
#define JAMMR_CART_STORE_H

/* User cartridge bank, catalog API, and disk persistence. */

#include "audio_engine.h"

typedef struct {
    char name[CART_NAME_MAX];
    char code[CART_CODE_MAX];
    char kick[CART_PAT_MAX];
    char snare[CART_PAT_MAX];
    char hat[CART_PAT_MAX];
    char clap[CART_PAT_MAX];
    char bass[CART_PAT_MAX];
    char comp[CART_PAT_MAX];
    CART_HEAD_SCALARS(CART_DECL_FIELD)
    int prog[2][4];
    int arp[8];
    CART_TONE_SCALARS(CART_DECL_FIELD)
    char bass_wob[CART_PAT_MAX];
    char comp_art[CART_PAT_MAX];
    CART_MIX_SCALARS(CART_DECL_FIELD)
} UserCart;

void cart_store_init(void);
void cart_store_shutdown(void);

const char *cart_scale_name(ScaleId id);

const Cartridge *cart_get(CartId id);
const Cartridge *cart_active(void);
UserCart *audio_cart_user_mutable(CartId id);

#endif
