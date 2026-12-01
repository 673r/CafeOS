#include "ui_render.h"
#include "assets.h"
#include "audio.h"
#include "sys_backend.h"
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* Grid & Dock Geometry (1280x720 logical space) */
#define GRID_X0 104
#define GRID_Y0 42
#define TILE_W 248
#define TILE_H 128
#define TILE_GAP_X 26
#define TILE_GAP_Y 20

#define TILE_IDLE_W 276
#define TILE_IDLE_H 156
#define TILE_HOVER_W 284
#define TILE_HOVER_H 164
#define TILE_EMPTY_W 264
#define TILE_EMPTY_H 144

#define DOCK_Y 520
#define DOCK_H 200

#define BTN_WII_CX 126
#define BTN_WII_CY 616
#define BTN_WII_R 52

#define BTN_SD_X 200
#define BTN_SD_Y 582
#define BTN_SD_W 80
#define BTN_SD_H 72

#define BTN_MAIL_CX 1154
#define BTN_MAIL_CY 616
#define BTN_MAIL_R 52

#define BTN_PREV_CX 48
#define BTN_PREV_CY 254
#define BTN_NEXT_CX 1232
#define BTN_NEXT_CY 254
#define BTN_ARROW_R 36

/* Preview Geometry */
#define PREVIEW_BANNER_X 130
#define PREVIEW_BANNER_Y 38
#define PREVIEW_BANNER_W 1020
#define PREVIEW_BANNER_H 476
#define PREVIEW_FRAME_X 0
#define PREVIEW_FRAME_Y 0
#define PREVIEW_FRAME_W 1280
#define PREVIEW_FRAME_H 552
#define PREVIEW_BACK_X 270
#define PREVIEW_BACK_Y 574
#define PREVIEW_BACK_W 290
#define PREVIEW_BACK_H 84
#define PREVIEW_START_X 720
#define PREVIEW_START_Y 574
#define PREVIEW_START_W 290
#define PREVIEW_START_H 84
#define PREVIEW_PREV_CX 64
#define PREVIEW_PREV_CY 280
#define PREVIEW_NEXT_CX 1216
#define PREVIEW_NEXT_CY 280
#define PREVIEW_ARROW_R 36

/* Wii Options Geometry */
#define OPT_DATA_CX 390
#define OPT_SET_CX 890
#define OPT_BUBBLE_CY 336
#define OPT_CARD_W 340
#define OPT_CARD_H 266
#define OPT_BACK_X 72
#define OPT_BACK_Y 622
#define OPT_BACK_W 210
#define OPT_BACK_H 62

/* HOME Menu authentic geometry (matching Wii HOME Menu overlay) */
#define HOME_CLOSE_X 994
#define HOME_CLOSE_Y 14
#define HOME_CLOSE_W 260
#define HOME_CLOSE_H 84
#define HOME_BTN_W 430
#define HOME_BTN_H 144
#define HOME_MENU_X 138
#define HOME_MENU_Y 138
#define HOME_RESET_X 712
#define HOME_RESET_Y 138
#define HOME_GUIDE_X 425
#define HOME_GUIDE_Y 332
#define HOME_WM_SET_X 380
#define HOME_WM_SET_Y 618
#define HOME_WM_SET_W 520
#define HOME_WM_SET_H 70

/* Shared Subscreen & Modal Geometry */
#define SUB_PANEL_X 50
#define SUB_PANEL_Y 28
#define SUB_PANEL_W 1180
#define SUB_PANEL_H 568
#define SUB_BACK_X 64
#define SUB_BACK_Y 616
#define SUB_BACK_W 200
#define SUB_BACK_H 60

#define MSG_BACK_X 72
#define MSG_BACK_Y 608
#define MSG_BACK_W 220
#define MSG_BACK_H 64

#define ERR_OK_X 490
#define ERR_OK_Y 510
#define ERR_OK_W 300
#define ERR_OK_H 68

#define TEXT_CACHE_CAP 128

typedef struct {
    bool used;
    TTF_Font *font;
    SDL_Color col;
    int max_w;
    char text[256];
    SDL_Texture *tex;
    int w;
    int h;
    uint32_t last_frame;
} TextCacheEntry;

struct UIContext {
    SDL_Renderer *r;
    UIAssets assets;
    TTF_Font *font_xs;
    TTF_Font *font_sm;
    TTF_Font *font_tile;
    TTF_Font *font_md;
    TTF_Font *font_lg;
    TTF_Font *font_xl;
    TTF_Font *font_clock;
    TextCacheEntry text_cache[TEXT_CACHE_CAP];
    uint32_t frame_seq;
};

static TTF_Font *open_font_fallback(int pt) {
    const char *paths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
        "/System/Library/Fonts/Helvetica.ttc"
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        TTF_Font *f = TTF_OpenFont(paths[i], pt);
        if (f) return f;
    }
    return NULL;
}

static TTF_Font *open_font_regular(int pt) {
    const char *paths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc"
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        TTF_Font *f = TTF_OpenFont(paths[i], pt);
        if (f) return f;
    }
    return open_font_fallback(pt);
}

UIContext *ui_init(SDL_Renderer *renderer) {
    if (TTF_Init() != 0) return NULL;
    UIContext *ui = calloc(1, sizeof(UIContext));
    if (!ui) return NULL;
    ui->r = renderer;
    assets_load(renderer, &ui->assets);
    ui->font_xs = open_font_regular(14);
    ui->font_sm = open_font_regular(17);
    ui->font_tile = open_font_fallback(16);
    ui->font_md = open_font_fallback(21);
    ui->font_lg = open_font_fallback(28);
    ui->font_xl = open_font_fallback(38);
    ui->font_clock = open_font_fallback(38);
    return ui;
}

void ui_shutdown(UIContext *ui) {
    if (!ui) return;
    for (int i = 0; i < TEXT_CACHE_CAP; i++) {
        if (ui->text_cache[i].tex) {
            SDL_DestroyTexture(ui->text_cache[i].tex);
            ui->text_cache[i].tex = NULL;
        }
    }
    assets_free(&ui->assets);
    if (ui->font_xs) TTF_CloseFont(ui->font_xs);
    if (ui->font_sm) TTF_CloseFont(ui->font_sm);
    if (ui->font_tile) TTF_CloseFont(ui->font_tile);
    if (ui->font_md) TTF_CloseFont(ui->font_md);
    if (ui->font_lg) TTF_CloseFont(ui->font_lg);
    if (ui->font_xl) TTF_CloseFont(ui->font_xl);
    if (ui->font_clock) TTF_CloseFont(ui->font_clock);
    TTF_Quit();
    free(ui);
}

/* ---- Texture & Typography Helpers ---- */

static void set_col(SDL_Renderer *r, Uint8 cr, Uint8 cg, Uint8 cb, Uint8 ca) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
}

static bool point_in_rect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

static bool point_in_circle(int px, int py, int cx, int cy, int r) {
    int dx = px - cx;
    int dy = py - cy;
    return dx * dx + dy * dy <= r * r;
}

static void draw_tex(SDL_Renderer *r, SDL_Texture *tex, int x, int y, int w, int h) {
    if (!tex) return;
    SDL_Rect dst = {x, y, w, h};
    SDL_RenderCopy(r, tex, NULL, &dst);
}

static void draw_tex_centered(SDL_Renderer *r, SDL_Texture *tex, int cx, int cy, int w, int h) {
    if (!tex) return;
    SDL_Rect dst = {cx - w / 2, cy - h / 2, w, h};
    SDL_RenderCopy(r, tex, NULL, &dst);
}

static void draw_tex_or_rect(SDL_Renderer *r, SDL_Texture *tex, int x, int y, int w, int h,
                             Uint8 fr, Uint8 fg, Uint8 fb, Uint8 fa) {
    if (tex) {
        draw_tex(r, tex, x, y, w, h);
    } else {
        set_col(r, fr, fg, fb, fa);
        SDL_Rect rc = {x, y, w, h};
        SDL_RenderFillRect(r, &rc);
    }
}

static SDL_Texture *get_cached_text(UIContext *ui, TTF_Font *font, const char *txt,
                                    SDL_Color col, int max_w, int *ow, int *oh) {
    if (!font || !txt || !txt[0]) return NULL;
    size_t len = strlen(txt);
    if (len < sizeof(ui->text_cache[0].text)) {
        int empty_idx = -1;
        int lru_idx = 0;
        uint32_t min_seq = UINT32_MAX;
        for (int i = 0; i < TEXT_CACHE_CAP; i++) {
            TextCacheEntry *e = &ui->text_cache[i];
            if (!e->used) {
                if (empty_idx < 0) empty_idx = i;
                continue;
            }
            if (e->last_frame < min_seq) {
                min_seq = e->last_frame;
                lru_idx = i;
            }
            if (e->font == font && e->max_w == max_w &&
                e->col.r == col.r && e->col.g == col.g && e->col.b == col.b && e->col.a == col.a &&
                strcmp(e->text, txt) == 0) {
                e->last_frame = ui->frame_seq;
                *ow = e->w;
                *oh = e->h;
                return e->tex;
            }
        }
        SDL_Surface *surf = (max_w > 0)
            ? TTF_RenderUTF8_Blended_Wrapped(font, txt, col, (Uint32)max_w)
            : TTF_RenderUTF8_Blended(font, txt, col);
        if (!surf) return NULL;
        SDL_Texture *tex = SDL_CreateTextureFromSurface(ui->r, surf);
        int sw = surf->w, sh = surf->h;
        SDL_FreeSurface(surf);
        if (!tex) return NULL;

        int slot = (empty_idx >= 0) ? empty_idx : lru_idx;
        TextCacheEntry *dst = &ui->text_cache[slot];
        if (dst->tex) SDL_DestroyTexture(dst->tex);
        dst->used = true;
        dst->font = font;
        dst->col = col;
        dst->max_w = max_w;
        snprintf(dst->text, sizeof(dst->text), "%s", txt);
        dst->tex = tex;
        dst->w = sw;
        dst->h = sh;
        dst->last_frame = ui->frame_seq;
        *ow = sw;
        *oh = sh;
        return tex;
    }
    return NULL;
}

