#include "assets.h"
#include <png.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Texture *load_png_file(SDL_Renderer *r, const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;

    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png) {
        fclose(fp);
        return NULL;
    }
    png_infop info = png_create_info_struct(png);
    if (!info) {
        png_destroy_read_struct(&png, NULL, NULL);
        fclose(fp);
        return NULL;
    }
    if (setjmp(png_jmpbuf(png))) {
        png_destroy_read_struct(&png, &info, NULL);
        fclose(fp);
        return NULL;
    }

    png_init_io(png, fp);
    png_read_info(png, info);

    int w = (int)png_get_image_width(png, info);
    int h = (int)png_get_image_height(png, info);
    png_byte color_type = png_get_color_type(png, info);
    png_byte bit_depth = png_get_bit_depth(png, info);

    if (bit_depth == 16) png_set_strip_16(png);
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) png_set_expand_gray_1_2_4_to_8(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (color_type == PNG_COLOR_TYPE_RGB ||
        color_type == PNG_COLOR_TYPE_GRAY ||
        color_type == PNG_COLOR_TYPE_PALETTE) {
        png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
    }
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png);
    }

    png_read_update_info(png, info);

    png_size_t rowbytes = png_get_rowbytes(png, info);
    uint8_t *pixels = malloc(rowbytes * (size_t)h);
    png_bytep *rows = malloc(sizeof(png_bytep) * (size_t)h);
    if (!pixels || !rows) {
        free(pixels);
        free(rows);
        png_destroy_read_struct(&png, &info, NULL);
        fclose(fp);
        return NULL;
    }
    for (int y = 0; y < h; y++) {
        rows[y] = pixels + (size_t)y * rowbytes;
    }
    png_read_image(png, rows);
    png_destroy_read_struct(&png, &info, NULL);
    fclose(fp);
    free(rows);

    /* Ensure ABGR8888 matches little-endian RGBA byte order [R, G, B, A] */
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(
        pixels, w, h, 32, (int)rowbytes, SDL_PIXELFORMAT_ABGR8888);
    if (!surf) {
        free(pixels);
        return NULL;
    }
    SDL_Texture *tex = SDL_CreateTextureFromSurface(r, surf);
    SDL_FreeSurface(surf);
    free(pixels);

    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    }
    return tex;
}

static SDL_Texture *load_ui_asset(SDL_Renderer *r, const char *name) {
    char p[512];
    snprintf(p, sizeof(p), "/usr/share/cafeos/ui/%s", name);
    SDL_Texture *t = load_png_file(r, p);
    if (t) return t;
    snprintf(p, sizeof(p), "assets/ui/%s", name);
    t = load_png_file(r, p);
    if (t) return t;
    snprintf(p, sizeof(p), "shell/assets/ui/%s", name);
    return load_png_file(r, p);
}

typedef struct {
    size_t offset;
    const char *filename;
} AssetEntry;

