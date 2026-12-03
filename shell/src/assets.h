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
    SDL_Texture *cursor_p1_shadow;
    SDL_Texture *health_a_badge;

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
    SDL_Texture *btn_plus_bubble;
    SDL_Texture *btn_minus_bubble;
    SDL_Texture *bg_wii_dark_scanlines;
    SDL_Texture *settings_pill_idle;
    SDL_Texture *settings_pill_hover;
    SDL_Texture *pill_back_idle;
    SDL_Texture *pill_back_hover;
    SDL_Texture *library_card_idle;
    SDL_Texture *library_card_hover;
    SDL_Texture *status_strip;
    SDL_Texture *shop_bag_hero;
    SDL_Texture *shop_cards[4];
    SDL_Texture *photo_cards[3];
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
    SDL_Texture *disc_shadow;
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
    SDL_Texture *wii_logo_white;
    SDL_Texture *dm_hdr_tab;
    SDL_Texture *disc_silver;
    SDL_Texture *shop_logo;
    SDL_Texture *shop_bg_cards;
    SDL_Texture *btn_start_disabled;
    SDL_Texture *pill_shop_idle;
    SDL_Texture *pill_shop_hover;

    /* 4K Out-of-the-Box Wii Setup & Virtual Keyboard assets */
    SDL_Texture *setup_welcome_wiimote;
    SDL_Texture *setup_lang_intro;
    SDL_Texture *setup_arrow_up;
    SDL_Texture *setup_arrow_up_hover;
    SDL_Texture *setup_arrow_down;
    SDL_Texture *setup_arrow_down_hover;
    SDL_Texture *kb_key_idle;
    SDL_Texture *kb_key_wide;
    SDL_Texture *kb_btn_cyan;
    SDL_Texture *kb_icon_bksp;
    SDL_Texture *kb_icon_shift;
    SDL_Texture *kb_icon_enter;

    /* Channel Banners (768x396) */
    SDL_Texture *banner_disc;
    SDL_Texture *banner_mii;
    SDL_Texture *banner_photo;
    SDL_Texture *banner_shop;
    SDL_Texture *banner_library;
    SDL_Texture *banner_wiimote;
    SDL_Texture *banner_nand;
    SDL_Texture *banner_forecast;
    SDL_Texture *banner_news;
    SDL_Texture *banner_votes;
    SDL_Texture *banner_internet;
    SDL_Texture *banner_checkmii;
    SDL_Texture *banner_hbc;
    SDL_Texture *banner_mkw;
    SDL_Texture *banner_absw;
    SDL_Texture *banner_game_generic;
} UIAssets;

void assets_load(SDL_Renderer *r, UIAssets *a);
void assets_free(UIAssets *a);

#endif