static void draw_text(UIContext *ui, TTF_Font *font, const char *txt, int x, int y,
                      SDL_Color col, int align, int max_w) {
    if (!font || !txt || !txt[0]) return;
    int tw = 0, th = 0;
    SDL_Texture *cached = get_cached_text(ui, font, txt, col, max_w, &tw, &th);
    if (cached) {
        SDL_Rect dst = {x, y, tw, th};
        if (align == 1) dst.x = x - tw / 2;
        else if (align == 2) dst.x = x - tw;
        SDL_RenderCopy(ui->r, cached, NULL, &dst);
        return;
    }
    SDL_Surface *surf = (max_w > 0)
        ? TTF_RenderUTF8_Blended_Wrapped(font, txt, col, (Uint32)max_w)
        : TTF_RenderUTF8_Blended(font, txt, col);
    if (!surf) return;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ui->r, surf);
    if (tex) {
        SDL_Rect dst = {x, y, surf->w, surf->h};
        if (align == 1) dst.x = x - surf->w / 2;
        else if (align == 2) dst.x = x - surf->w;
        SDL_RenderCopy(ui->r, tex, NULL, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
}

static void draw_text_centered_xy(UIContext *ui, TTF_Font *font, const char *txt,
                                  int cx, int cy, SDL_Color col) {
    if (!font || !txt || !txt[0]) return;
    int tw = 0, th = 0;
    SDL_Texture *cached = get_cached_text(ui, font, txt, col, 0, &tw, &th);
    if (cached) {
        SDL_Rect dst = {cx - tw / 2, cy - th / 2, tw, th};
        SDL_RenderCopy(ui->r, cached, NULL, &dst);
        return;
    }
    SDL_Surface *surf = TTF_RenderUTF8_Blended(font, txt, col);
    if (!surf) return;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ui->r, surf);
    if (tex) {
        SDL_Rect dst = {cx - surf->w / 2, cy - surf->h / 2, surf->w, surf->h};
        SDL_RenderCopy(ui->r, tex, NULL, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
}

static void draw_text_single_line_fit(UIContext *ui, TTF_Font *primary, TTF_Font *fallback,
                                      const char *txt, int x, int y, SDL_Color col,
                                      int align, int max_w) {
    if (!primary || !txt || !txt[0]) return;
    TTF_Font *f = primary;
    int tw = 0, th = 0;
    if (max_w > 0 && TTF_SizeUTF8(f, txt, &tw, &th) == 0 && tw > max_w && fallback) {
        f = fallback;
    }

    char buf[160];
    snprintf(buf, sizeof(buf), "%s", txt);
    if (max_w > 0 && TTF_SizeUTF8(f, buf, &tw, &th) == 0 && tw > max_w) {
        size_t len = strlen(buf);
        while (len > 1) {
            len--;
            while (len > 1 && (((unsigned char)buf[len] & 0xC0) == 0x80)) {
                len--;
            }
            char candidate[164];
            memcpy(candidate, buf, len);
            memcpy(candidate + len, "...", 4);
            if (TTF_SizeUTF8(f, candidate, &tw, &th) == 0 && tw <= max_w) {
                snprintf(buf, sizeof(buf), "%s", candidate);
                break;
            }
            if (len <= 1) {
                snprintf(buf, sizeof(buf), "...");
                break;
            }
        }
    }

    draw_text(ui, f, buf, x, y, col, align, 0);
}

static void draw_wii_background(UIContext *ui) {
    if (ui->assets.bg_wii_pinstripe) {
        SDL_RenderCopy(ui->r, ui->assets.bg_wii_pinstripe, NULL, NULL);
    } else {
        set_col(ui->r, 235, 237, 241, 255);
        SDL_RenderClear(ui->r);
    }
}

static void draw_pill_button(UIContext *ui, int x, int y, int w, int h,
                             const char *label, bool hovered, bool primary) {
    SDL_Texture *tex = NULL;
    if (primary) {
        tex = ui->assets.pill_blue ? ui->assets.pill_blue : ui->assets.pill_white;
    } else if (hovered) {
        tex = ui->assets.pill_hover ? ui->assets.pill_hover : ui->assets.pill_white;
    } else {
        tex = ui->assets.pill_white;
    }

    int pad_x = hovered ? 3 : 0;
    int pad_y = hovered ? 2 : 0;
    int dx = x - pad_x;
    int dy = y - pad_y;
    int dw = w + pad_x * 2;
    int dh = h + pad_y * 2;

    if (tex) {
        draw_tex(ui->r, tex, dx, dy, dw, dh);
    } else {
        if (primary) {
            set_col(ui->r, hovered ? 46 : 30, hovered ? 186 : 162, 248, 255);
        } else {
            set_col(ui->r, hovered ? 248 : 238, hovered ? 252 : 244, 252, 255);
        }
        SDL_Rect rc = {dx, dy, dw, dh};
        SDL_RenderFillRect(ui->r, &rc);
    }

    SDL_Color tc = primary ? (SDL_Color){34, 58, 92, 255}
                           : (hovered ? (SDL_Color){34, 62, 92, 255}
                                      : (SDL_Color){58, 70, 88, 255});
    draw_text_centered_xy(ui, ui->font_md, label, x + w / 2, y + h / 2, tc);
}

/* ---- Channel Banner Artwork (100% PNG-based + Smooth Disc Rotation) ---- */

static SDL_Texture *banner_for_channel(const UIAssets *a, ChannelType type) {
    switch (type) {
        case CHAN_DISC:    return a->banner_disc;
        case CHAN_MII:     return a->banner_mii;
        case CHAN_PHOTO:   return a->banner_photo;
        case CHAN_LIBRARY: return a->banner_library;
        case CHAN_WIIMOTE: return a->banner_wiimote;
        case CHAN_NAND:    return a->banner_nand;
        case CHAN_GAME:    return a->banner_library ? a->banner_library : a->banner_disc;
        default:           return a->banner_disc;
    }
}

static void colors_for_channel(ChannelType type, SDL_Color *title_col, SDL_Color *sub_col) {
    switch (type) {
        case CHAN_DISC:
            *title_col = (SDL_Color){42, 54, 72, 255};
            *sub_col   = (SDL_Color){86, 108, 134, 255};
            break;
        case CHAN_MII:
            *title_col = (SDL_Color){30, 68, 112, 255};
            *sub_col   = (SDL_Color){62, 104, 146, 255};
            break;
        case CHAN_PHOTO:
            *title_col = (SDL_Color){86, 60, 18, 255};
            *sub_col   = (SDL_Color){132, 98, 42, 255};
            break;
        case CHAN_LIBRARY:
            *title_col = (SDL_Color){24, 74, 62, 255};
            *sub_col   = (SDL_Color){58, 118, 102, 255};
            break;
        case CHAN_WIIMOTE:
            *title_col = (SDL_Color){32, 54, 92, 255};
            *sub_col   = (SDL_Color){72, 102, 142, 255};
            break;
        case CHAN_NAND:
            *title_col = (SDL_Color){52, 42, 112, 255};
            *sub_col   = (SDL_Color){90, 84, 144, 255};
            break;
        default:
            *title_col = (SDL_Color){42, 54, 72, 255};
            *sub_col   = (SDL_Color){86, 108, 134, 255};
            break;
    }
}

static float ease_out_cubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}

static void draw_channel_banner_art(UIContext *ui, const ChannelSlot *ch,
                                    int x, int y, int w, int h, uint32_t ticks, bool large) {
    double t = (double)ticks * 0.001;

    if (ch->type == CHAN_GAME) {
        /* Dedicated clean dark-aqua glass banner (avoids baked "Game Library" text) */
        SDL_Texture *base = ui->assets.tile_empty_crt ? ui->assets.tile_empty_crt : ui->assets.panel_card;
        if (base) {
            SDL_SetTextureColorMod(base, 36, 132, 206);
            draw_tex(ui->r, base, x, y, w, h);
            SDL_SetTextureColorMod(base, 255, 255, 255);
        } else {
            draw_tex_or_rect(ui->r, NULL, x, y, w, h, 18, 86, 146, 255);
        }
        if (ui->assets.hbc_wave) {
            int wave_w = (int)lroundf((float)w * 0.90f);
            int wave_h = large ? 40 : 14;
            int wy = y + (int)lroundf((float)h * 0.80f) + (int)lround(sin(t * 2.1) * (large ? 5.0 : 1.8));
            int wx = x + w / 2 + (int)lround(cos(t * 1.3) * (large ? 8.0 : 2.5));
            SDL_SetTextureAlphaMod(ui->assets.hbc_wave, 165);
            draw_tex_centered(ui->r, ui->assets.hbc_wave, wx, wy, wave_w, wave_h);
            SDL_SetTextureAlphaMod(ui->assets.hbc_wave, 255);
        }
    } else {
        SDL_Texture *banner = banner_for_channel(&ui->assets, ch->type);
        draw_tex_or_rect(ui->r, banner, x, y, w, h, 242, 247, 254, 255);
    }

    if (ch->type == CHAN_DISC) {
        int dcx = large ? (x + (int)lroundf((float)w * 0.25f)) : (x + (int)lroundf((float)w * 0.24f));
        int dcy = y + h / 2;
        int dsz = large ? 226 : (int)lroundf((float)h * 0.68f);

        if (ui->assets.disc_spinner) {
            double deg = fmod(t * 72.0, 360.0);
            SDL_Rect dst = {dcx - dsz / 2, dcy - dsz / 2, dsz, dsz};
            SDL_RenderCopyEx(ui->r, ui->assets.disc_spinner, NULL, &dst,
                             deg, NULL, SDL_FLIP_NONE);
        }
        if (ui->assets.disc_gc_mini) {
            int gsz = large ? 90 : (int)lroundf((float)h * 0.29f);
            int gcx = dcx + (int)lroundf((float)dsz * 0.36f);
            int gcy = dcy + (int)lroundf((float)dsz * 0.30f);
            draw_tex_centered(ui->r, ui->assets.disc_gc_mini, gcx, gcy, gsz, gsz);
        }
        return;
    }

    if (ch->type == CHAN_MII) {
        /* Gently bobbing real HD Mii heads below the Mii logo */
        int face_w = large ? 96 : (int)lroundf((float)h * 0.27f);
        int face_h = (face_w * 112) / 96;
        int base_y = y + (int)lroundf((float)h * 0.72f);
        static const float fx[3] = {0.26f, 0.50f, 0.74f};
        static const double phase[3] = {0.0, 2.1, 4.2};
        for (int m = 0; m < 3; m++) {
            if (!ui->assets.mii_faces[m]) continue;
            int mx = x + (int)lroundf((float)w * fx[m]) + (int)lround(sin(t * 1.4 + phase[m]) * (large ? 10.0 : 3.0));
            int my = base_y + (int)lround(fabs(sin(t * 2.8 + phase[m])) * -(large ? 10.0 : 3.5));
            draw_tex_centered(ui->r, ui->assets.mii_faces[m], mx, my, face_w, face_h);
        }
        return;
    }

    if (ch->type == CHAN_LIBRARY) {
        /* Gentle living Homebrew ocean wave motion along lower third */
        if (ui->assets.hbc_wave) {
            int wave_w = (int)lroundf((float)w * 0.86f);
            int wave_h = large ? 38 : 12;
            int wy = y + (int)lroundf((float)h * 0.79f) + (int)lround(sin(t * 2.1) * (large ? 5.0 : 1.8));
            int wx = x + w / 2 + (int)lround(cos(t * 1.3) * (large ? 8.0 : 2.5));
            SDL_SetTextureAlphaMod(ui->assets.hbc_wave, 175);
            draw_tex_centered(ui->r, ui->assets.hbc_wave, wx, wy, wave_w, wave_h);
            SDL_SetTextureAlphaMod(ui->assets.hbc_wave, 255);
        }
        return;
    }

    if (ch->type == CHAN_PHOTO || ch->type == CHAN_WIIMOTE || ch->type == CHAN_NAND) {
        /* Authentic clean banners already contain crisp artwork & typography */
        return;
    }

    /* Discovered CHAN_GAME titles draw clean white-on-aqua label */
    SDL_Color title_col, sub_col;
    colors_for_channel(ch->type, &title_col, &sub_col);
    if (ch->type == CHAN_GAME) {
        title_col = (SDL_Color){255, 255, 255, 255};
        sub_col = (SDL_Color){188, 232, 255, 255};
    }

    if (large) {
        int tx = x + w / 2;
        draw_text_single_line_fit(ui, ui->font_xl, ui->font_lg, ch->title,
                                  tx, y + h / 2 - 42, title_col, 1, w - 80);
        draw_text_single_line_fit(ui, ui->font_md, ui->font_sm, ch->subtitle,
                                  tx, y + h / 2 + 18, sub_col, 1, w - 80);
    } else {
        int tx = x + w / 2;
        draw_text_single_line_fit(ui, ui->font_tile, ui->font_xs, ch->title,
                                  tx, y + (int)lroundf((float)h * 0.30f), title_col, 1, w - 28);
        draw_text_single_line_fit(ui, ui->font_xs, NULL, ch->subtitle,
                                  tx, y + (int)lroundf((float)h * 0.56f), sub_col, 1, w - 28);
    }
}

static void draw_pointer(UIContext *ui, const AppState *app) {
    if (!app->pointer_visible || app->screen == SCREEN_HEALTH) return;
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool dark_cursor_screen = (app->screen == SCREEN_HOME_MENU ||
                               app->screen == SCREEN_CHANNEL_PREVIEW ||
                               app->screen == SCREEN_ERROR_DISPLAY);
    SDL_Texture *idle_cur = (dark_cursor_screen && ui->assets.cursor_p1_hd)
        ? ui->assets.cursor_p1_hd : ui->assets.cursor_p1;
    SDL_Texture *cur = (app->pointer_down && ui->assets.cursor_p1_grab)
        ? ui->assets.cursor_p1_grab : idle_cur;
    if (cur) {
        SDL_SetTextureAlphaMod(cur, 255);
        SDL_Rect dst = {px - 14, py - 7, 46, 68};
        if (fabsf(app->pointer_tilt) < 0.35f) {
            SDL_RenderCopy(ui->r, cur, NULL, &dst);
        } else {
            SDL_Point pivot = {14, 7};
            SDL_RenderCopyEx(ui->r, cur, NULL, &dst,
                             (double)app->pointer_tilt, &pivot, SDL_FLIP_NONE);
        }
        return;
    }

    set_col(ui->r, 28, 174, 255, 255);
    SDL_Rect outer = {px - 2, py - 2, 18, 24};
    SDL_RenderFillRect(ui->r, &outer);
    set_col(ui->r, 255, 255, 255, 255);
    SDL_Rect inner = {px + 1, py + 1, 12, 18};
    SDL_RenderFillRect(ui->r, &inner);
}

/* ---- Screen Renderers ---- */

static void render_health(UIContext *ui, uint32_t ticks) {
    set_col(ui->r, 0, 0, 0, 255);
    SDL_RenderClear(ui->r);

    if (ui->assets.warning_triangle) {
        draw_tex_centered(ui->r, ui->assets.warning_triangle, 368, 152, 48, 48);
    } else {
        set_col(ui->r, 245, 210, 72, 255);
        SDL_Rect warn = {354, 138, 28, 28};
        SDL_RenderFillRect(ui->r, &warn);
        draw_text_centered_xy(ui, ui->font_sm, "!", 368, 152, (SDL_Color){20, 20, 20, 255});
    }

    draw_text(ui, ui->font_lg, "WARNING-HEALTH AND SAFETY", 662, 136,
              (SDL_Color){255, 255, 255, 255}, 1, 0);

    draw_text(ui, ui->font_md,
              "BEFORE PLAYING, READ YOUR OPERATIONS MANUAL FOR IMPORTANT\n"
              "INFORMATION ABOUT YOUR HEALTH AND SAFETY.\n\n"
              "Attach the wrist strap securely when using motion controllers and keep\n"
              "clear space around your display while playing.\n\n"
              "CafeOS Wii Edition — Open-Source Clean-Room Appliance OS",
              640, 232, (SDL_Color){222, 226, 234, 255}, 1, 920);

    int pulse = (int)(155.0 + 95.0 * sin((double)ticks * 0.0045));
    SDL_Color pcol = {210, 228, 245, (Uint8)pulse};
    draw_text(ui, ui->font_md, "Press A to continue  (Enter / Space / Click)", 640, 560, pcol, 1, 0);
}

static void draw_wii_lcd_clock(UIContext *ui, uint32_t ticks) {
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);

    int h24 = tm_now.tm_hour;
    bool is_pm = (h24 >= 12);
    int h12 = h24 % 12;
    if (h12 == 0) h12 = 12;
    int m = tm_now.tm_min;
    bool colon_on = ((ticks / 500) % 2) == 0;

    /* Check if real 7-segment LCD textures are loaded */
    if (ui->assets.clock_digits[0] && ui->assets.clock_colon) {
        int dw = 36, dh = 42, cw = 20;
        int d0 = h12 / 10;
        int d1 = h12 % 10;
        int m0 = m / 10;
        int m1 = m % 10;

        /* Center block nicely over x=640, y=592 */
        int total_w = (d0 > 0 ? dw : 0) + dw + cw + dw + dw + 46;
        int x = 640 - total_w / 2;
        int y = 588;

        if (d0 > 0 && ui->assets.clock_digits[d0]) {
            draw_tex(ui->r, ui->assets.clock_digits[d0], x, y, dw, dh);
            x += dw;
        }
        draw_tex(ui->r, ui->assets.clock_digits[d1], x, y, dw, dh);
        x += dw;
        if (colon_on) {
            draw_tex(ui->r, ui->assets.clock_colon, x - 3, y, cw + 6, dh);
        }
        x += cw;
        draw_tex(ui->r, ui->assets.clock_digits[m0], x, y, dw, dh);
        x += dw;
        draw_tex(ui->r, ui->assets.clock_digits[m1], x, y, dw, dh);
        x += dw + 6;
        SDL_Texture *ampm = is_pm ? ui->assets.clock_pm : ui->assets.clock_am;
        if (ampm) {
            draw_tex(ui->r, ampm, x, y + 12, 40, 26);
        }
    } else {
        char clock_buf[32];
        snprintf(clock_buf, sizeof(clock_buf), colon_on ? "%d:%02d %s" : "%d %02d %s",
                 h12, m, is_pm ? "PM" : "AM");
        draw_text(ui, ui->font_clock, clock_buf, 640, 590, (SDL_Color){106, 114, 128, 255}, 1, 0);
    }

    char date_buf[48];
    strftime(date_buf, sizeof(date_buf), "%a %m/%d", &tm_now);
    draw_text(ui, ui->font_md, date_buf, 640, 648, (SDL_Color){118, 126, 140, 255}, 1, 0);
}

