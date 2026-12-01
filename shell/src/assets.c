#include "assets.h"
#include <png.h>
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

void assets_load(SDL_Renderer *r, UIAssets *a) {
    memset(a, 0, sizeof(*a));
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    a->btn_wii      = load_ui_asset(r, "btn_wii.png");
    a->btn_mail     = load_ui_asset(r, "btn_mail.png");
    a->btn_wii_menu = load_ui_asset(r, "btn_wii_menu.png");
    a->btn_start    = load_ui_asset(r, "btn_start.png");
    a->arrow_left   = load_ui_asset(r, "arrow_left.png");
    a->arrow_right  = load_ui_asset(r, "arrow_right.png");
    a->cursor_p1    = load_ui_asset(r, "cursor_p1_shadow.png");
    a->cursor_p1_hd = load_ui_asset(r, "cursor_p1_hd.png");
}

void assets_free(UIAssets *a) {
    if (a->btn_wii) SDL_DestroyTexture(a->btn_wii);
    if (a->btn_mail) SDL_DestroyTexture(a->btn_mail);
    if (a->btn_wii_menu) SDL_DestroyTexture(a->btn_wii_menu);
    if (a->btn_start) SDL_DestroyTexture(a->btn_start);
    if (a->arrow_left) SDL_DestroyTexture(a->arrow_left);
    if (a->arrow_right) SDL_DestroyTexture(a->arrow_right);
    if (a->cursor_p1) SDL_DestroyTexture(a->cursor_p1);
    if (a->cursor_p1_hd) SDL_DestroyTexture(a->cursor_p1_hd);
    memset(a, 0, sizeof(*a));
}
