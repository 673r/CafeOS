#ifndef CAFEOS_ASSETS_H
#define CAFEOS_ASSETS_H

#include <SDL.h>

typedef struct {
    SDL_Texture *btn_wii;
    SDL_Texture *btn_mail;
    SDL_Texture *btn_wii_menu;
    SDL_Texture *btn_start;
    SDL_Texture *arrow_left;
    SDL_Texture *arrow_right;
    SDL_Texture *cursor_p1;
    SDL_Texture *cursor_p1_hd;
} UIAssets;

void assets_load(SDL_Renderer *r, UIAssets *a);
void assets_free(UIAssets *a);

#endif