static void render_grid_page(UIContext *ui, const AppState *app, int page, int offset_x,
                             uint32_t ticks, bool interactive) {
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    Uint8 hover_glow_a = (Uint8)(215.0 + 40.0 * sin((double)ticks * 0.007));

    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        int col = i % 4;
        int row = i / 4;
        int bx = GRID_X0 + offset_x + col * (TILE_W + TILE_GAP_X);
        int by = GRID_Y0 + row * (TILE_H + TILE_GAP_Y);
        if (bx + TILE_W < -40 || bx > LOGICAL_W + 40) continue;

        int cx = bx + TILE_W / 2;
        int cy = by + TILE_H / 2;
        float sc = interactive ? app->tile_scale[i] : 1.0f;
        int w = (int)lroundf((float)TILE_W * sc);
        int h = (int)lroundf((float)TILE_H * sc);
        int x = cx - w / 2;
        int y = cy - h / 2;

        int idx = page * SLOTS_PER_PAGE + i;
        const ChannelSlot *ch = &app->channels[idx];
        bool hovered = interactive &&
            (point_in_rect(px, py, bx, by, TILE_W, TILE_H) ||
             (app->using_keyboard_focus && app->selected_slot == i));

        if (ch->type == CHAN_EMPTY) {
            int ew = (int)lroundf((float)TILE_EMPTY_W * sc);
            int eh = (int)lroundf((float)TILE_EMPTY_H * sc);
            int frame_idx = (int)((ticks / 70 + (uint32_t)(i * 3 + page)) % 4);
            SDL_Texture *etex = ui->assets.tile_empty[frame_idx]
                ? ui->assets.tile_empty[frame_idx] : ui->assets.tile_empty_crt;
            if (etex) {
                draw_tex_centered(ui->r, etex, cx, cy, ew, eh);
            } else {
                set_col(ui->r, 220, 224, 230, 255);
                SDL_Rect rc = {x, y, w, h};
                SDL_RenderFillRect(ui->r, &rc);
            }
            if (hovered && ui->assets.tile_frame_hover) {
                int fw = (int)lroundf((float)TILE_HOVER_W * sc);
                int fh = (int)lroundf((float)TILE_HOVER_H * sc);
                SDL_SetTextureAlphaMod(ui->assets.tile_frame_hover, hover_glow_a);
                draw_tex_centered(ui->r, ui->assets.tile_frame_hover, cx, cy, fw, fh);
                SDL_SetTextureAlphaMod(ui->assets.tile_frame_hover, 255);
            }
        } else {
            draw_channel_banner_art(ui, ch, x + 2, y + 2, w - 4, h - 4, ticks, false);
            if (hovered && ui->assets.tile_frame_hover) {
                int fw = (int)lroundf((float)TILE_HOVER_W * sc);
                int fh = (int)lroundf((float)TILE_HOVER_H * sc);
                SDL_SetTextureAlphaMod(ui->assets.tile_frame_hover, hover_glow_a);
                draw_tex_centered(ui->r, ui->assets.tile_frame_hover, cx, cy, fw, fh);
                SDL_SetTextureAlphaMod(ui->assets.tile_frame_hover, 255);
            } else if (ui->assets.tile_frame_idle) {
                int fw = (int)lroundf((float)TILE_IDLE_W * sc);
                int fh = (int)lroundf((float)TILE_IDLE_H * sc);
                draw_tex_centered(ui->r, ui->assets.tile_frame_idle, cx, cy, fw, fh);
            }
        }
    }
}

static void render_grid(UIContext *ui, const AppState *app, uint32_t ticks) {
    draw_wii_background(ui);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Horizontal sliding page transition */
    if (fabsf(app->page_slide_x) > 1.0f && app->prev_page != app->current_page) {
        int prev_off = (app->page_slide_x > 0.0f)
            ? (int)(app->page_slide_x - (float)LOGICAL_W)
            : (int)(app->page_slide_x + (float)LOGICAL_W);
        render_grid_page(ui, app, app->prev_page, prev_off, ticks, false);
        render_grid_page(ui, app, app->current_page, (int)app->page_slide_x, ticks, false);
    } else {
        render_grid_page(ui, app, app->current_page, 0, ticks, true);
    }

    /* Smooth fading floating tooltip pill below hovered occupied channel */
    if (app->tooltip_slot >= 0 && app->tooltip_alpha > 0.02f && fabsf(app->page_slide_x) < 2.0f) {
        int col = app->tooltip_slot % 4;
        int row = app->tooltip_slot / 4;
        int tx = GRID_X0 + col * (TILE_W + TILE_GAP_X) + TILE_W / 2;
        int ty = (row == 2)
            ? (GRID_Y0 + row * (TILE_H + TILE_GAP_Y) + TILE_H + 2)
            : (GRID_Y0 + row * (TILE_H + TILE_GAP_Y) + TILE_H + 6);
        ty += (int)((1.0f - app->tooltip_alpha) * 6.0f);
        int idx = app->current_page * SLOTS_PER_PAGE + app->tooltip_slot;
        Uint8 a = (Uint8)(app->tooltip_alpha * 255.0f);

        if (ui->assets.tooltip_pill) {
            SDL_SetTextureAlphaMod(ui->assets.tooltip_pill, a);
            draw_tex(ui->r, ui->assets.tooltip_pill, tx - 120, ty, 240, 48);
            SDL_SetTextureAlphaMod(ui->assets.tooltip_pill, 255);
        } else {
            set_col(ui->r, 255, 255, 255, a);
            SDL_Rect fb = {tx - 110, ty + 4, 220, 38};
            SDL_RenderFillRect(ui->r, &fb);
        }
        draw_text_single_line_fit(ui, ui->font_xs, NULL, app->channels[idx].title,
                                  tx, ty + 16, (SDL_Color){58, 70, 88, a}, 1, 208);
    }

    /* Page Arrows */
    int bob = (int)(3.0 * sin((double)ticks * 0.005));
    if (app->current_page > 0) {
        int aw = (int)lroundf(38.0f * app->arrow_l_scale);
        int ah = (int)lroundf(70.0f * app->arrow_l_scale);
        if (ui->assets.arrow_left) {
            draw_tex_centered(ui->r, ui->assets.arrow_left, BTN_PREV_CX - bob, BTN_PREV_CY, aw, ah);
        } else {
            draw_text(ui, ui->font_lg, "<", BTN_PREV_CX - bob, BTN_PREV_CY - 18,
                      (SDL_Color){58, 148, 225, 255}, 1, 0);
        }
    }
    if (app->current_page < MAX_PAGES - 1) {
        int aw = (int)lroundf(38.0f * app->arrow_r_scale);
        int ah = (int)lroundf(70.0f * app->arrow_r_scale);
        if (ui->assets.arrow_right) {
            draw_tex_centered(ui->r, ui->assets.arrow_right, BTN_NEXT_CX + bob, BTN_NEXT_CY, aw, ah);
        } else {
            draw_text(ui, ui->font_lg, ">", BTN_NEXT_CX + bob, BTN_NEXT_CY - 18,
                      (SDL_Color){58, 148, 225, 255}, 1, 0);
        }
    }

    /* Bottom Wii Dock */
    if (ui->assets.dock_bottom_bar) {
        draw_tex(ui->r, ui->assets.dock_bottom_bar, 0, DOCK_Y, LOGICAL_W, DOCK_H);
    } else {
        set_col(ui->r, 206, 212, 220, 255);
        SDL_Rect dock_base = {0, 540, LOGICAL_W, 180};
        SDL_RenderFillRect(ui->r, &dock_base);
    }

    /* Authentic Wii 7-segment LCD Clock + Date */
    draw_wii_lcd_clock(ui, ticks);

    /* Left circular Wii button */
    int wii_sz = (int)lroundf(104.0f * app->btn_wii_scale);
    if (ui->assets.btn_wii) {
        draw_tex_centered(ui->r, ui->assets.btn_wii, BTN_WII_CX, BTN_WII_CY, wii_sz, wii_sz);
    } else {
        set_col(ui->r, 248, 250, 252, 255);
        SDL_Rect wii_fb = {BTN_WII_CX - 48, BTN_WII_CY - 48, 96, 96};
        SDL_RenderFillRect(ui->r, &wii_fb);
        draw_text_centered_xy(ui, ui->font_md, "Wii", BTN_WII_CX, BTN_WII_CY,
                              (SDL_Color){98, 112, 132, 255});
    }

    /* SD Card button beside Wii button */
    bool h_sd = point_in_rect(px, py, BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H);
    SDL_Texture *sd_tex = (h_sd && ui->assets.btn_sd_card_hover)
        ? ui->assets.btn_sd_card_hover : ui->assets.btn_sd_card;
    if (sd_tex) {
        draw_tex(ui->r, sd_tex, BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H);
    } else {
        set_col(ui->r, h_sd ? 245 : 226, h_sd ? 250 : 232, 240, 255);
        SDL_Rect sd_fb = {BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H};
        SDL_RenderFillRect(ui->r, &sd_fb);
        draw_text_centered_xy(ui, ui->font_xs, "SD", BTN_SD_X + BTN_SD_W / 2,
                              BTN_SD_Y + BTN_SD_H / 2, (SDL_Color){80, 94, 114, 255});
    }

    /* Right circular Message Board button */
    int mail_sz = (int)lroundf(104.0f * app->btn_mail_scale);
    if (ui->assets.btn_mail) {
        draw_tex_centered(ui->r, ui->assets.btn_mail, BTN_MAIL_CX, BTN_MAIL_CY, mail_sz, mail_sz);
    } else {
        set_col(ui->r, 248, 250, 252, 255);
        SDL_Rect mail_fb = {BTN_MAIL_CX - 48, BTN_MAIL_CY - 48, 96, 96};
        SDL_RenderFillRect(ui->r, &mail_fb);
    }
    if (app->message_count > 0 && ui->assets.pill_blue) {
        char mcnt[16];
        snprintf(mcnt, sizeof(mcnt), "%d", app->message_count);
        draw_tex(ui->r, ui->assets.pill_blue, BTN_MAIL_CX + 18, BTN_MAIL_CY - 44, 34, 20);
        draw_text_centered_xy(ui, ui->font_xs, mcnt, BTN_MAIL_CX + 35, BTN_MAIL_CY - 34,
                              (SDL_Color){255, 255, 255, 255});
    }
}

static void render_channel_preview(UIContext *ui, const AppState *app, uint32_t ticks) {
    float e = ease_out_cubic(app->zoom_progress);
    const ChannelSlot *ch = &app->channels[app->preview_channel];

    if (e < 0.999f) {
        render_grid(ui, app, ticks);
        Uint8 dim_a = (Uint8)(e * 255.0f);
        set_col(ui->r, 0, 0, 0, dim_a);
        SDL_Rect full = {0, 0, LOGICAL_W, LOGICAL_H};
        SDL_RenderFillRect(ui->r, &full);
    } else {
        set_col(ui->r, 0, 0, 0, 255);
        SDL_RenderClear(ui->r);
    }

    int bx = (int)lroundf(app->zoom_origin_x + ((float)PREVIEW_BANNER_X - app->zoom_origin_x) * e);
    int by = (int)lroundf(app->zoom_origin_y + ((float)PREVIEW_BANNER_Y - app->zoom_origin_y) * e);
    int bw = (int)lroundf(app->zoom_origin_w + ((float)PREVIEW_BANNER_W - app->zoom_origin_w) * e);
    int bh = (int)lroundf(app->zoom_origin_h + ((float)PREVIEW_BANNER_H - app->zoom_origin_h) * e);
    draw_channel_banner_art(ui, ch, bx, by, bw, bh, ticks, e > 0.45f);

    if (ui->assets.preview_tv_frame) {
        if (e < 0.999f) {
            Uint8 fa = (Uint8)(e * 255.0f);
            SDL_SetTextureAlphaMod(ui->assets.preview_tv_frame, fa);
            draw_tex(ui->r, ui->assets.preview_tv_frame, PREVIEW_FRAME_X, PREVIEW_FRAME_Y,
                     PREVIEW_FRAME_W, PREVIEW_FRAME_H);
            SDL_SetTextureAlphaMod(ui->assets.preview_tv_frame, 255);
        } else {
            draw_tex(ui->r, ui->assets.preview_tv_frame, PREVIEW_FRAME_X, PREVIEW_FRAME_Y,
                     PREVIEW_FRAME_W, PREVIEW_FRAME_H);
        }
    }

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    int bob = (int)(3.0 * sin((double)ticks * 0.005));
    if (e > 0.7f) {
        Uint8 aa = (Uint8)(((e - 0.7f) / 0.3f) * 255.0f);
        if (ui->assets.arrow_left) {
            bool hl = point_in_circle(px, py, PREVIEW_PREV_CX, PREVIEW_PREV_CY, PREVIEW_ARROW_R);
            SDL_SetTextureAlphaMod(ui->assets.arrow_left, aa);
            draw_tex_centered(ui->r, ui->assets.arrow_left, PREVIEW_PREV_CX - bob, PREVIEW_PREV_CY,
                              hl ? 44 : 38, hl ? 80 : 70);
            SDL_SetTextureAlphaMod(ui->assets.arrow_left, 255);
        }
        if (ui->assets.arrow_right) {
            bool hr = point_in_circle(px, py, PREVIEW_NEXT_CX, PREVIEW_NEXT_CY, PREVIEW_ARROW_R);
            SDL_SetTextureAlphaMod(ui->assets.arrow_right, aa);
            draw_tex_centered(ui->r, ui->assets.arrow_right, PREVIEW_NEXT_CX + bob, PREVIEW_NEXT_CY,
                              hr ? 44 : 38, hr ? 80 : 70);
            SDL_SetTextureAlphaMod(ui->assets.arrow_right, 255);
        }
    }

    /* Bottom metallic tray slides up smoothly */
    int tray_dy = (int)lroundf((1.0f - e) * 210.0f);
    if (ui->assets.dock_bottom_bar) {
        draw_tex(ui->r, ui->assets.dock_bottom_bar, 0, DOCK_Y + tray_dy, LOGICAL_W, DOCK_H);
    } else {
        set_col(ui->r, 214, 220, 228, 255);
        SDL_Rect tray = {0, 536 + tray_dy, LOGICAL_W, 184};
        SDL_RenderFillRect(ui->r, &tray);
        set_col(ui->r, 64, 192, 248, 255);
        SDL_Rect rim = {0, 536 + tray_dy, LOGICAL_W, 3};
        SDL_RenderFillRect(ui->r, &rim);
    }

    int back_w = (int)lroundf(290.0f * app->preview_back_scale);
    int back_h = (int)lroundf(84.0f * app->preview_back_scale);
    int start_w = (int)lroundf(290.0f * app->preview_start_scale);
    int start_h = (int)lroundf(84.0f * app->preview_start_scale);

    if (ui->assets.btn_wii_menu) {
        draw_tex_centered(ui->r, ui->assets.btn_wii_menu, 415, 616 + tray_dy, back_w, back_h);
    } else {
        draw_pill_button(ui, PREVIEW_BACK_X, PREVIEW_BACK_Y + tray_dy, PREVIEW_BACK_W, PREVIEW_BACK_H,
                         "Wii Menu", app->hover_id == 200, false);
    }
    if (ui->assets.btn_start) {
        draw_tex_centered(ui->r, ui->assets.btn_start, 865, 616 + tray_dy, start_w, start_h);
    } else {
        draw_pill_button(ui, PREVIEW_START_X, PREVIEW_START_Y + tray_dy, PREVIEW_START_W, PREVIEW_START_H,
                         "Start", app->hover_id == 201, true);
    }
}

