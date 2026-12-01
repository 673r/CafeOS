#ifndef CAFEOS_ASSETS_H
#define CAFEOS_ASSETS_H

#include <SDL.h>

typedef struct {
    /* Existing 8 user-uploaded assets */
    SDL_Texture *btn_wii;
    SDL_Texture *btn_mail;
    SDL_Texture *btn_wii_menu;
    SDL_Texture *btn_start;
    SDL_Texture *arrow_left;
    SDL_Texture *arrow_right;
    SDL_Texture *cursor_p1;
    SDL_Texture *cursor_p1_grab;
    SDL_Texture *cursor_p1_hd;

    /* Frutiger Aero Wii Chrome assets */
    SDL_Texture *bg_wii_pinstripe;
    SDL_Texture *dock_bottom_bar;
    SDL_Texture *tile_frame_idle;
    SDL_Texture *tile_frame_hover;
    SDL_Texture *tile_empty_crt;
    SDL_Texture *tile_empty[4];
    SDL_Texture *pill_white;
    SDL_Texture *pill_blue;
    SDL_Texture *pill_hover;
    SDL_Texture *btn_sd_card;
    SDL_Texture *btn_sd_card_hover;
    SDL_Texture *btn_home_pill;
    SDL_Texture *btn_home_pill_hover;
    SDL_Texture *bubble_data_mgmt;
    SDL_Texture *bubble_wii_settings;
    SDL_Texture *opt_data_mgmt;
    SDL_Texture *opt_wii_settings;
    SDL_Texture *dm_card_channels;
    SDL_Texture *dm_card_savedata;
    SDL_Texture *dm_card_nand;
    SDL_Texture *wii_dialog_box;
    SDL_Texture *wii_toast_box;
    SDL_Texture *tooltip_pill;
    SDL_Texture *preview_tv_frame;
    SDL_Texture *disc_spinner;
    SDL_Texture *disc_gc_mini;
    SDL_Texture *msg_board_bg;
    SDL_Texture *msg_memo_card;
    SDL_Texture *msg_envelope_card;
    SDL_Texture *home_header;
    SDL_Texture *home_footer;
    SDL_Texture *home_bg_scanlines;
    SDL_Texture *home_btn_close;
    SDL_Texture *home_btn_close_hover;
    SDL_Texture *home_btn_big;
    SDL_Texture *home_btn_big_hover;
    SDL_Texture *home_wiimote;
    SDL_Texture *home_bat_outline;
    SDL_Texture *home_bat_pip;
    SDL_Texture *home_pbar_bg;
    SDL_Texture *home_p1;
    SDL_Texture *home_p2;
    SDL_Texture *home_p3;
    SDL_Texture *home_p4;
    SDL_Texture *battery_on;
    SDL_Texture *battery_off;
    SDL_Texture *warning_triangle;
    SDL_Texture *panel_card;
    SDL_Texture *settings_tile;
    SDL_Texture *settings_tile_hover;
    SDL_Texture *settings_bar_idle;
    SDL_Texture *settings_bar_hover;
    SDL_Texture *settings_hdr_tab;
    SDL_Texture *settings_dark_hdr;
    SDL_Texture *settings_dark_ftr;
    SDL_Texture *wii_header_bar;
    SDL_Texture *wii_footer_bar;
    SDL_Texture *btn_plus;
    SDL_Texture *btn_minus;
    SDL_Texture *msg_btn_wii;
    SDL_Texture *msg_btn_cal;
    SDL_Texture *msg_btn_memo;
    SDL_Texture *msg_pin_red;

    /* Real Wii 7-segment clock & live banner sprites */
    SDL_Texture *clock_digits[10];
    SDL_Texture *clock_colon;
    SDL_Texture *clock_am;
    SDL_Texture *clock_pm;
    SDL_Texture *mii_faces[3];
    SDL_Texture *hbc_wave;

    /* Channel Banners (768x396) */
    SDL_Texture *banner_disc;
    SDL_Texture *banner_mii;
    SDL_Texture *banner_photo;
    SDL_Texture *banner_library;
    SDL_Texture *banner_wiimote;
    SDL_Texture *banner_nand;
} UIAssets;

void assets_load(SDL_Renderer *r, UIAssets *a);
void assets_free(UIAssets *a);

#endif