static const AssetEntry k_asset_table[] = {
    {offsetof(UIAssets, btn_wii),              "btn_wii.png"},
    {offsetof(UIAssets, btn_mail),             "btn_mail.png"},
    {offsetof(UIAssets, btn_wii_menu),         "btn_wii_menu.png"},
    {offsetof(UIAssets, btn_start),            "btn_start.png"},
    {offsetof(UIAssets, arrow_left),           "arrow_left.png"},
    {offsetof(UIAssets, arrow_right),          "arrow_right.png"},
    {offsetof(UIAssets, cursor_p1),            "cursor_p1.png"},
    {offsetof(UIAssets, cursor_p1_grab),       "cursor_p1_grab.png"},
    {offsetof(UIAssets, cursor_p1_hd),         "cursor_p1_hd.png"},
    {offsetof(UIAssets, cursor_p1_shadow),     "cursor_p1_shadow.png"},
    {offsetof(UIAssets, health_a_badge),       "health_a_badge.png"},

    {offsetof(UIAssets, bg_wii_pinstripe),     "bg_wii_pinstripe.png"},
    {offsetof(UIAssets, dock_bottom_bar),      "dock_bottom_bar.png"},
    {offsetof(UIAssets, tile_frame_idle),      "tile_frame_idle.png"},
    {offsetof(UIAssets, tile_frame_hover),     "tile_frame_hover.png"},
    {offsetof(UIAssets, tile_empty_crt),       "tile_empty_crt.png"},
    {offsetof(UIAssets, tile_empty[0]),        "tile_empty_0.png"},
    {offsetof(UIAssets, tile_empty[1]),        "tile_empty_1.png"},
    {offsetof(UIAssets, tile_empty[2]),        "tile_empty_2.png"},
    {offsetof(UIAssets, tile_empty[3]),        "tile_empty_3.png"},
    {offsetof(UIAssets, pill_white),           "pill_white.png"},
    {offsetof(UIAssets, pill_blue),            "pill_blue.png"},
    {offsetof(UIAssets, pill_hover),           "pill_hover.png"},
    {offsetof(UIAssets, btn_sd_card),          "btn_sd_card.png"},
    {offsetof(UIAssets, btn_sd_card_hover),    "btn_sd_card_hover.png"},
    {offsetof(UIAssets, btn_home_pill),        "btn_home_pill.png"},
    {offsetof(UIAssets, btn_home_pill_hover),  "btn_home_pill_hover.png"},
    {offsetof(UIAssets, btn_plus_bubble),      "btn_plus_bubble.png"},
    {offsetof(UIAssets, btn_minus_bubble),     "btn_minus_bubble.png"},
    {offsetof(UIAssets, bg_wii_dark_scanlines),"bg_wii_dark_scanlines.png"},
    {offsetof(UIAssets, settings_pill_idle),   "settings_pill_idle.png"},
    {offsetof(UIAssets, settings_pill_hover),  "settings_pill_hover.png"},
    {offsetof(UIAssets, pill_back_idle),       "pill_back_idle.png"},
    {offsetof(UIAssets, pill_back_hover),      "pill_back_hover.png"},
    {offsetof(UIAssets, library_card_idle),    "library_card_idle.png"},
    {offsetof(UIAssets, library_card_hover),   "library_card_hover.png"},
    {offsetof(UIAssets, status_strip),         "status_strip.png"},
    {offsetof(UIAssets, shop_bag_hero),        "shop_bag_hero.png"},
    {offsetof(UIAssets, shop_cards[0]),        "shop_card_0.png"},
    {offsetof(UIAssets, shop_cards[1]),        "shop_card_1.png"},
    {offsetof(UIAssets, shop_cards[2]),        "shop_card_2.png"},
    {offsetof(UIAssets, shop_cards[3]),        "shop_card_3.png"},
    {offsetof(UIAssets, photo_cards[0]),       "photo_card_0.png"},
    {offsetof(UIAssets, photo_cards[1]),       "photo_card_1.png"},
    {offsetof(UIAssets, photo_cards[2]),       "photo_card_2.png"},
    {offsetof(UIAssets, bubble_data_mgmt),     "bubble_data_mgmt.png"},
    {offsetof(UIAssets, bubble_wii_settings),  "bubble_wii_settings.png"},
    {offsetof(UIAssets, opt_data_mgmt),        "opt_data_mgmt.png"},
    {offsetof(UIAssets, opt_wii_settings),     "opt_wii_settings.png"},
    {offsetof(UIAssets, dm_card_channels),     "dm_card_channels.png"},
    {offsetof(UIAssets, dm_card_savedata),     "dm_card_savedata.png"},
    {offsetof(UIAssets, dm_card_nand),         "dm_card_nand.png"},
    {offsetof(UIAssets, wii_dialog_box),       "wii_dialog_box.png"},
    {offsetof(UIAssets, wii_toast_box),        "wii_toast_box.png"},
    {offsetof(UIAssets, tooltip_pill),         "tooltip_pill.png"},
    {offsetof(UIAssets, preview_tv_frame),     "preview_tv_frame.png"},
    {offsetof(UIAssets, disc_spinner),         "disc_spinner.png"},
    {offsetof(UIAssets, disc_gc_mini),         "disc_gc_mini.png"},
    {offsetof(UIAssets, disc_shadow),          "disc_shadow.png"},
    {offsetof(UIAssets, msg_board_bg),         "msg_board_bg.png"},
    {offsetof(UIAssets, msg_memo_card),        "msg_memo_card.png"},
    {offsetof(UIAssets, msg_envelope_card),    "msg_envelope_card.png"},
    {offsetof(UIAssets, home_header),          "home_header.png"},
    {offsetof(UIAssets, home_footer),          "home_footer.png"},
    {offsetof(UIAssets, home_bg_scanlines),    "home_bg_scanlines.png"},
    {offsetof(UIAssets, home_btn_close),       "home_btn_close.png"},
    {offsetof(UIAssets, home_btn_close_hover), "home_btn_close_hover.png"},
    {offsetof(UIAssets, home_btn_big),         "home_btn_big.png"},
    {offsetof(UIAssets, home_btn_big_hover),   "home_btn_big_hover.png"},
    {offsetof(UIAssets, home_wiimote),         "home_wiimote.png"},
    {offsetof(UIAssets, home_bat_outline),     "home_bat_outline.png"},
    {offsetof(UIAssets, home_bat_pip),         "home_bat_pip.png"},
    {offsetof(UIAssets, home_pbar_bg),         "home_pbar_bg.png"},
    {offsetof(UIAssets, home_p1),              "home_p1.png"},
    {offsetof(UIAssets, home_p2),              "home_p2.png"},
    {offsetof(UIAssets, home_p3),              "home_p3.png"},
    {offsetof(UIAssets, home_p4),              "home_p4.png"},
    {offsetof(UIAssets, battery_on),           "battery_on.png"},
    {offsetof(UIAssets, battery_off),          "battery_off.png"},
    {offsetof(UIAssets, warning_triangle),     "warning_triangle.png"},
    {offsetof(UIAssets, panel_card),           "panel_card.png"},
    {offsetof(UIAssets, settings_tile),        "settings_tile.png"},
    {offsetof(UIAssets, settings_tile_hover),  "settings_tile_hover.png"},
    {offsetof(UIAssets, settings_bar_idle),    "settings_bar_idle.png"},
    {offsetof(UIAssets, settings_bar_hover),   "settings_bar_hover.png"},
    {offsetof(UIAssets, settings_hdr_tab),     "settings_hdr_tab.png"},
    {offsetof(UIAssets, settings_dark_hdr),    "settings_dark_hdr.png"},
    {offsetof(UIAssets, settings_dark_ftr),    "settings_dark_ftr.png"},
    {offsetof(UIAssets, wii_header_bar),       "wii_header_bar.png"},
    {offsetof(UIAssets, wii_footer_bar),       "wii_footer_bar.png"},
    {offsetof(UIAssets, btn_plus),             "btn_plus.png"},
    {offsetof(UIAssets, btn_minus),            "btn_minus.png"},
    {offsetof(UIAssets, msg_btn_wii),          "msg_btn_wii.png"},
    {offsetof(UIAssets, msg_btn_cal),          "msg_btn_cal.png"},
    {offsetof(UIAssets, msg_btn_memo),         "msg_btn_memo.png"},
    {offsetof(UIAssets, msg_pin_red),          "msg_pin_red.png"},

    {offsetof(UIAssets, clock_digits[0]),      "clock_0.png"},
    {offsetof(UIAssets, clock_digits[1]),      "clock_1.png"},
    {offsetof(UIAssets, clock_digits[2]),      "clock_2.png"},
    {offsetof(UIAssets, clock_digits[3]),      "clock_3.png"},
    {offsetof(UIAssets, clock_digits[4]),      "clock_4.png"},
    {offsetof(UIAssets, clock_digits[5]),      "clock_5.png"},
    {offsetof(UIAssets, clock_digits[6]),      "clock_6.png"},
    {offsetof(UIAssets, clock_digits[7]),      "clock_7.png"},
    {offsetof(UIAssets, clock_digits[8]),      "clock_8.png"},
    {offsetof(UIAssets, clock_digits[9]),      "clock_9.png"},
    {offsetof(UIAssets, clock_colon),          "clock_colon.png"},
    {offsetof(UIAssets, clock_am),             "clock_am.png"},
    {offsetof(UIAssets, clock_pm),             "clock_pm.png"},
    {offsetof(UIAssets, mii_faces[0]),         "mii_face_0.png"},
    {offsetof(UIAssets, mii_faces[1]),         "mii_face_1.png"},
    {offsetof(UIAssets, mii_faces[2]),         "mii_face_2.png"},
    {offsetof(UIAssets, hbc_wave),             "hbc_wave.png"},
    {offsetof(UIAssets, wii_logo_white),       "wii_logo_white.png"},
    {offsetof(UIAssets, dm_hdr_tab),           "dm_hdr_tab.png"},
    {offsetof(UIAssets, disc_silver),          "disc_silver.png"},
    {offsetof(UIAssets, shop_logo),            "shop_logo.png"},
    {offsetof(UIAssets, shop_bg_cards),        "shop_bg_cards.png"},
    {offsetof(UIAssets, btn_start_disabled),   "btn_start_disabled.png"},
    {offsetof(UIAssets, pill_shop_idle),       "pill_shop_idle.png"},
    {offsetof(UIAssets, pill_shop_hover),      "pill_shop_hover.png"},

    {offsetof(UIAssets, setup_welcome_wiimote), "setup_welcome_wiimote.png"},
    {offsetof(UIAssets, setup_lang_intro),      "setup_lang_intro.png"},
    {offsetof(UIAssets, setup_arrow_up),        "setup_arrow_up.png"},
    {offsetof(UIAssets, setup_arrow_up_hover),  "setup_arrow_up_hover.png"},
    {offsetof(UIAssets, setup_arrow_down),      "setup_arrow_down.png"},
    {offsetof(UIAssets, setup_arrow_down_hover),"setup_arrow_down_hover.png"},
    {offsetof(UIAssets, kb_key_idle),           "kb_key_idle.png"},
    {offsetof(UIAssets, kb_key_wide),           "kb_key_wide.png"},
    {offsetof(UIAssets, kb_btn_cyan),           "kb_btn_cyan.png"},
    {offsetof(UIAssets, kb_icon_bksp),          "kb_icon_bksp.png"},
    {offsetof(UIAssets, kb_icon_shift),         "kb_icon_shift.png"},
    {offsetof(UIAssets, kb_icon_enter),         "kb_icon_enter.png"},

    {offsetof(UIAssets, banner_disc),          "banner_disc.png"},
    {offsetof(UIAssets, banner_mii),           "banner_mii.png"},
    {offsetof(UIAssets, banner_photo),         "banner_photo.png"},
    {offsetof(UIAssets, banner_shop),          "banner_shop.png"},
    {offsetof(UIAssets, banner_library),       "banner_library.png"},
    {offsetof(UIAssets, banner_wiimote),       "banner_wiimote.png"},
    {offsetof(UIAssets, banner_nand),          "banner_nand.png"},
    {offsetof(UIAssets, banner_forecast),      "banner_forecast.png"},
    {offsetof(UIAssets, banner_news),          "banner_news.png"},
    {offsetof(UIAssets, banner_votes),         "banner_votes.png"},
    {offsetof(UIAssets, banner_internet),      "banner_internet.png"},
    {offsetof(UIAssets, banner_checkmii),      "banner_checkmii.png"},
    {offsetof(UIAssets, banner_hbc),           "banner_hbc.png"},
    {offsetof(UIAssets, banner_mkw),           "banner_mkw.png"},
    {offsetof(UIAssets, banner_absw),          "banner_absw.png"},
    {offsetof(UIAssets, banner_game_generic),  "banner_game_generic.png"}
};

void assets_load(SDL_Renderer *r, UIAssets *a) {
    memset(a, 0, sizeof(*a));
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    size_t count = sizeof(k_asset_table) / sizeof(k_asset_table[0]);
    for (size_t i = 0; i < count; i++) {
        SDL_Texture **slot = (SDL_Texture **)((char *)a + k_asset_table[i].offset);
        *slot = load_ui_asset(r, k_asset_table[i].filename);
    }
}

void assets_free(UIAssets *a) {
    size_t count = sizeof(k_asset_table) / sizeof(k_asset_table[0]);
    for (size_t i = 0; i < count; i++) {
        SDL_Texture **slot = (SDL_Texture **)((char *)a + k_asset_table[i].offset);
        if (*slot) {
            SDL_DestroyTexture(*slot);
            *slot = NULL;
        }
    }
    memset(a, 0, sizeof(*a));
}