static void render_subscreen_frame(UIContext *ui, const AppState *app, const char *title) {
    draw_wii_background(ui);

    /* Authentic Wii metallic silver top bar & 3px cyan accent rim */
    if (ui->assets.wii_header_bar) {
        draw_tex(ui->r, ui->assets.wii_header_bar, 0, 0, LOGICAL_W, 96);
    } else {
        set_col(ui->r, 224, 228, 235, 255);
        SDL_Rect top = {0, 0, LOGICAL_W, 88};
        SDL_RenderFillRect(ui->r, &top);
        set_col(ui->r, 64, 194, 248, 255);
        SDL_Rect trim = {0, 88, LOGICAL_W, 3};
        SDL_RenderFillRect(ui->r, &trim);
    }
    draw_text(ui, ui->font_xl, title, 72, 22, (SDL_Color){86, 96, 112, 255}, 0, 0);

    /* Authentic Wii metallic silver bottom bar & Back capsule */
    if (ui->assets.wii_footer_bar) {
        draw_tex(ui->r, ui->assets.wii_footer_bar, 0, 584, LOGICAL_W, 136);
    } else {
        set_col(ui->r, 212, 218, 226, 255);
        SDL_Rect bot = {0, 588, LOGICAL_W, 132};
        SDL_RenderFillRect(ui->r, &bot);
        set_col(ui->r, 64, 194, 248, 255);
        SDL_Rect brim = {0, 588, LOGICAL_W, 3};
        SDL_RenderFillRect(ui->r, &brim);
    }

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    bool h_back = point_in_rect(px, py, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H);
    draw_pill_button(ui, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H, "Back", h_back, false);
}

static void render_wii_options(UIContext *ui, const AppState *app) {
    draw_wii_background(ui);

    if (ui->assets.wii_header_bar) {
        draw_tex(ui->r, ui->assets.wii_header_bar, 0, 0, LOGICAL_W, 96);
    } else {
        set_col(ui->r, 224, 228, 235, 255);
        SDL_Rect top = {0, 0, LOGICAL_W, 88};
        SDL_RenderFillRect(ui->r, &top);
        set_col(ui->r, 64, 194, 248, 255);
        SDL_Rect rim = {0, 88, LOGICAL_W, 3};
        SDL_RenderFillRect(ui->r, &rim);
    }
    draw_text(ui, ui->font_xl, "Wii Options", 80, 22, (SDL_Color){92, 100, 114, 255}, 0, 0);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    int w1 = (int)lroundf((float)OPT_CARD_W * app->opt_data_scale);
    int h1 = (int)lroundf((float)OPT_CARD_H * app->opt_data_scale);
    int w2 = (int)lroundf((float)OPT_CARD_W * app->opt_set_scale);
    int h2 = (int)lroundf((float)OPT_CARD_H * app->opt_set_scale);

    if (ui->assets.opt_data_mgmt) {
        draw_tex_centered(ui->r, ui->assets.opt_data_mgmt, OPT_DATA_CX, OPT_BUBBLE_CY, w1, h1);
    } else if (ui->assets.bubble_data_mgmt) {
        draw_tex_centered(ui->r, ui->assets.bubble_data_mgmt, OPT_DATA_CX, OPT_BUBBLE_CY, 316, 316);
        draw_text_centered_xy(ui, ui->font_tile, "Data Management", OPT_DATA_CX, OPT_BUBBLE_CY + 58,
                              (SDL_Color){62, 74, 92, 255});
    }

    if (ui->assets.opt_wii_settings) {
        draw_tex_centered(ui->r, ui->assets.opt_wii_settings, OPT_SET_CX, OPT_BUBBLE_CY, w2, h2);
    } else if (ui->assets.bubble_wii_settings) {
        draw_tex_centered(ui->r, ui->assets.bubble_wii_settings, OPT_SET_CX, OPT_BUBBLE_CY, 316, 316);
        draw_text_centered_xy(ui, ui->font_tile, "Wii Settings", OPT_SET_CX, OPT_BUBBLE_CY + 58,
                              (SDL_Color){62, 74, 92, 255});
    }

    /* Bottom bar with Back pill and Ver stamp */
    if (ui->assets.wii_footer_bar) {
        draw_tex(ui->r, ui->assets.wii_footer_bar, 0, 584, LOGICAL_W, 136);
    } else {
        set_col(ui->r, 212, 218, 226, 255);
        SDL_Rect bot = {0, 588, LOGICAL_W, 132};
        SDL_RenderFillRect(ui->r, &bot);
        set_col(ui->r, 64, 194, 248, 255);
        SDL_Rect brim = {0, 588, LOGICAL_W, 3};
        SDL_RenderFillRect(ui->r, &brim);
    }

    draw_pill_button(ui, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H, "Back",
                     point_in_rect(px, py, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H), false);
    draw_text(ui, ui->font_sm, "Ver. 4.3E (CafeOS)", 1204, 642,
              (SDL_Color){92, 104, 122, 255}, 2, 0);
}

static void render_data_mgmt(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Wii Data Management");

    static const int card_cx[3] = {264, 640, 1016};
    SDL_Texture *cards[3] = {
        ui->assets.dm_card_channels,
        ui->assets.dm_card_savedata,
        ui->assets.dm_card_nand,
    };
    static const char *fallback_labels[3] = {"Channels / Games", "Save Data & Mii", "BYO-NAND"};

    for (int i = 0; i < 3; i++) {
        int cw = (int)lroundf(320.0f * app->dm_scale[i]);
        int ch = (int)lroundf(250.0f * app->dm_scale[i]);
        if (cards[i]) {
            draw_tex_centered(ui->r, cards[i], card_cx[i], 304, cw, ch);
        } else {
            draw_pill_button(ui, card_cx[i] - 150, 240, 300, 100, fallback_labels[i],
                             app->hover_id == 310 + i, false);
        }
    }

    /* Clean frosted summary strip below cards */
    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 120, 466, 1040, 84);
    }
    char summary[256];
    snprintf(summary, sizeof(summary),
             "Titles: %d   |   Active Mii: %s   |   NAND: %s   |   Storage: %s",
             app->game_count,
             app->profiles[app->active_profile].name,
             app->sys.nand_present ? "READY" : "Not Installed",
             app->sys.storage_str);
    draw_text_centered_xy(ui, ui->font_sm, summary, 640, 508, (SDL_Color){68, 82, 102, 255});
}

static void render_library(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Game Library (Wii & GameCube)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool h_rescan = point_in_rect(px, py, 972, OPT_BACK_Y, 236, OPT_BACK_H);
    draw_pill_button(ui, 972, OPT_BACK_Y, 236, OPT_BACK_H, "Rescan USB", h_rescan, true);

    if (app->game_count == 0) {
        if (ui->assets.wii_dialog_box) {
            draw_tex(ui->r, ui->assets.wii_dialog_box, 160, 148, 960, 380);
        }
        if (ui->assets.disc_spinner) {
            draw_tex_centered(ui->r, ui->assets.disc_spinner, 640, 236, 92, 92);
        }
        draw_text_centered_xy(ui, ui->font_lg, "No Wii or GameCube titles found", 640, 314,
                              (SDL_Color){62, 76, 96, 255});
        draw_text(ui, ui->font_sm,
                  "Supported formats: .rvz, .wbfs, .iso, .gcm, .dol, .elf\n"
                  "Drop legal titles or homebrew into CafeOS/games/ (mounted at /media/games) or plug in USB.",
                  640, 366, (SDL_Color){96, 112, 134, 255}, 1, 820);
        return;
    }

    for (int i = 0; i < 4 && (app->library_scroll + i) < app->game_count; i++) {
        int gi = app->library_scroll + i;
        int ry = 122 + i * 108;
        bool hov = point_in_rect(px, py, 200, ry, 880, 86) || (app->library_selected == gi);
        SDL_Texture *row_tex = hov
            ? (ui->assets.home_btn_big_hover ? ui->assets.home_btn_big_hover : ui->assets.pill_hover)
            : (ui->assets.home_btn_big ? ui->assets.home_btn_big : ui->assets.pill_white);
        draw_tex_or_rect(ui->r, row_tex, 186, ry - 10, 908, 106,
                         hov ? 228 : 246, hov ? 245 : 248, 255, 255);
        if (ui->assets.disc_spinner) {
            draw_tex_centered(ui->r, ui->assets.disc_spinner, 250, ry + 43, 46, 46);
        }
        draw_text_single_line_fit(ui, ui->font_md, ui->font_sm, app->games[gi].title,
                                  294, ry + 30, (SDL_Color){46, 62, 86, 255}, 0, 560);
        char info[64];
        snprintf(info, sizeof(info), "%s  |  %u MB", app->games[gi].ext, app->games[gi].size_mb);
        draw_text(ui, ui->font_sm, info, 1036, ry + 33, (SDL_Color){96, 112, 134, 255}, 2, 0);
    }
}

static void render_profiles(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Mii Channel (Local Profiles)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool h_add = point_in_rect(px, py, 952, OPT_BACK_Y, 256, OPT_BACK_H);
    draw_pill_button(ui, 952, OPT_BACK_Y, 256, OPT_BACK_H, "+ New Mii", h_add, true);

    for (int i = 0; i < app->profile_count && i < 8; i++) {
        int col = i % 4;
        int row = i / 4;
        int x = 104 + col * 276;
        int y = 136 + row * 212;
        bool active = (i == app->active_profile);
        bool hov = point_in_rect(px, py, x, y, 244, 184);

        SDL_Texture *card_tex = ui->assets.wii_dialog_box
            ? ui->assets.wii_dialog_box
            : (hov ? ui->assets.pill_hover : ui->assets.pill_white);
        draw_tex_or_rect(ui->r, card_tex, x - 6, y - 6, 256, 196,
                         active ? 236 : 250, active ? 248 : 252, 255, 255);

        SDL_Texture *face = ui->assets.mii_faces[i % 3];
        if (face) {
            draw_tex_centered(ui->r, face, x + 122, y + 66, 84, 98);
        } else if (ui->assets.banner_mii) {
            draw_tex(ui->r, ui->assets.banner_mii, x + 44, y + 18, 156, 80);
        }

        draw_text_single_line_fit(ui, ui->font_md, ui->font_sm, app->profiles[i].name,
                                  x + 122, y + 124, (SDL_Color){48, 62, 82, 255}, 1, 210);
        if (active) {
            draw_text(ui, ui->font_xs, "ACTIVE", x + 122, y + 154,
                      (SDL_Color){34, 156, 232, 255}, 1, 0);
        }
    }
}

static void render_photo(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Photo Channel (Media & Screenshots)");
    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 160, 134, 960, 404);
    }
    if (ui->assets.banner_photo) {
        draw_tex_centered(ui->r, ui->assets.banner_photo, 640, 254, 340, 175);
    }
    draw_text(ui, ui->font_md,
              "Photo Channel Gallery\n"
              "Place PNG or JPEG images inside /var/lib/cafeos/media or /media/games to view photos.",
              640, 386, (SDL_Color){80, 94, 114, 255}, 1, 820);
}

static void render_wiimote(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Wiimote & Controller Sync");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    draw_text_centered_xy(ui, ui->font_md, app->sys.bt_status, 640, 136,
                          (SDL_Color){72, 88, 108, 255});

    for (int p = 0; p < 4; p++) {
        int x = 110 + p * 270;
        int y = 186;
        if (ui->assets.wii_dialog_box) {
            draw_tex(ui->r, ui->assets.wii_dialog_box, x - 6, y - 6, 260, 210);
        } else {
            set_col(ui->r, 248, 252, 255, 255);
            SDL_Rect fb = {x, y, 248, 198};
            SDL_RenderFillRect(ui->r, &fb);
        }

        char pl[32];
        snprintf(pl, sizeof(pl), "Player %d", p + 1);
        draw_text(ui, ui->font_md, pl, x + 124, y + 26, (SDL_Color){48, 62, 82, 255}, 1, 0);

        if (ui->assets.home_bat_outline) {
            int bx = x + 96, by = y + 84;
            draw_tex(ui->r, ui->assets.home_bat_outline, bx, by, 54, 26);
            if (p == 0 && ui->assets.home_bat_pip) {
                for (int pip = 0; pip < 4; pip++) {
                    draw_tex(ui->r, ui->assets.home_bat_pip, bx + 6 + pip * 9, by + 5, 7, 16);
                }
            }
        }
        draw_text(ui, ui->font_xs, p == 0 ? "Pointer / Active" : "Standby",
                  x + 124, y + 140, (SDL_Color){98, 114, 134, 255}, 1, 0);
    }

    bool h_pair = point_in_rect(px, py, 240, 456, 360, 68);
    bool h_pt = point_in_rect(px, py, 680, 456, 360, 68);
    draw_pill_button(ui, 240, 456, 360, 68, "Scan & Pair Wiimote", h_pair, true);
    draw_pill_button(ui, 680, 456, 360, 68,
                     app->bt_passthrough ? "BT Passthrough: ON" : "BT Passthrough: OFF",
                     h_pt, false);
}

static void render_nand(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "BYO-NAND & vWii Loader (nn_cmpt)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 140, 140, 1000, 392);
    }

    draw_text(ui, ui->font_md,
              "CafeOS ships 100% clean-room with zero copyrighted Nintendo files.\n"
              "If you own a real Wii, copy your own BootMii/Dolphin NAND dump to:\n"
              "    /var/lib/cafeos/nand",
              640, 192, (SDL_Color){56, 68, 86, 255}, 1, 880);

    char st[128];
    snprintf(st, sizeof(st), "Detected User NAND: %s",
             app->sys.nand_present ? "READY (/var/lib/cafeos/nand/sys/uid.sys found)" : "Not installed");
    draw_text_centered_xy(ui, ui->font_md, st, 640, 336,
                          app->sys.nand_present ? (SDL_Color){35, 148, 82, 255}
                                                : (SDL_Color){175, 86, 62, 255});

    bool h_boot = point_in_rect(px, py, 240, 410, 360, 66);
    bool h_ipc = point_in_rect(px, py, 680, 410, 360, 66);
    draw_pill_button(ui, 240, 410, 360, 66, "Boot User NAND Menu", h_boot, app->sys.nand_present);
    draw_pill_button(ui, 680, 410, 360, 66, "Open CafeOS IPC Monitor", h_ipc, false);
}

static void render_messages(UIContext *ui, const AppState *app) {
    if (ui->assets.msg_board_bg) {
        SDL_RenderCopy(ui->r, ui->assets.msg_board_bg, NULL, NULL);
    } else {
        draw_wii_background(ui);
        set_col(ui->r, 224, 234, 245, 255);
        SDL_Rect bg = {0, 0, LOGICAL_W, 560};
        SDL_RenderFillRect(ui->r, &bg);
    }

    draw_text(ui, ui->font_xl, "Wii Message Board", 80, 26, (SDL_Color){78, 92, 114, 255}, 0, 0);

    /* Today's Play History Memo on left */
    draw_tex_or_rect(ui->r, ui->assets.msg_memo_card, 60, 88, 420, 440, 252, 250, 238, 255);
    if (ui->assets.msg_pin_red) {
        draw_tex(ui->r, ui->assets.msg_pin_red, 257, 94, 26, 26);
    }
    draw_text(ui, ui->font_md, "Today's Play History", 270, 128, (SDL_Color){98, 86, 64, 255}, 1, 0);
    char memo[160];
    snprintf(memo, sizeof(memo), "Console: %s\nActive Mii: %s\nTitles Found: %d\nMCP IPC: %s",
             app->console_name,
             app->profiles[app->active_profile].name,
             app->game_count,
             app->cafe_ipc.connected ? "ONLINE" : "LOCAL");
    draw_text(ui, ui->font_sm, memo, 110, 196, (SDL_Color){106, 98, 82, 255}, 0, 320);

    /* Mail envelope cards on right */
    for (int i = 0; i < 5 && (app->messages_scroll + i) < app->message_count; i++) {
        int mi = app->messages_scroll + i;
        int ry = 106 + i * 82;
        draw_tex_or_rect(ui->r, ui->assets.msg_envelope_card, 475, ry - 9, 740, 86,
                         250, 252, 255, 255);
        if (ui->assets.msg_pin_red) {
            draw_tex(ui->r, ui->assets.msg_pin_red, 1182, ry + 4, 22, 22);
        }
        draw_text(ui, ui->font_xs, app->messages[mi].date_str, 596, ry + 10,
                  (SDL_Color){40, 138, 210, 255}, 0, 0);
        draw_text(ui, ui->font_sm, app->messages[mi].text, 596, ry + 32,
                  (SDL_Color){52, 62, 78, 255}, 0, 580);
    }

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    if (!ui->assets.msg_board_bg) {
        set_col(ui->r, 212, 218, 226, 255);
        SDL_Rect bot = {0, 560, LOGICAL_W, 160};
        SDL_RenderFillRect(ui->r, &bot);
        set_col(ui->r, 64, 194, 248, 255);
        SDL_Rect brim = {0, 560, LOGICAL_W, 3};
        SDL_RenderFillRect(ui->r, &brim);
    }
    bool h_back = point_in_rect(px, py, MSG_BACK_X, MSG_BACK_Y, MSG_BACK_W, MSG_BACK_H);
    if (ui->assets.btn_wii_menu) {
        int bw = h_back ? MSG_BACK_W + 10 : MSG_BACK_W;
        int bh = h_back ? MSG_BACK_H + 4 : MSG_BACK_H;
        draw_tex_centered(ui->r, ui->assets.btn_wii_menu,
                          MSG_BACK_X + MSG_BACK_W / 2, MSG_BACK_Y + MSG_BACK_H / 2, bw, bh);
    } else if (ui->assets.msg_btn_wii) {
        draw_tex_centered(ui->r, ui->assets.msg_btn_wii, 128, 636, h_back ? 96 : 88, h_back ? 96 : 88);
    } else {
        draw_pill_button(ui, MSG_BACK_X, MSG_BACK_Y, MSG_BACK_W, MSG_BACK_H, "Wii Menu", h_back, false);
    }
    if (ui->assets.msg_btn_wii && ui->assets.btn_wii_menu) {
        draw_tex_centered(ui->r, ui->assets.msg_btn_wii, 344, 636, 76, 76);
    }
    if (ui->assets.msg_btn_cal) {
        draw_tex_centered(ui->r, ui->assets.msg_btn_cal, 1020, 636, 78, 78);
    }
    if (ui->assets.msg_btn_memo) {
        draw_tex_centered(ui->r, ui->assets.msg_btn_memo, 1126, 636, 78, 78);
    }
}

static void render_setup(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Wii Initial Setup Wizard");
    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 68, 114, 1144, 446);
    }
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    static const char *langs[] = {"English", "Türkçe", "Deutsch", "Français", "Español", "Japanese"};
    char step_hdr[64];
    snprintf(step_hdr, sizeof(step_hdr), "Step %d of 4", app->setup_step + 1);
    draw_text(ui, ui->font_md, step_hdr, 1120, 132, (SDL_Color){42, 148, 225, 255}, 2, 0);

    if (app->setup_step == 0) {
        draw_text(ui, ui->font_lg, "Select Language", 110, 148, (SDL_Color){48, 60, 78, 255}, 0, 0);
        for (int i = 0; i < 6; i++) {
            int col = i % 3, row = i / 3;
            int bx = 110 + col * 356, by = 220 + row * 100;
            draw_pill_button(ui, bx, by, 320, 72, langs[i],
                             point_in_rect(px, py, bx, by, 320, 72) || app->language_idx == i,
                             app->language_idx == i);
        }
    } else if (app->setup_step == 1) {
        draw_text(ui, ui->font_lg, "Console Nickname", 110, 148, (SDL_Color){48, 60, 78, 255}, 0, 0);
        char cur[96];
        snprintf(cur, sizeof(cur), "Current Nickname: %s", app->console_name);
        draw_text(ui, ui->font_md, cur, 110, 214, (SDL_Color){42, 138, 210, 255}, 0, 0);
        static const char *presets[] = {"Wii", "CafeOS Wii", "Living Room Wii", "Retro Console"};
        for (int i = 0; i < 4; i++) {
            int col = i % 2, row = i / 2;
            int bx = 110 + col * 520, by = 280 + row * 96;
            bool sel = (strcmp(app->console_name, presets[i]) == 0);
            draw_pill_button(ui, bx, by, 480, 68, presets[i],
                             point_in_rect(px, py, bx, by, 480, 68) || sel, sel);
        }
    } else if (app->setup_step == 2) {
        draw_text(ui, ui->font_lg, "Screen Aspect Ratio", 110, 148, (SDL_Color){48, 60, 78, 255}, 0, 0);
        draw_pill_button(ui, 140, 260, 440, 96, "Standard (4:3)",
                         point_in_rect(px, py, 140, 260, 440, 96) || !app->widescreen_16_9,
                         !app->widescreen_16_9);
        draw_pill_button(ui, 700, 260, 440, 96, "Widescreen (16:9)",
                         point_in_rect(px, py, 700, 260, 440, 96) || app->widescreen_16_9,
                         app->widescreen_16_9);
    } else {
        draw_text(ui, ui->font_lg, "Setup Complete!", 110, 148, (SDL_Color){38, 148, 86, 255}, 0, 0);
        char summary[256];
        snprintf(summary, sizeof(summary),
                 "Language: %s\nConsole Nickname: %s\nAspect Ratio: %s\n\nSelect Confirm to save and return to Wii Menu.",
                 langs[app->language_idx % 6], app->console_name,
                 app->widescreen_16_9 ? "Widescreen (16:9)" : "Standard (4:3)");
        draw_text(ui, ui->font_md, summary, 110, 224, (SDL_Color){56, 68, 86, 255}, 0, 1000);
    }

    draw_pill_button(ui, 976, 616, 240, 60,
                     app->setup_step == 3 ? "Confirm" : "Next >",
                     point_in_rect(px, py, 976, 616, 240, 60), true);
}

static void render_settings(UIContext *ui, const AppState *app) {
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Page 1 / Page 2 stacked glossy horizontal Wii System Settings bars */
    if (app->settings_tab < 0) {
        draw_wii_background(ui);

        /* Top dark bar with white "Wii System Settings" folder tab + Ver. 4.3E stamp */
        if (ui->assets.settings_dark_hdr) {
            draw_tex(ui->r, ui->assets.settings_dark_hdr, 0, 0, LOGICAL_W, 88);
        } else {
            set_col(ui->r, 42, 46, 54, 255);
            SDL_Rect top_bar = {0, 0, LOGICAL_W, 86};
            SDL_RenderFillRect(ui->r, &top_bar);
            set_col(ui->r, 172, 182, 198, 255);
            SDL_Rect top_rim = {0, 84, LOGICAL_W, 2};
            SDL_RenderFillRect(ui->r, &top_rim);
        }
        if (ui->assets.settings_hdr_tab) {
            draw_tex(ui->r, ui->assets.settings_hdr_tab, 84, 16, 460, 72);
        } else {
            set_col(ui->r, 236, 239, 244, 255);
            SDL_Rect hdr_tab = {88, 16, 450, 70};
            SDL_RenderFillRect(ui->r, &hdr_tab);
        }

        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Wii System Settings %d", app->settings_page + 1);
        draw_text(ui, ui->font_lg, hdr, 338, 34, (SDL_Color){82, 92, 108, 255}, 1, 0);
        draw_text(ui, ui->font_sm, "Ver. 4.3E (CafeOS)", 1200, 36, (SDL_Color){222, 228, 238, 255}, 2, 0);

        static const char *labels[8] = {
            "System & CafeOS IPC", "Internet / Wi-Fi",
            "Screen & Sound", "Wiimote & Bluetooth",
            "Initial Setup Wizard", "Console Power",
            "Data Management", "About CafeOS"
        };
        static const char *subs[8] = {
            "Kernel, RAM & /run/cafeos/dev/mcp", "NetworkManager & Wi-Fi Scan",
            "Aspect Ratio, Volume & Menu Audio", "BlueZ Pairing & Passthrough",
            "Language, Nickname & Display Setup", "Restart or Shut Down Console",
            "Games, Profiles & BYO-NAND", "RAMPID / PFID & .rpl Modules"
        };

        int base = app->settings_page * 4;
        for (int i = 0; i < 4; i++) {
            int bx = 240;
            int by = 122 + i * 108;
            int bw = 800;
            int bh = 84;
            bool hov = point_in_rect(px, py, bx, by, bw, bh);
            SDL_Texture *bar = hov
                ? (ui->assets.settings_bar_hover ? ui->assets.settings_bar_hover : ui->assets.pill_hover)
                : (ui->assets.settings_bar_idle ? ui->assets.settings_bar_idle : ui->assets.pill_white);
            if (bar) {
                draw_tex(ui->r, bar, bx, by - 4, bw, 92);
            } else {
                draw_pill_button(ui, bx, by, bw, bh, labels[base + i], hov, false);
            }
            draw_text(ui, ui->font_md, labels[base + i], bx + 48, by + 28,
                      (SDL_Color){54, 68, 92, 255}, 0, 360);
            draw_text(ui, ui->font_xs, subs[base + i], bx + bw - 44, by + 33,
                      (SDL_Color){106, 120, 140, 255}, 2, 340);
        }

        if (app->settings_page > 0 && ui->assets.arrow_left) {
            draw_tex_centered(ui->r, ui->assets.arrow_left, 110, 338, 42, 78);
        }
        if (app->settings_page < 1 && ui->assets.arrow_right) {
            draw_tex_centered(ui->r, ui->assets.arrow_right, 1170, 338, 42, 78);
        }

        /* Dark bottom tray matching authentic Wii System Settings */
        if (ui->assets.settings_dark_ftr) {
            draw_tex(ui->r, ui->assets.settings_dark_ftr, 0, 588, LOGICAL_W, 132);
        } else {
            set_col(ui->r, 42, 46, 54, 255);
            SDL_Rect bot_bar = {0, 588, LOGICAL_W, 132};
            SDL_RenderFillRect(ui->r, &bot_bar);
            set_col(ui->r, 172, 182, 198, 255);
            SDL_Rect bot_rim = {0, 588, LOGICAL_W, 2};
            SDL_RenderFillRect(ui->r, &bot_rim);
        }

        draw_pill_button(ui, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H, "Back",
                         point_in_rect(px, py, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H), false);

        /* [1] [2] page indicators on bottom right */
        for (int p = 0; p < 2; p++) {
            int pbx = 1086 + p * 56;
            int pby = 628;
            bool act = (app->settings_page == p);
            SDL_Texture *ptile = act ? ui->assets.pill_white : ui->assets.settings_tile;
            if (ptile) {
                draw_tex(ui->r, ptile, pbx, pby, 46, 36);
            } else {
                set_col(ui->r, act ? 236 : 84, act ? 242 : 90, act ? 250 : 102, 255);
                SDL_Rect box = {pbx, pby, 46, 36};
                SDL_RenderFillRect(ui->r, &box);
            }
            char num[4];
            snprintf(num, sizeof(num), "%d", p + 1);
            draw_text_centered_xy(ui, ui->font_md, num, pbx + 23, pby + 18,
                                  act ? (SDL_Color){42, 54, 72, 255} : (SDL_Color){200, 208, 220, 255});
        }
        return;
    }

    render_subscreen_frame(ui, app, "Wii System Settings");
    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 68, 114, 1144, 446);
    }

    char line[320];
    switch (app->settings_tab) {
        case 0: /* System & CafeOS IPC */
        case 7: /* About CafeOS */
            snprintf(line, sizeof(line), "Kernel: %s (%s)  |  Mem: %s  |  Dolphin: %s",
                     app->sys.kernel, app->sys.arch, app->sys.mem_str,
                     app->sys.dolphin_available ? "READY" : "Not Installed");
            draw_text(ui, ui->font_sm, line, 100, 134, (SDL_Color){50, 62, 80, 255}, 0, 1080);

            snprintf(line, sizeof(line), "CAFE-IOS /run/cafeos/dev/mcp: %s  |  Epoch: %lld s (%s)",
                     app->cafe_ipc.connected ? "CONNECTED" : "FALLBACK",
                     app->cafe_ipc.cafe_epoch_sec, app->cafe_ipc.epoch_iso);
            draw_text(ui, ui->font_sm, line, 100, 174, (SDL_Color){24, 128, 195, 255}, 0, 1080);

            for (int r = 0; r < app->cafe_ipc.rampid_count && r < 8; r++) {
                const CafeRampidRow *row = &app->cafe_ipc.rampids[r];
                snprintf(line, sizeof(line), "RAMPID %d  %-11s  PFID=%-2d  %-32s  [%s]  %s",
                         row->rampid, row->ios_name, row->bound_pfid, row->mem_range, row->status, row->desc);
                draw_text(ui, ui->font_xs, line, 100, 214 + r * 32, (SDL_Color){48, 60, 78, 255}, 0, 1080);
            }
            snprintf(line, sizeof(line), "Loaded .rpl modules (%d): coreinit, proc_ui, sysapp, erreula, gx2, vpad, padscore, sndcore2, nn_cmpt, nn_act, nn_pdm",
                     app->cafe_ipc.module_count);
            draw_text(ui, ui->font_xs, line, 100, 492, (SDL_Color){88, 102, 120, 255}, 0, 1080);
            break;
        case 1: /* Internet / Wi-Fi */
            snprintf(line, sizeof(line), "Status: %s   |   IP: %s", app->sys.wifi_status, app->sys.ip_str);
            draw_text(ui, ui->font_md, line, 110, 160, (SDL_Color){50, 62, 80, 255}, 0, 1040);
            draw_pill_button(ui, 110, 224, 240, 54, "Scan Wi-Fi",
                             point_in_rect(px, py, 110, 224, 240, 54), true);
            for (int w = 0; w < app->wifi_count && w < 5; w++) {
                snprintf(line, sizeof(line), "%s  (%s, %s)",
                         app->wifi_nets[w].ssid, app->wifi_nets[w].signal, app->wifi_nets[w].security);
                draw_text(ui, ui->font_sm, line, 110, 304 + w * 42, (SDL_Color){60, 74, 92, 255}, 0, 0);
            }
            break;
        case 2: /* Screen & Sound */
            snprintf(line, sizeof(line), "Master Volume: %d%%", app->sys.volume_pct);
            draw_text(ui, ui->font_md, line, 110, 152, (SDL_Color){50, 62, 80, 255}, 0, 0);
            {
                bool h_vm = point_in_rect(px, py, 110, 206, 140, 54);
                bool h_vp = point_in_rect(px, py, 270, 206, 140, 54);
                if (ui->assets.btn_minus && ui->assets.btn_plus) {
                    draw_pill_button(ui, 110, 206, 140, 54, "", h_vm, false);
                    draw_tex(ui->r, ui->assets.btn_minus, 122, 213, 40, 40);
                    draw_text(ui, ui->font_md, "Vol", 174, 220, (SDL_Color){48, 60, 80, 255}, 0, 0);
                    draw_pill_button(ui, 270, 206, 140, 54, "", h_vp, true);
                    draw_tex(ui->r, ui->assets.btn_plus, 282, 213, 40, 40);
                    draw_text(ui, ui->font_md, "Vol", 334, 220, (SDL_Color){255, 255, 255, 255}, 0, 0);
                } else {
                    draw_pill_button(ui, 110, 206, 140, 54, "Vol -", h_vm, false);
                    draw_pill_button(ui, 270, 206, 140, 54, "Vol +", h_vp, true);
                }
            }
            draw_pill_button(ui, 110, 286, 300, 56,
                             app->ambient_sound ? "Menu Music: ON" : "Menu Music: OFF",
                             point_in_rect(px, py, 110, 286, 300, 56), false);
            draw_pill_button(ui, 440, 286, 300, 56,
                             app->sfx_sound ? "Menu SFX: ON" : "Menu SFX: OFF",
                             point_in_rect(px, py, 440, 286, 300, 56), false);
            draw_pill_button(ui, 110, 372, 340, 56,
                             app->widescreen_16_9 ? "Aspect Ratio: 16:9" : "Aspect Ratio: 4:3",
                             point_in_rect(px, py, 110, 372, 340, 56), true);
            break;
        case 3: /* Wiimote & Bluetooth */
            snprintf(line, sizeof(line), "Adapter: %s", app->sys.bt_status);
            draw_text(ui, ui->font_md, line, 110, 162, (SDL_Color){50, 62, 80, 255}, 0, 1040);
            draw_pill_button(ui, 110, 240, 320, 60, "Scan & Pair Wiimote",
                             point_in_rect(px, py, 110, 240, 320, 60), true);
            draw_pill_button(ui, 460, 240, 380, 60,
                             app->bt_passthrough ? "BT Passthrough: ON" : "BT Passthrough: OFF",
                             point_in_rect(px, py, 460, 240, 380, 60), false);
            break;
        case 5: /* Console Power */
            draw_text(ui, ui->font_md, "Console Power Controls:", 110, 180, (SDL_Color){50, 62, 80, 255}, 0, 0);
            draw_pill_button(ui, 110, 260, 260, 64, "Restart Console",
                             point_in_rect(px, py, 110, 260, 260, 64), false);
            draw_pill_button(ui, 410, 260, 260, 64, "Shut Down",
                             point_in_rect(px, py, 410, 260, 260, 64), true);
            break;
    }
}

static void render_error_display(UIContext *ui, const AppState *app);

static void render_screen_content(UIContext *ui, const AppState *app, ScreenId scr, uint32_t ticks) {
    switch (scr) {
        case SCREEN_HEALTH:          render_health(ui, ticks); break;
        case SCREEN_GRID:            render_grid(ui, app, ticks); break;
        case SCREEN_CHANNEL_PREVIEW: render_channel_preview(ui, app, ticks); break;
        case SCREEN_WII_OPTIONS:     render_wii_options(ui, app); break;
        case SCREEN_DATA_MGMT:       render_data_mgmt(ui, app); break;
        case SCREEN_LIBRARY:         render_library(ui, app); break;
        case SCREEN_MII_PROFILES:    render_profiles(ui, app); break;
        case SCREEN_PHOTO:           render_photo(ui, app); break;
        case SCREEN_WIIMOTE:         render_wiimote(ui, app); break;
        case SCREEN_NAND:            render_nand(ui, app); break;
        case SCREEN_SETTINGS:        render_settings(ui, app); break;
        case SCREEN_SETUP:           render_setup(ui, app); break;
        case SCREEN_MESSAGES:        render_messages(ui, app); break;
        case SCREEN_ERROR_DISPLAY:   render_error_display(ui, app); break;
        case SCREEN_HOME_MENU:       render_grid(ui, app, ticks); break;
    }
}

static void render_home_menu(UIContext *ui, const AppState *app, uint32_t ticks) {
    ScreenId bg_scr = (app->prev_screen == SCREEN_HOME_MENU) ? SCREEN_GRID : app->prev_screen;
    render_screen_content(ui, app, bg_scr, ticks);

    float e = ease_out_cubic(app->home_anim > 0.0f ? app->home_anim : 1.0f);
    Uint8 overlay_a = (Uint8)(e * 255.0f);
    if (ui->assets.home_bg_scanlines) {
        SDL_SetTextureAlphaMod(ui->assets.home_bg_scanlines, overlay_a);
        SDL_RenderCopy(ui->r, ui->assets.home_bg_scanlines, NULL, NULL);
        SDL_SetTextureAlphaMod(ui->assets.home_bg_scanlines, 255);
    } else {
        set_col(ui->r, 12, 14, 18, (Uint8)(e * 218.0f));
        SDL_Rect full = {0, 0, LOGICAL_W, LOGICAL_H};
        SDL_RenderFillRect(ui->r, &full);
    }

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Top black band + white HOME Menu title + [House] Close pill */
    int top_y = (int)lroundf((e - 1.0f) * 112.0f);
    if (ui->assets.home_header) {
        SDL_SetTextureAlphaMod(ui->assets.home_header, overlay_a);
        draw_tex(ui->r, ui->assets.home_header, 0, top_y, LOGICAL_W, 108);
        SDL_SetTextureAlphaMod(ui->assets.home_header, 255);
    } else {
        set_col(ui->r, 0, 0, 0, (Uint8)(e * 238.0f));
        SDL_Rect top_band = {0, top_y, LOGICAL_W, 108};
        SDL_RenderFillRect(ui->r, &top_band);
        set_col(ui->r, 178, 186, 198, overlay_a);
        SDL_Rect top_line = {0, top_y + 108, LOGICAL_W, 2};
        SDL_RenderFillRect(ui->r, &top_line);
    }

    draw_text(ui, ui->font_xl, "HOME Menu", 46, top_y + 30, (SDL_Color){255, 255, 255, overlay_a}, 0, 0);
    if (app->game_running && app->active_game_title[0]) {
        draw_text_single_line_fit(ui, ui->font_md, ui->font_sm, app->active_game_title,
                                  318, top_y + 42, (SDL_Color){166, 224, 255, overlay_a}, 0, 620);
    }

    bool h_close = point_in_rect(px, py, HOME_CLOSE_X, HOME_CLOSE_Y, HOME_CLOSE_W, HOME_CLOSE_H);
    SDL_Texture *close_tex = (h_close && ui->assets.home_btn_close_hover)
        ? ui->assets.home_btn_close_hover : ui->assets.home_btn_close;
    int cw = h_close ? HOME_CLOSE_W + 8 : HOME_CLOSE_W;
    int ch = h_close ? HOME_CLOSE_H + 4 : HOME_CLOSE_H;
    int ccx = HOME_CLOSE_X + HOME_CLOSE_W / 2;
    int ccy = top_y + HOME_CLOSE_Y + HOME_CLOSE_H / 2;
    if (close_tex) {
        SDL_SetTextureAlphaMod(close_tex, overlay_a);
        draw_tex_centered(ui->r, close_tex, ccx, ccy, cw, ch);
        SDL_SetTextureAlphaMod(close_tex, 255);
    } else {
        draw_pill_button(ui, HOME_CLOSE_X, top_y + HOME_CLOSE_Y, HOME_CLOSE_W, HOME_CLOSE_H, "Close", h_close, false);
    }
    draw_text_centered_xy(ui, ui->font_md, "Close", ccx + 22, ccy - 1,
                          (SDL_Color){60, 68, 82, overlay_a});

    /* Center 3 authentic puffy glossy white/ice-blue Wii HOME capsules */
    struct { int x, y; const char *label; } caps[3] = {
        {HOME_MENU_X,  HOME_MENU_Y,  "Wii Menu"},
        {HOME_RESET_X, HOME_RESET_Y, "Reset"},
        {HOME_GUIDE_X, HOME_GUIDE_Y, "Operations Guide"},
    };
    for (int i = 0; i < 3; i++) {
        bool h = point_in_rect(px, py, caps[i].x, caps[i].y, HOME_BTN_W, HOME_BTN_H);
        int bw = h ? HOME_BTN_W + 14 : HOME_BTN_W;
        int bh = h ? HOME_BTN_H + 6 : HOME_BTN_H;
        int cx = caps[i].x + HOME_BTN_W / 2;
        int cy = caps[i].y + HOME_BTN_H / 2;
        SDL_Texture *btex = (h && ui->assets.home_btn_big_hover)
            ? ui->assets.home_btn_big_hover : ui->assets.home_btn_big;
        if (btex) {
            SDL_SetTextureAlphaMod(btex, overlay_a);
            draw_tex_centered(ui->r, btex, cx, cy, bw, bh);
            SDL_SetTextureAlphaMod(btex, 255);
        } else {
            draw_pill_button(ui, caps[i].x + 16, caps[i].y + 16, HOME_BTN_W - 32, HOME_BTN_H - 32,
                             caps[i].label, h, false);
        }
        draw_text_centered_xy(ui, ui->font_lg, caps[i].label, cx, cy - 2,
                              (SDL_Color){56, 70, 98, overlay_a});
    }

    /* Bottom black band + Wiimote sticking up + P1|P2|P3|P4 pill + Wii Remote Settings */
    int bot_off = (int)lroundf((1.0f - e) * 168.0f);
    int bot_y = 566 + bot_off;
    if (ui->assets.home_footer) {
        SDL_SetTextureAlphaMod(ui->assets.home_footer, overlay_a);
        draw_tex(ui->r, ui->assets.home_footer, 0, bot_y, LOGICAL_W, 720 - 566);
        SDL_SetTextureAlphaMod(ui->assets.home_footer, 255);
    } else {
        set_col(ui->r, 0, 0, 0, (Uint8)(e * 242.0f));
        SDL_Rect bot_band = {0, bot_y, LOGICAL_W, 720 - 566};
        SDL_RenderFillRect(ui->r, &bot_band);
        set_col(ui->r, 178, 186, 198, overlay_a);
        SDL_Rect bot_line = {0, bot_y, LOGICAL_W, 2};
        SDL_RenderFillRect(ui->r, &bot_line);
    }

    /* Rounded P1 | P2 | P3 | P4 battery strip sitting on divider line */
    int bar_x = 348, bar_y = bot_y - 20, bar_w = 688, bar_h = 42;
    if (ui->assets.home_pbar_bg) {
        SDL_SetTextureAlphaMod(ui->assets.home_pbar_bg, overlay_a);
        draw_tex(ui->r, ui->assets.home_pbar_bg, bar_x, bar_y, bar_w, bar_h);
        SDL_SetTextureAlphaMod(ui->assets.home_pbar_bg, 255);
    } else {
        set_col(ui->r, 14, 16, 20, (Uint8)(e * 245.0f));
        SDL_Rect bar_bg = {bar_x, bar_y, bar_w, bar_h};
        SDL_RenderFillRect(ui->r, &bar_bg);
        set_col(ui->r, 172, 180, 194, overlay_a);
        SDL_RenderDrawRect(ui->r, &bar_bg);
    }

    SDL_Texture *ptex[4] = {
        ui->assets.home_p1, ui->assets.home_p2, ui->assets.home_p3, ui->assets.home_p4
    };
    int col_w = bar_w / 4;
    for (int p = 0; p < 4; p++) {
        int sx = bar_x + p * col_w;
        if (p > 0 && !ui->assets.home_pbar_bg) {
            set_col(ui->r, 152, 160, 174, overlay_a);
            SDL_Rect div_l = {sx, bar_y + 4, 2, bar_h - 8};
            SDL_RenderFillRect(ui->r, &div_l);
        }
        if (ptex[p]) {
            SDL_SetTextureAlphaMod(ptex[p], overlay_a);
            draw_tex(ui->r, ptex[p], sx + 18, bar_y + 8, 52, 26);
            SDL_SetTextureAlphaMod(ptex[p], 255);
        } else {
            char pl[8];
            snprintf(pl, sizeof(pl), "P%d", p + 1);
            draw_text(ui, ui->font_md, pl, sx + 22, bar_y + 7,
                      p == 0 ? (SDL_Color){245, 248, 255, overlay_a}
                             : (SDL_Color){114, 120, 132, overlay_a},
                      0, 0);
        }

        int bx = sx + 74, by = bar_y + 7;
        if (ui->assets.home_bat_outline) {
            SDL_SetTextureAlphaMod(ui->assets.home_bat_outline,
                                   p == 0 ? overlay_a : (Uint8)(overlay_a * 0.45f));
            draw_tex(ui->r, ui->assets.home_bat_outline, bx, by, 54, 26);
            SDL_SetTextureAlphaMod(ui->assets.home_bat_outline, 255);
        } else {
            set_col(ui->r, p == 0 ? 220 : 105, p == 0 ? 228 : 112, p == 0 ? 240 : 124, overlay_a);
            SDL_Rect brc = {bx, by + 2, 48, 22};
            SDL_RenderDrawRect(ui->r, &brc);
        }
        if (p == 0) {
            for (int pip = 0; pip < 4; pip++) {
                if (ui->assets.home_bat_pip) {
                    SDL_SetTextureAlphaMod(ui->assets.home_bat_pip, overlay_a);
                    draw_tex(ui->r, ui->assets.home_bat_pip, bx + 6 + pip * 9, by + 5, 7, 16);
                    SDL_SetTextureAlphaMod(ui->assets.home_bat_pip, 255);
                } else {
                    set_col(ui->r, 235, 245, 255, overlay_a);
                    SDL_Rect prc = {bx + 6 + pip * 9, by + 6, 7, 14};
                    SDL_RenderFillRect(ui->r, &prc);
                }
            }
        }
    }

    /* Real HD Wii Remote silhouette sticking up on bottom-left */
    if (ui->assets.home_wiimote) {
        SDL_SetTextureAlphaMod(ui->assets.home_wiimote, overlay_a);
        draw_tex(ui->r, ui->assets.home_wiimote, 202, bot_y - 24, 108, 218);
        SDL_SetTextureAlphaMod(ui->assets.home_wiimote, 255);
    }

    bool h_wm = point_in_rect(px, py, HOME_WM_SET_X, HOME_WM_SET_Y, HOME_WM_SET_W, HOME_WM_SET_H);
    draw_text_centered_xy(ui, ui->font_lg, "Wii Remote Settings", 640, bot_y + 76,
                          h_wm ? (SDL_Color){92, 208, 255, overlay_a}
                               : (SDL_Color){245, 248, 255, overlay_a});
}

static void render_error_display(UIContext *ui, const AppState *app) {
    set_col(ui->r, 18, 20, 26, 255);
    SDL_RenderClear(ui->r);

    if (ui->assets.panel_card) {
        SDL_SetTextureColorMod(ui->assets.panel_card, 44, 50, 66);
        draw_tex(ui->r, ui->assets.panel_card, 150, 90, 980, 540);
        SDL_SetTextureColorMod(ui->assets.panel_card, 255, 255, 255);
    } else {
        set_col(ui->r, 34, 38, 48, 255);
        SDL_Rect fb = {160, 100, 960, 520};
        SDL_RenderFillRect(ui->r, &fb);
    }

    char hdr[96];
    snprintf(hdr, sizeof(hdr), "Error-Code: %s  (PFID 6 / COS-ERROR)", app->error_code);
    draw_text(ui, ui->font_md, hdr, 640, 138, (SDL_Color){255, 130, 130, 255}, 1, 0);
    draw_text(ui, ui->font_lg, app->error_title, 640, 194, (SDL_Color){255, 255, 255, 255}, 1, 860);
    draw_text(ui, ui->font_md, app->error_body, 640, 286, (SDL_Color){215, 222, 232, 255}, 1, 860);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    draw_pill_button(ui, ERR_OK_X, ERR_OK_Y, ERR_OK_W, ERR_OK_H, "OK (Wii Menu)",
                     point_in_rect(px, py, ERR_OK_X, ERR_OK_Y, ERR_OK_W, ERR_OK_H), true);
}

void ui_render(UIContext *ui, const AppState *app, uint32_t ticks) {
    ui->frame_seq++;
    if (app->screen == SCREEN_HOME_MENU) {
        render_home_menu(ui, app, ticks);
    } else {
        render_screen_content(ui, app, app->screen, ticks);
    }

    if (app->transition_alpha > 0.01f) {
        Uint8 a = (Uint8)(app->transition_alpha * 180.0f);
        set_col(ui->r, 255, 255, 255, a);
        SDL_Rect full = {0, 0, LOGICAL_W, LOGICAL_H};
        SDL_RenderFillRect(ui->r, &full);
    }

    if (app->toast_msg[0] && app->toast_anim > 0.02f) {
        float te = ease_out_cubic(app->toast_anim);
        int tx = 764;
        int ty = (int)lroundf(-62.0f + te * 76.0f);
        Uint8 ta = (Uint8)(te * 255.0f);
        if (ui->assets.wii_toast_box) {
            SDL_SetTextureAlphaMod(ui->assets.wii_toast_box, ta);
            draw_tex(ui->r, ui->assets.wii_toast_box, tx, ty, 480, 58);
            SDL_SetTextureAlphaMod(ui->assets.wii_toast_box, 255);
        } else {
            draw_tex_or_rect(ui->r, ui->assets.pill_white, tx, ty, 480, 58, 246, 250, 255, ta);
        }
        draw_text_centered_xy(ui, ui->font_sm, app->toast_msg, tx + 258, ty + 29,
                              (SDL_Color){46, 60, 82, ta});
    }

    draw_pointer(ui, app);
    SDL_RenderPresent(ui->r);
}

/* ---- Hit testing & click actions ---- */

int ui_hit_test_grid(int x, int y, const AppState *app) {
    (void)app;
    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        int col = i % 4;
        int row = i / 4;
        int tx = GRID_X0 + col * (TILE_W + TILE_GAP_X);
        int ty = GRID_Y0 + row * (TILE_H + TILE_GAP_Y);
        if (point_in_rect(x, y, tx, ty, TILE_W, TILE_H)) {
            return i;
        }
    }
    return -1;
}

void ui_handle_hover(AppState *app, int x, int y) {
    int new_hover = -1;
    if (app->screen == SCREEN_GRID) {
        int slot = ui_hit_test_grid(x, y, app);
        if (slot >= 0) {
            app->selected_slot = slot;
            new_hover = slot;
        } else if (point_in_circle(x, y, BTN_WII_CX, BTN_WII_CY, BTN_WII_R)) {
            new_hover = 100;
        } else if (point_in_circle(x, y, BTN_MAIL_CX, BTN_MAIL_CY, BTN_MAIL_R)) {
            new_hover = 101;
        } else if (point_in_rect(x, y, BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H)) {
            new_hover = 102;
        } else if (app->current_page > 0 && point_in_circle(x, y, BTN_PREV_CX, BTN_PREV_CY, BTN_ARROW_R)) {
            new_hover = 103;
        } else if (app->current_page < MAX_PAGES - 1 && point_in_circle(x, y, BTN_NEXT_CX, BTN_NEXT_CY, BTN_ARROW_R)) {
            new_hover = 104;
        }
    } else if (app->screen == SCREEN_CHANNEL_PREVIEW) {
        if (point_in_rect(x, y, PREVIEW_BACK_X, PREVIEW_BACK_Y, PREVIEW_BACK_W, PREVIEW_BACK_H)) {
            new_hover = 200;
        } else if (point_in_rect(x, y, PREVIEW_START_X, PREVIEW_START_Y, PREVIEW_START_W, PREVIEW_START_H)) {
            new_hover = 201;
        }
    } else if (app->screen == SCREEN_WII_OPTIONS) {
        if (point_in_rect(x, y, OPT_DATA_CX - OPT_CARD_W / 2, OPT_BUBBLE_CY - OPT_CARD_H / 2,
                          OPT_CARD_W, OPT_CARD_H)) {
            new_hover = 300;
        } else if (point_in_rect(x, y, OPT_SET_CX - OPT_CARD_W / 2, OPT_BUBBLE_CY - OPT_CARD_H / 2,
                                 OPT_CARD_W, OPT_CARD_H)) {
            new_hover = 301;
        }
    } else if (app->screen == SCREEN_DATA_MGMT) {
        static const int card_cx[3] = {264, 640, 1016};
        for (int i = 0; i < 3; i++) {
            if (point_in_rect(x, y, card_cx[i] - 160, 304 - 125, 320, 250)) {
                new_hover = 310 + i;
                break;
            }
        }
    } else if (app->screen == SCREEN_HOME_MENU) {
        if (point_in_rect(x, y, HOME_CLOSE_X, HOME_CLOSE_Y, HOME_CLOSE_W, HOME_CLOSE_H)) new_hover = 400;
        else if (point_in_rect(x, y, HOME_MENU_X, HOME_MENU_Y, HOME_BTN_W, HOME_BTN_H)) new_hover = 401;
        else if (point_in_rect(x, y, HOME_RESET_X, HOME_RESET_Y, HOME_BTN_W, HOME_BTN_H)) new_hover = 402;
        else if (point_in_rect(x, y, HOME_GUIDE_X, HOME_GUIDE_Y, HOME_BTN_W, HOME_BTN_H)) new_hover = 403;
        else if (point_in_rect(x, y, HOME_WM_SET_X, HOME_WM_SET_Y, HOME_WM_SET_W, HOME_WM_SET_H)) new_hover = 404;
    }
    if (new_hover != app->hover_id && new_hover >= 0) {
        audio_play_sfx(SFX_HOVER);
    }
    app->hover_id = new_hover;
}

static void open_channel_action(AppState *app, const ChannelSlot *ch) {
    switch (ch->type) {
        case CHAN_DISC:
            sys_scan_games(app);
            app->screen = SCREEN_LIBRARY;
            break;
        case CHAN_MII:
            app->screen = SCREEN_MII_PROFILES;
            break;
        case CHAN_PHOTO:
            app->screen = SCREEN_PHOTO;
            break;
        case CHAN_LIBRARY:
            sys_scan_games(app);
            app->screen = SCREEN_LIBRARY;
            break;
        case CHAN_WIIMOTE:
            sys_refresh_status(app);
            app->screen = SCREEN_WIIMOTE;
            break;
        case CHAN_NAND:
            sys_refresh_status(app);
            app->screen = SCREEN_NAND;
            break;
        case CHAN_SETTINGS:
            sys_refresh_status(app);
            app->settings_tab = -1;
            app->screen = SCREEN_SETTINGS;
            break;
        case CHAN_GAME:
            if (ch->game_index >= 0 && ch->game_index < app->game_count) {
                sys_launch_game(app, &app->games[ch->game_index]);
            }
            break;
        default:
            break;
    }
}

void ui_handle_click(AppState *app, int x, int y) {
    if (app->screen == SCREEN_HEALTH) {
        audio_play_sfx(SFX_BOOT);
        app->transition_alpha = 1.0f;
        cafe_ipc_switch_fg(2);
        app->screen = SCREEN_GRID;
        return;
    }

    if (app->screen == SCREEN_GRID) {
        int slot = ui_hit_test_grid(x, y, app);
        if (slot >= 0) {
            int idx = app->current_page * SLOTS_PER_PAGE + slot;
            if (app->channels[idx].type != CHAN_EMPTY) {
                int col = slot % 4;
                int row = slot / 4;
                audio_play_sfx(SFX_ZOOM);
                app->zoom_slot = slot;
                app->zoom_origin_x = (float)(GRID_X0 + col * (TILE_W + TILE_GAP_X));
                app->zoom_origin_y = (float)(GRID_Y0 + row * (TILE_H + TILE_GAP_Y));
                app->zoom_origin_w = (float)TILE_W;
                app->zoom_origin_h = (float)TILE_H;
                app->zoom_progress = 0.01f;
                app->zoom_opening = true;
                app->zoom_closing = false;
                app->preview_channel = idx;
                app->screen = SCREEN_CHANNEL_PREVIEW;
            }
            return;
        }
        if (app->current_page > 0 && point_in_circle(x, y, BTN_PREV_CX, BTN_PREV_CY, BTN_ARROW_R)) {
            audio_play_sfx(SFX_PAGE_FLIP);
            app->prev_page = app->current_page;
            app->current_page--;
            app->page_slide_x = -(float)LOGICAL_W;
            return;
        }
        if (app->current_page < MAX_PAGES - 1 && point_in_circle(x, y, BTN_NEXT_CX, BTN_NEXT_CY, BTN_ARROW_R)) {
            audio_play_sfx(SFX_PAGE_FLIP);
            app->prev_page = app->current_page;
            app->current_page++;
            app->page_slide_x = (float)LOGICAL_W;
            return;
        }
        if (point_in_circle(x, y, BTN_WII_CX, BTN_WII_CY, BTN_WII_R)) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.55f;
            app->screen = SCREEN_WII_OPTIONS;
            return;
        }
        if (point_in_circle(x, y, BTN_MAIL_CX, BTN_MAIL_CY, BTN_MAIL_R)) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.55f;
            sys_refresh_status(app);
            app->screen = SCREEN_MESSAGES;
            return;
        }
        if (point_in_rect(x, y, BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H)) {
            audio_play_sfx(SFX_SELECT);
            sys_scan_games(app);
            app->screen = SCREEN_LIBRARY;
            return;
        }
        return;
    }

    if (app->screen == SCREEN_CHANNEL_PREVIEW) {
        if (point_in_rect(x, y, PREVIEW_BACK_X, PREVIEW_BACK_Y, PREVIEW_BACK_W, PREVIEW_BACK_H)) {
            audio_play_sfx(SFX_BACK);
            app->zoom_opening = false;
            app->zoom_closing = true;
            return;
        }
        if (point_in_rect(x, y, PREVIEW_START_X, PREVIEW_START_Y, PREVIEW_START_W, PREVIEW_START_H)) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.55f;
            open_channel_action(app, &app->channels[app->preview_channel]);
            return;
        }
        if (point_in_circle(x, y, PREVIEW_PREV_CX, PREVIEW_PREV_CY, PREVIEW_ARROW_R)) {
            int next = app->preview_channel;
            for (int step = 0; step < MAX_CHANNELS; step++) {
                next = (next - 1 + MAX_CHANNELS) % MAX_CHANNELS;
                if (app->channels[next].type != CHAN_EMPTY) {
                    app->preview_channel = next;
                    audio_play_sfx(SFX_PAGE_FLIP);
                    break;
                }
            }
            return;
        }
        if (point_in_circle(x, y, PREVIEW_NEXT_CX, PREVIEW_NEXT_CY, PREVIEW_ARROW_R)) {
            int next = app->preview_channel;
            for (int step = 0; step < MAX_CHANNELS; step++) {
                next = (next + 1) % MAX_CHANNELS;
                if (app->channels[next].type != CHAN_EMPTY) {
                    app->preview_channel = next;
                    audio_play_sfx(SFX_PAGE_FLIP);
                    break;
                }
            }
            return;
        }
        return;
    }

    if (app->screen == SCREEN_WII_OPTIONS) {
        if (point_in_rect(x, y, OPT_DATA_CX - OPT_CARD_W / 2, OPT_BUBBLE_CY - OPT_CARD_H / 2,
                          OPT_CARD_W, OPT_CARD_H)) {
            audio_play_sfx(SFX_SELECT);
            sys_refresh_status(app);
            app->data_tab = 0;
            app->screen = SCREEN_DATA_MGMT;
            return;
        }
        if (point_in_rect(x, y, OPT_SET_CX - OPT_CARD_W / 2, OPT_BUBBLE_CY - OPT_CARD_H / 2,
                          OPT_CARD_W, OPT_CARD_H)) {
            audio_play_sfx(SFX_SELECT);
            sys_refresh_status(app);
            app->settings_page = 0;
            app->settings_tab = -1;
            app->screen = SCREEN_SETTINGS;
            return;
        }
        if (point_in_rect(x, y, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H)) {
            audio_play_sfx(SFX_BACK);
            app->screen = SCREEN_GRID;
            return;
        }
        return;
    }

    if (app->screen == SCREEN_MESSAGES) {
        if (point_in_rect(x, y, MSG_BACK_X, MSG_BACK_Y, MSG_BACK_W, MSG_BACK_H)) {
            audio_play_sfx(SFX_BACK);
            app->screen = SCREEN_GRID;
        }
        return;
    }

    if (app->screen == SCREEN_HOME_MENU) {
        if (point_in_rect(x, y, HOME_CLOSE_X, HOME_CLOSE_Y, HOME_CLOSE_W, HOME_CLOSE_H)) {
            audio_play_sfx(SFX_BACK);
            app->home_closing = true;
            return;
        }
        if (point_in_rect(x, y, HOME_MENU_X, HOME_MENU_Y, HOME_BTN_W, HOME_BTN_H)) {
            audio_play_sfx(SFX_SELECT);
            if (app->game_running) {
                sys_game_stop(app);
            } else {
                cafe_ipc_switch_fg(2);
                app->home_closing = false;
                app->home_anim = 0.0f;
                app->screen = SCREEN_GRID;
            }
            return;
        }
        if (point_in_rect(x, y, HOME_RESET_X, HOME_RESET_Y, HOME_BTN_W, HOME_BTN_H)) {
            audio_play_sfx(SFX_BOOT);
            app->transition_alpha = 1.0f;
            if (app->game_running) {
                sys_game_reset(app);
            } else {
                cafe_ipc_switch_fg(2);
                app->home_closing = false;
                app->home_anim = 0.0f;
                app->screen = SCREEN_HEALTH;
            }
            return;
        }
        if (point_in_rect(x, y, HOME_GUIDE_X, HOME_GUIDE_Y, HOME_BTN_W, HOME_BTN_H)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->home_closing = false;
            app->home_anim = 0.0f;
            app->settings_tab = 0;
            sys_refresh_status(app);
            app->screen = SCREEN_SETTINGS;
            return;
        }
        if (point_in_rect(x, y, HOME_WM_SET_X, HOME_WM_SET_Y, HOME_WM_SET_W, HOME_WM_SET_H)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->home_closing = false;
            app->home_anim = 0.0f;
            sys_refresh_status(app);
            app->screen = SCREEN_WIIMOTE;
            return;
        }
        return;
    }

    if (app->screen == SCREEN_ERROR_DISPLAY) {
        if (point_in_rect(x, y, ERR_OK_X, ERR_OK_Y, ERR_OK_W, ERR_OK_H)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->screen = SCREEN_GRID;
        }
        return;
    }

    /* Common Back button on sub-screens */
    if (point_in_rect(x, y, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H)) {
        audio_play_sfx(SFX_BACK);
        if (app->screen == SCREEN_SETTINGS && app->settings_tab >= 0) {
            app->settings_tab = -1;
        } else if (app->screen == SCREEN_SETTINGS || app->screen == SCREEN_DATA_MGMT) {
            app->screen = SCREEN_WII_OPTIONS;
        } else if (app->screen == SCREEN_SETUP) {
            if (app->setup_step > 0) app->setup_step--;
            else app->screen = SCREEN_SETTINGS;
        } else {
            app->screen = SCREEN_GRID;
        }
        return;
    }

    if (app->screen == SCREEN_DATA_MGMT) {
        static const int card_cx[3] = {264, 640, 1016};
        for (int i = 0; i < 3; i++) {
            if (point_in_rect(x, y, card_cx[i] - 160, 304 - 125, 320, 250)) {
                audio_play_sfx(SFX_SELECT);
                if (i == 0) {
                    sys_scan_games(app);
                    app->screen = SCREEN_LIBRARY;
                } else if (i == 1) {
                    app->screen = SCREEN_MII_PROFILES;
                } else {
                    sys_refresh_status(app);
                    app->screen = SCREEN_NAND;
                }
                return;
            }
        }
        return;
    }

    if (app->screen == SCREEN_LIBRARY) {
        if (point_in_rect(x, y, 972, OPT_BACK_Y, 236, OPT_BACK_H)) {
            audio_play_sfx(SFX_SELECT);
            sys_scan_games(app);
            state_set_toast(app, "Game library refreshed", 2400);
            return;
        }
        for (int i = 0; i < 4 && (app->library_scroll + i) < app->game_count; i++) {
            int ry = 122 + i * 108;
            if (point_in_rect(x, y, 200, ry, 880, 86)) {
                audio_play_sfx(SFX_SELECT);
                sys_launch_game(app, &app->games[app->library_scroll + i]);
                return;
            }
        }
    } else if (app->screen == SCREEN_MII_PROFILES) {
        if (point_in_rect(x, y, 952, OPT_BACK_Y, 256, OPT_BACK_H) && app->profile_count < MAX_PROFILES) {
            audio_play_sfx(SFX_SELECT);
            int idx = app->profile_count++;
            snprintf(app->profiles[idx].name, sizeof(app->profiles[idx].name), "Player %d", idx + 1);
            app->profiles[idx].color_idx = idx % 5;
            app->profiles[idx].style_idx = idx % 3;
            app->active_profile = idx;
            state_save_profiles(app);
            state_save_config(app);
            state_rebuild_channels(app);
            state_set_toast(app, "New Mii profile created", 2200);
            return;
        }
        for (int i = 0; i < app->profile_count && i < 8; i++) {
            int col = i % 4, row = i / 4;
            int px = 104 + col * 276, py = 136 + row * 212;
            if (point_in_rect(x, y, px, py, 244, 184)) {
                audio_play_sfx(SFX_SELECT);
                app->active_profile = i;
                state_save_config(app);
                state_rebuild_channels(app);
                state_set_toast(app, "Active Mii switched", 2000);
                return;
            }
        }
    } else if (app->screen == SCREEN_WIIMOTE) {
        if (point_in_rect(x, y, 240, 456, 360, 68)) {
            audio_play_sfx(SFX_SELECT);
            sys_bt_scan_pair(app);
            return;
        }
        if (point_in_rect(x, y, 680, 456, 360, 68)) {
            audio_play_sfx(SFX_SELECT);
            app->bt_passthrough = !app->bt_passthrough;
            state_save_config(app);
            state_rebuild_channels(app);
            return;
        }
    } else if (app->screen == SCREEN_NAND) {
        if (point_in_rect(x, y, 240, 410, 360, 66)) {
            audio_play_sfx(SFX_SELECT);
            sys_launch_nand(app);
            return;
        }
        if (point_in_rect(x, y, 680, 410, 360, 66)) {
            audio_play_sfx(SFX_SELECT);
            app->settings_tab = 0;
            sys_refresh_status(app);
            app->screen = SCREEN_SETTINGS;
            return;
        }
    } else if (app->screen == SCREEN_SETUP) {
        if (app->setup_step == 0) {
            for (int i = 0; i < 6; i++) {
                int col = i % 3, row = i / 3;
                int bx = 110 + col * 356, by = 220 + row * 100;
                if (point_in_rect(x, y, bx, by, 320, 72)) {
                    audio_play_sfx(SFX_SELECT);
                    app->language_idx = i;
                    return;
                }
            }
        } else if (app->setup_step == 1) {
            static const char *presets[] = {"Wii", "CafeOS Wii", "Living Room Wii", "Retro Console"};
            for (int i = 0; i < 4; i++) {
                int col = i % 2, row = i / 2;
                int bx = 110 + col * 520, by = 280 + row * 96;
                if (point_in_rect(x, y, bx, by, 480, 68)) {
                    audio_play_sfx(SFX_SELECT);
                    snprintf(app->console_name, sizeof(app->console_name), "%s", presets[i]);
                    return;
                }
            }
        } else if (app->setup_step == 2) {
            if (point_in_rect(x, y, 140, 260, 440, 96)) {
                audio_play_sfx(SFX_SELECT);
                app->widescreen_16_9 = false;
                return;
            }
            if (point_in_rect(x, y, 700, 260, 440, 96)) {
                audio_play_sfx(SFX_SELECT);
                app->widescreen_16_9 = true;
                return;
            }
        }
        if (point_in_rect(x, y, 976, 616, 240, 60)) {
            audio_play_sfx(SFX_SELECT);
            if (app->setup_step < 3) {
                app->setup_step++;
            } else {
                app->setup_done = true;
                state_save_config(app);
                state_add_message(app, "Initial Wii Setup Wizard completed.");
                app->screen = SCREEN_GRID;
            }
        }
    } else if (app->screen == SCREEN_SETTINGS) {
        if (app->settings_tab < 0) {
            int base = app->settings_page * 4;
            for (int i = 0; i < 4; i++) {
                int bx = 240;
                int by = 122 + i * 108;
                if (point_in_rect(x, y, bx, by, 800, 84)) {
                    audio_play_sfx(SFX_SELECT);
                    int sel = base + i;
                    if (sel == 4) {
                        app->setup_step = 0;
                        app->screen = SCREEN_SETUP;
                    } else if (sel == 6) {
                        app->data_tab = 0;
                        app->screen = SCREEN_DATA_MGMT;
                    } else {
                        app->settings_tab = sel;
                        sys_refresh_status(app);
                    }
                    return;
                }
            }
            if ((app->settings_page > 0 && point_in_circle(x, y, 110, 338, 40)) ||
                point_in_rect(x, y, 1090, 630, 42, 36)) {
                if (app->settings_page != 0) {
                    audio_play_sfx(SFX_PAGE_FLIP);
                    app->settings_page = 0;
                }
            } else if ((app->settings_page < 1 && point_in_circle(x, y, 1170, 338, 40)) ||
                       point_in_rect(x, y, 1144, 630, 42, 36)) {
                if (app->settings_page != 1) {
                    audio_play_sfx(SFX_PAGE_FLIP);
                    app->settings_page = 1;
                }
            }
            return;
        }

        if (app->settings_tab == 1 && point_in_rect(x, y, 110, 224, 240, 54)) {
            audio_play_sfx(SFX_SELECT);
            sys_scan_wifi(app);
        } else if (app->settings_tab == 2) {
            if (point_in_rect(x, y, 110, 206, 140, 54)) {
                sys_set_volume(app, -10);
                audio_play_sfx(SFX_SELECT);
            } else if (point_in_rect(x, y, 270, 206, 140, 54)) {
                sys_set_volume(app, +10);
                audio_play_sfx(SFX_SELECT);
            } else if (point_in_rect(x, y, 110, 286, 300, 56)) {
                app->ambient_sound = !app->ambient_sound;
                audio_set_ambient_enabled(app->ambient_sound);
                state_save_config(app);
                audio_play_sfx(SFX_SELECT);
            } else if (point_in_rect(x, y, 440, 286, 300, 56)) {
                app->sfx_sound = !app->sfx_sound;
                audio_set_sfx_enabled(app->sfx_sound);
                state_save_config(app);
                audio_play_sfx(SFX_SELECT);
            } else if (point_in_rect(x, y, 110, 372, 340, 56)) {
                app->widescreen_16_9 = !app->widescreen_16_9;
                state_save_config(app);
                audio_play_sfx(SFX_SELECT);
            }
        } else if (app->settings_tab == 3) {
            if (point_in_rect(x, y, 110, 240, 320, 60)) {
                audio_play_sfx(SFX_SELECT);
                sys_bt_scan_pair(app);
            } else if (point_in_rect(x, y, 460, 240, 380, 60)) {
                audio_play_sfx(SFX_SELECT);
                app->bt_passthrough = !app->bt_passthrough;
                state_save_config(app);
                state_rebuild_channels(app);
            }
        } else if (app->settings_tab == 5) {
            if (point_in_rect(x, y, 110, 260, 260, 64)) {
                audio_play_sfx(SFX_BACK);
                state_set_toast(app, "Restarting console...", 2000);
                sys_power_action("reboot");
            } else if (point_in_rect(x, y, 410, 260, 260, 64)) {
                audio_play_sfx(SFX_BACK);
                state_set_toast(app, "Shutting down...", 2000);
                sys_power_action("poweroff");
            }
        }
    }
}
