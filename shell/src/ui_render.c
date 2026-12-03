#include "ui_render.h"
#include "assets.h"
#include "audio.h"
#include "sys_backend.h"
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* Grid & Dock Geometry (1280x720 logical space, exact NW4R 16:9 832x456 System Menu 4.3E) */
#define GRID_X0 108
#define GRID_Y0 61
#define TILE_W 256
#define TILE_H 140
#define TILE_GAP_X 14
#define TILE_GAP_Y 12
#define PAGE_STRIDE_X (4 * (TILE_W + TILE_GAP_X))

#define TILE_IDLE_W 266
#define TILE_IDLE_H 148
#define TILE_HOVER_W 276
#define TILE_HOVER_H 158
#define TILE_EMPTY_W 266
#define TILE_EMPTY_H 148

#define DOCK_Y 520
#define DOCK_H 200

#define BTN_WII_CX 115
#define BTN_WII_CY 606
#define BTN_WII_R 62

#define BTN_SD_X 222
#define BTN_SD_Y 582
#define BTN_SD_W 68
#define BTN_SD_H 84

#define BTN_MAIL_CX 1165
#define BTN_MAIL_CY 606
#define BTN_MAIL_R 62

#define BTN_PREV_CX 62
#define BTN_PREV_CY 276
#define BTN_NEXT_CX 1220
#define BTN_NEXT_CY 276
#define BTN_ARROW_R 44

/* Preview Geometry (exact my_ChTop_a.brlyt CRT frame + y=536 silver pinstriped tray) */
#define PREVIEW_BANNER_X 18
#define PREVIEW_BANNER_Y 10
#define PREVIEW_BANNER_W 1244
#define PREVIEW_BANNER_H 528
#define PREVIEW_FRAME_X 0
#define PREVIEW_FRAME_Y 0
#define PREVIEW_FRAME_W 1280
#define PREVIEW_FRAME_H 720
#define PREVIEW_BACK_X 243
#define PREVIEW_BACK_Y 557
#define PREVIEW_BACK_W 372
#define PREVIEW_BACK_H 112
#define PREVIEW_START_X 665
#define PREVIEW_START_Y 557
#define PREVIEW_START_W 372
#define PREVIEW_START_H 112
#define PREVIEW_PREV_CX 54
#define PREVIEW_PREV_CY 276
#define PREVIEW_NEXT_CX 1226
#define PREVIEW_NEXT_CY 276
#define PREVIEW_ARROW_R 44

/* Wii Options & Subscreen Geometry (exact it_ObjSetUp_a.brlyt & it_Button_a.brlyt) */
#define OPT_DATA_CX 353
#define OPT_SET_CX 927
#define OPT_BUBBLE_CY 351
#define OPT_CARD_W 394
#define OPT_CARD_H 316
#define OPT_BACK_X 119
#define OPT_BACK_Y 587
#define OPT_BACK_W 335
#define OPT_BACK_H 101

/* HOME Menu authentic geometry (exact th_HomeBtn_d.brlyt) */
#define HOME_CLOSE_X 978
#define HOME_CLOSE_Y 20
#define HOME_CLOSE_W 276
#define HOME_CLOSE_H 74
#define HOME_BTN_W 400
#define HOME_BTN_H 161
#define HOME_MENU_X 148
#define HOME_MENU_Y 152
#define HOME_RESET_X 732
#define HOME_RESET_Y 152
#define HOME_GUIDE_X 440
#define HOME_GUIDE_Y 346
#define HOME_WM_SET_X 360
#define HOME_WM_SET_Y 592
#define HOME_WM_SET_W 680
#define HOME_WM_SET_H 112

/* Shared Subscreen & Modal Geometry (exact my_DialogWindow_b.brlyt) */
#define SUB_PANEL_X 50
#define SUB_PANEL_Y 28
#define SUB_PANEL_W 1180
#define SUB_PANEL_H 566
#define SUB_BACK_X 119
#define SUB_BACK_Y 587
#define SUB_BACK_W 335
#define SUB_BACK_H 101

#define MSG_BACK_X 72
#define MSG_BACK_Y 608
#define MSG_BACK_W 220
#define MSG_BACK_H 64

#define ERR_OK_X 472
#define ERR_OK_Y 587
#define ERR_OK_W 335
#define ERR_OK_H 101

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
    TTF_Font *font_home_hdr;
    TTF_Font *font_home_btn;
    TTF_Font *font_pill;
    TTF_Font *font_health_hdr;
    TTF_Font *font_health_body;
    TextCacheEntry text_cache[TEXT_CACHE_CAP];
    uint32_t frame_seq;
};

static TTF_Font *open_font_medium(int pt) {
    const char *paths[] = {
        "/usr/share/cafeos/ui/wii_medium.ttf",
        "assets/ui/wii_medium.ttf",
        "shell/assets/ui/wii_medium.ttf",
        "/usr/share/cafeos/ui/wii_regular.ttf",
        "assets/ui/wii_regular.ttf",
        "shell/assets/ui/wii_regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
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
        "/usr/share/cafeos/ui/wii_regular.ttf",
        "assets/ui/wii_regular.ttf",
        "shell/assets/ui/wii_regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc"
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        TTF_Font *f = TTF_OpenFont(paths[i], pt);
        if (f) return f;
    }
    return open_font_medium(pt);
}

UIContext *ui_init(SDL_Renderer *renderer) {
    if (TTF_Init() != 0) return NULL;
    UIContext *ui = calloc(1, sizeof(UIContext));
    if (!ui) return NULL;
    ui->r = renderer;
    assets_load(renderer, &ui->assets);
    ui->font_xs = open_font_regular(14);
    ui->font_sm = open_font_regular(17);
    ui->font_tile = open_font_regular(17);
    ui->font_md = open_font_regular(21);
    ui->font_lg = open_font_regular(27);
    ui->font_xl = open_font_medium(36);
    ui->font_clock = open_font_regular(36);
    ui->font_home_hdr = open_font_regular(44);
    ui->font_home_btn = open_font_regular(34);
    ui->font_pill = open_font_regular(26);
    ui->font_health_hdr = open_font_medium(30);
    ui->font_health_body = open_font_regular(24);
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
    if (ui->font_home_hdr) TTF_CloseFont(ui->font_home_hdr);
    if (ui->font_home_btn) TTF_CloseFont(ui->font_home_btn);
    if (ui->font_pill) TTF_CloseFont(ui->font_pill);
    if (ui->font_health_hdr) TTF_CloseFont(ui->font_health_hdr);
    if (ui->font_health_body) TTF_CloseFont(ui->font_health_body);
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

/* Draw a subtle additive glow/flash silhouette matching the texture's exact alpha shape */
static void draw_tex_add_centered(SDL_Renderer *r, SDL_Texture *tex, int cx, int cy, int w, int h, Uint8 alpha) {
    if (!tex || alpha == 0) return;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(tex, alpha);
    draw_tex_centered(r, tex, cx, cy, w, h);
    SDL_SetTextureAlphaMod(tex, 255);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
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

static void draw_wii_dark_scanlines(UIContext *ui, int y, int h) {
    if (ui->assets.bg_wii_dark_scanlines) {
        draw_tex(ui->r, ui->assets.bg_wii_dark_scanlines, 0, y, LOGICAL_W, h);
    } else {
        set_col(ui->r, 14, 15, 18, 255);
        SDL_Rect bg = {0, y, LOGICAL_W, h};
        SDL_RenderFillRect(ui->r, &bg);
        set_col(ui->r, 34, 36, 42, 255);
        for (int sy = y; sy < y + h; sy += 4) {
            SDL_Rect l = {0, sy, LOGICAL_W, 2};
            SDL_RenderFillRect(ui->r, &l);
        }
    }
}

static void draw_back_pill(UIContext *ui, int x, int y, int w, int h,
                           const char *label, bool hovered) {
    SDL_Texture *tex = hovered
        ? (ui->assets.pill_back_hover ? ui->assets.pill_back_hover : ui->assets.pill_hover)
        : (ui->assets.pill_back_idle ? ui->assets.pill_back_idle : ui->assets.pill_white);
    int pad_x = hovered ? 3 : 0;
    int pad_y = hovered ? 2 : 0;
    if (tex) {
        draw_tex(ui->r, tex, x - pad_x, y - pad_y, w + pad_x * 2, h + pad_y * 2);
        draw_text_centered_xy(ui, ui->font_pill ? ui->font_pill : ui->font_lg, label, x + w / 2, y + h / 2,
                              hovered ? (SDL_Color){34, 42, 74, 255}
                                      : (SDL_Color){66, 72, 80, 255});
    } else {
        draw_pill_button(ui, x, y, w, h, label, hovered, false);
    }
}

static void draw_shop_pill(UIContext *ui, int x, int y, int w, int h,
                           const char *label, bool hovered) {
    SDL_Texture *tex = hovered
        ? (ui->assets.pill_shop_hover ? ui->assets.pill_shop_hover : ui->assets.pill_hover)
        : (ui->assets.pill_shop_idle ? ui->assets.pill_shop_idle : ui->assets.pill_white);
    int pad_x = hovered ? 4 : 0;
    int pad_y = hovered ? 2 : 0;
    if (tex) {
        draw_tex(ui->r, tex, x - pad_x, y - pad_y, w + pad_x * 2, h + pad_y * 2);
        draw_text_centered_xy(ui, ui->font_lg, label, x + w / 2, y + h / 2,
                              hovered ? (SDL_Color){0, 122, 196, 255}
                                      : (SDL_Color){56, 70, 88, 255});
    } else {
        draw_pill_button(ui, x, y, w, h, label, hovered, false);
    }
}

static void draw_settings_pill(UIContext *ui, int x, int y, int w, int h,
                               const char *label, bool hovered) {
    SDL_Texture *tex = hovered
        ? (ui->assets.settings_pill_hover ? ui->assets.settings_pill_hover : ui->assets.pill_hover)
        : (ui->assets.settings_pill_idle ? ui->assets.settings_pill_idle : ui->assets.pill_white);
    int pad_x = hovered ? 3 : 0;
    int pad_y = hovered ? 1 : 0;
    if (tex) {
        draw_tex(ui->r, tex, x - pad_x, y - pad_y, w + pad_x * 2, h + pad_y * 2);
        if (label && label[0]) {
            draw_text_centered_xy(ui, ui->font_pill ? ui->font_pill : ui->font_lg, label, x + w / 2, y + h / 2,
                                  hovered ? (SDL_Color){34, 42, 74, 255}
                                          : (SDL_Color){62, 66, 72, 255});
        }
    } else {
        draw_pill_button(ui, x, y, w, h, label, hovered, false);
    }
}

/* ---- Channel Banner Artwork (100% PNG-based + Wii 4.3 Live Animations) ---- */

static SDL_Texture *banner_for_channel(const UIAssets *a, const ChannelSlot *ch) {
    switch (ch->type) {
        case CHAN_DISC:     return a->banner_disc;
        case CHAN_MII:      return a->banner_mii;
        case CHAN_PHOTO:    return a->banner_photo;
        case CHAN_SHOP:     return a->banner_shop;
        case CHAN_LIBRARY:  return a->banner_library;
        case CHAN_WIIMOTE:  return a->banner_wiimote;
        case CHAN_NAND:     return a->banner_nand;
        case CHAN_FORECAST: return a->banner_forecast;
        case CHAN_NEWS:     return a->banner_news;
        case CHAN_VOTES:    return a->banner_votes;
        case CHAN_INTERNET: return a->banner_internet;
        case CHAN_CHECKMII: return a->banner_checkmii;
        case CHAN_HBC:      return a->banner_hbc;
        case CHAN_GAME: {
            if (strstr(ch->title, "Mario Kart") && a->banner_mkw) return a->banner_mkw;
            if (strstr(ch->title, "Angry Birds") && a->banner_absw) return a->banner_absw;
            if (a->banner_game_generic) return a->banner_game_generic;
            return a->banner_library ? a->banner_library : a->banner_disc;
        }
        default: return a->banner_disc;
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
    SDL_Rect clip = {x + 2, y + 2, w - 4, h - 4};
    if (clip.w < 4) clip.w = 4;
    if (clip.h < 4) clip.h = 4;
    SDL_RenderSetClipRect(ui->r, &clip);

    if (ch->type == CHAN_SHOP) {
        if (!large && ui->assets.banner_shop) {
            draw_tex(ui->r, ui->assets.banner_shop, x, y, w, h);
            SDL_RenderSetClipRect(ui->r, NULL);
            return;
        }
        set_col(ui->r, 255, 255, 255, 255);
        SDL_Rect bg = {x, y, w, h};
        SDL_RenderFillRect(ui->r, &bg);
        if (ui->assets.shop_bg_cards) {
            int pan_x = (int)lround(sin(t * 0.45) * (large ? 34.0 : 10.0));
            int pan_y = (int)lround(cos(t * 0.35) * (large ? 22.0 : 6.0));
            draw_tex(ui->r, ui->assets.shop_bg_cards, x + pan_x - 20, y + pan_y - 12, w + 40, h + 24);
        } else {
            static const float cy0[4] = {0.22f, 0.72f, 0.30f, 0.66f};
            static const double spd[4] = {0.22, 0.17, 0.26, 0.19};
            int cw = large ? 120 : (int)lroundf((float)w * 0.19f);
            int chh = (cw * 2) / 3;
            for (int c = 0; c < 4; c++) {
                if (!ui->assets.shop_cards[c]) continue;
                double u = fmod(t * spd[c] + c * 0.27, 1.4) - 0.2;
                int scx = x + (int)lround(u * (double)w);
                int scy = y + (int)lroundf((float)h * cy0[c]) + (int)lround(sin(t * 1.8 + c) * (large ? 14.0 : 4.0));
                SDL_SetTextureAlphaMod(ui->assets.shop_cards[c], large ? 150 : 135);
                draw_tex_centered(ui->r, ui->assets.shop_cards[c], scx, scy, cw, chh);
                SDL_SetTextureAlphaMod(ui->assets.shop_cards[c], 255);
            }
        }
        int bw = large ? 256 : (int)lroundf((float)h * 0.60f);
        int bh = (bw * 3) / 4;
        int bx = x + w / 2;
        int by = y + (int)lroundf((float)h * 0.35f) + (int)lround(sin(t * 2.2) * (large ? 8.0 : 2.5));
        if (ui->assets.shop_bag_hero) {
            draw_tex_centered(ui->r, ui->assets.shop_bag_hero, bx, by, bw, bh);
        }
        if (ui->assets.shop_logo) {
            int lw = large ? 540 : (int)lroundf((float)w * 0.72f);
            int lh = lw / 4;
            draw_tex_centered(ui->r, ui->assets.shop_logo, x + w / 2,
                              y + (int)lroundf((float)h * (large ? 0.78f : 0.78f)), lw, lh);
        } else {
            draw_text(ui, large ? ui->font_xl : ui->font_sm, "Wii Shop Channel",
                      x + w / 2, y + (int)lroundf((float)h * 0.74f),
                      (SDL_Color){0, 174, 239, 255}, 1, w - 16);
        }
        SDL_RenderSetClipRect(ui->r, NULL);
        return;
    }

    if (ch->type == CHAN_GAME) {
        SDL_Texture *banner = banner_for_channel(&ui->assets, ch);
        draw_tex_or_rect(ui->r, banner, x, y, w, h, 240, 246, 252, 255);
        if (!strstr(ch->title, "Mario Kart") && !strstr(ch->title, "Angry Birds")) {
            int bh = large ? 86 : 32;
            set_col(ui->r, 20, 42, 76, 198);
            SDL_Rect bar = {x, y + h - bh, w, bh};
            SDL_RenderFillRect(ui->r, &bar);
            draw_text_single_line_fit(ui, large ? ui->font_lg : ui->font_xs, ui->font_xs,
                                      ch->title, x + w / 2, y + h - bh / 2 - (large ? 14 : 6),
                                      (SDL_Color){255, 255, 255, 255}, 1, w - 20);
        }
        SDL_RenderSetClipRect(ui->r, NULL);
        return;
    }

    SDL_Texture *banner = banner_for_channel(&ui->assets, ch);
    draw_tex_or_rect(ui->r, banner, x, y, w, h, 246, 250, 254, 255);

    if (ch->type == CHAN_DISC) {
        if (!large) {
            int dcx = x + w / 2;
            int dcy = y + (int)lroundf((float)h * 0.44f);
            int dh = (int)lroundf((float)h * 0.72f);
            double spin_w = 0.14 + 0.86 * fabs(cos(t * 1.4));
            int dw = (int)lround((double)dh * spin_w);
            if (dw < 8) dw = 8;
            SDL_Texture *dtex = ui->assets.disc_silver ? ui->assets.disc_silver : ui->assets.disc_spinner;
            if (dtex) {
                SDL_Rect ref = {dcx - dw / 2, y + (int)lroundf((float)h * 0.80f), dw, dh / 3};
                SDL_SetTextureAlphaMod(dtex, 36);
                SDL_RenderCopyEx(ui->r, dtex, NULL, &ref, 0.0, NULL, SDL_FLIP_VERTICAL);
                SDL_SetTextureAlphaMod(dtex, 255);
                draw_tex_centered(ui->r, dtex, dcx, dcy, dw, dh);
            }
        } else {
            /* Exact my_DiskCh_a_R.brlyt studio backdrop + BackMask1 horizon + BackMask2 floor + contact shadows + reflections */
            int horizon_y = y + (int)lroundf((float)h * 0.557f); /* ~294px in 528px banner */
            int band_h = (int)lroundf((float)h * 0.178f);        /* ~94px BackMask1 band */
            set_col(ui->r, 250, 251, 253, 255);
            SDL_Rect top_w = {x, y, w, horizon_y - y};
            SDL_RenderFillRect(ui->r, &top_w);

            for (int sy = 0; sy < band_h; sy++) {
                float u = (float)sy / (float)fmaxf(1.0f, (float)(band_h - 1));
                Uint8 vr = (Uint8)(248.0f - 22.0f * u);
                Uint8 vg = (Uint8)(250.0f - 19.0f * u);
                Uint8 vb = (Uint8)(252.0f - 15.0f * u);
                set_col(ui->r, vr, vg, vb, 255);
                SDL_Rect row = {x, horizon_y + sy, w, 1};
                SDL_RenderFillRect(ui->r, &row);
            }

            set_col(ui->r, 226, 231, 237, 255);
            SDL_Rect flr = {x, horizon_y + band_h, w, y + h - (horizon_y + band_h)};
            SDL_RenderFillRect(ui->r, &flr);

            /* Side-by-side spinning Wii Disc (228px) + GameCube mini disc (150px, exact 1.52:1) + soft oval shadows + reflections */
            int dcx = x + (int)lroundf((float)w * 0.37f);
            int dcy = y + (int)lroundf((float)h * 0.355f);
            int dsz = 228;
            int gsz = 150;
            int gcx = x + (int)lroundf((float)w * 0.65f);
            int gcy = y + (int)lroundf((float)h * 0.425f);
            int shade_y = y + (int)lroundf((float)h * 0.61f);

            if (ui->assets.disc_shadow) {
                draw_tex_centered(ui->r, ui->assets.disc_shadow, dcx, shade_y, dsz - 12, 16);
                draw_tex_centered(ui->r, ui->assets.disc_shadow, gcx, shade_y, gsz - 8, 12);
            }

            double deg = fmod(t * 36.0, 360.0);
            if (ui->assets.disc_spinner) {
                SDL_Rect ref = {dcx - dsz / 2, shade_y + 10, dsz, (dsz * 38) / 100};
                SDL_SetTextureAlphaMod(ui->assets.disc_spinner, 38);
                SDL_RenderCopyEx(ui->r, ui->assets.disc_spinner, NULL, &ref, 0.0, NULL, SDL_FLIP_VERTICAL);
                SDL_SetTextureAlphaMod(ui->assets.disc_spinner, 255);

                SDL_Rect dst = {dcx - dsz / 2, dcy - dsz / 2, dsz, dsz};
                SDL_RenderCopyEx(ui->r, ui->assets.disc_spinner, NULL, &dst, deg, NULL, SDL_FLIP_NONE);
            }
            if (ui->assets.disc_gc_mini) {
                SDL_Rect gref = {gcx - gsz / 2, shade_y + 10, gsz, (gsz * 38) / 100};
                SDL_SetTextureAlphaMod(ui->assets.disc_gc_mini, 38);
                SDL_RenderCopyEx(ui->r, ui->assets.disc_gc_mini, NULL, &gref, 0.0, NULL, SDL_FLIP_VERTICAL);
                SDL_SetTextureAlphaMod(ui->assets.disc_gc_mini, 255);

                SDL_Rect gdst = {gcx - gsz / 2, gcy - gsz / 2, gsz, gsz};
                SDL_RenderCopyEx(ui->r, ui->assets.disc_gc_mini, NULL, &gdst, -deg * 0.8, NULL, SDL_FLIP_NONE);
            }
            draw_text_centered_xy(ui, ui->font_lg, "Select Start to open Game Library.",
                                  x + w / 2, y + (int)lroundf((float)h * 0.89f),
                                  (SDL_Color){92, 98, 108, 255});
        }
        SDL_RenderSetClipRect(ui->r, NULL);
        return;
    }

    if (ch->type == CHAN_PHOTO) {
        int pw = large ? 256 : (int)lroundf((float)w * 0.34f);
        int ph = (pw * 156) / 220;
        static const float px_f[3] = {0.22f, 0.50f, 0.78f};
        static const double ang[3] = {-7.5, 2.0, 8.5};
        for (int m = 0; m < 3; m++) {
            if (!ui->assets.photo_cards[m]) continue;
            int pcx = x + (int)lroundf((float)w * px_f[m]);
            int pcy = y + (int)lroundf((float)h * (large ? 0.56f : 0.61f)) +
                      (int)lround(sin(t * 1.4 + m * 1.4) * (large ? 6.0 : 2.0));
            SDL_Rect dst = {pcx - pw / 2, pcy - ph / 2, pw, ph};
            SDL_RenderCopyEx(ui->r, ui->assets.photo_cards[m], NULL, &dst,
                             ang[m] + sin(t * 0.8 + m) * 2.0, NULL, SDL_FLIP_NONE);
        }
        if (large) {
            draw_text_centered_xy(ui, ui->font_sm,
                                  "View and interact with photos and media saved to your console.",
                                  x + w / 2, y + h - 38, (SDL_Color){58, 52, 46, 255});
        }
        SDL_RenderSetClipRect(ui->r, NULL);
        return;
    }

    if (ch->type == CHAN_LIBRARY || ch->type == CHAN_HBC) {
        if (ui->assets.hbc_wave) {
            int wave_w = (int)lroundf((float)w * 0.92f);
            int wave_h = large ? 38 : 14;
            int wy = y + (int)lroundf((float)h * 0.84f) + (int)lround(sin(t * 2.1) * (large ? 4.0 : 1.5));
            int wx = x + w / 2 + (int)lround(cos(t * 1.3) * (large ? 8.0 : 2.5));
            SDL_SetTextureAlphaMod(ui->assets.hbc_wave, 155);
            draw_tex_centered(ui->r, ui->assets.hbc_wave, wx, wy, wave_w, wave_h);
            SDL_SetTextureAlphaMod(ui->assets.hbc_wave, 255);
        }
        SDL_RenderSetClipRect(ui->r, NULL);
        return;
    }

    SDL_RenderSetClipRect(ui->r, NULL);
}

static void draw_pointer(UIContext *ui, const AppState *app) {
    if (!app->pointer_visible || app->screen == SCREEN_HEALTH) return;
    if (app->screen == SCREEN_SETUP && (app->setup_step == 0 || app->setup_step == 1)) return;
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool grabbing = (app->pointer_down && ui->assets.cursor_p1_grab);
    SDL_Texture *idle_cur = ui->assets.cursor_p1_hd ? ui->assets.cursor_p1_hd : ui->assets.cursor_p1;
    SDL_Texture *cur = grabbing ? ui->assets.cursor_p1_grab : idle_cur;
    double angle = (double)app->pointer_tilt - 6.0;

    if (cur) {
        int w = grabbing ? 52 : 42;
        int h = grabbing ? 52 : 67;
        int offx = grabbing ? 18 : 10;
        int offy = grabbing ? 14 : 4;
        SDL_Point pivot = {offx, offy};
        if (ui->assets.cursor_p1_shadow) {
            SDL_Rect sdst = {px - offx + 4, py - offy + 6, w, h};
            SDL_SetTextureAlphaMod(ui->assets.cursor_p1_shadow, 100);
            SDL_RenderCopyEx(ui->r, ui->assets.cursor_p1_shadow, NULL, &sdst,
                             angle, &pivot, SDL_FLIP_NONE);
            SDL_SetTextureAlphaMod(ui->assets.cursor_p1_shadow, 255);
        }
        SDL_SetTextureAlphaMod(cur, 255);
        SDL_Rect dst = {px - offx, py - offy, w, h};
        SDL_RenderCopyEx(ui->r, cur, NULL, &dst, angle, &pivot, SDL_FLIP_NONE);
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

static void draw_white_warning_triangle(SDL_Renderer *r, int cx, int cy) {
    SDL_Vertex v[3] = {
        {{(float)cx, (float)(cy - 18)}, {255, 255, 255, 255}, {0, 0}},
        {{(float)(cx - 21), (float)(cy + 16)}, {255, 255, 255, 255}, {0, 0}},
        {{(float)(cx + 21), (float)(cy + 16)}, {255, 255, 255, 255}, {0, 0}},
    };
    SDL_RenderGeometry(r, NULL, v, 3, NULL, 0);
    set_col(r, 0, 0, 0, 255);
    SDL_Rect bar = {cx - 2, cy - 8, 4, 15};
    SDL_RenderFillRect(r, &bar);
    SDL_Rect dot = {cx - 2, cy + 10, 4, 4};
    SDL_RenderFillRect(r, &dot);
}

static void render_health(UIContext *ui, const AppState *app, uint32_t ticks) {
    set_col(ui->r, 0, 0, 0, 255);
    SDL_RenderClear(ui->r);

    /* Exact it_Has_a_SeenIn.brlan 30-frame (0.500s) fade-in */
    uint32_t elapsed = (ticks >= app->health_start_tick) ? (ticks - app->health_start_tick) : 500;
    float fade_in = fminf(1.0f, (float)elapsed / 500.0f);
    Uint8 ha = (Uint8)(fade_in * 255.0f);

    draw_white_warning_triangle(ui->r, 342, 118);

    draw_text(ui, ui->font_health_hdr ? ui->font_health_hdr : ui->font_lg,
              "WARNING-HEALTH AND SAFETY", 662, 102,
              (SDL_Color){255, 255, 255, ha}, 1, 0);

    draw_text(ui, ui->font_health_body ? ui->font_health_body : ui->font_md,
              "BEFORE PLAYING, READ YOUR OPERATIONS",
              640, 226, (SDL_Color){248, 249, 252, ha}, 1, 0);
    draw_text(ui, ui->font_health_body ? ui->font_health_body : ui->font_md,
              "MANUAL FOR IMPORTANT INFORMATION",
              640, 262, (SDL_Color){248, 249, 252, ha}, 1, 0);
    draw_text(ui, ui->font_health_body ? ui->font_health_body : ui->font_md,
              "ABOUT YOUR HEALTH AND SAFETY.",
              640, 298, (SDL_Color){248, 249, 252, ha}, 1, 0);

    draw_text(ui, ui->font_sm, "Also online at", 640, 412, (SDL_Color){236, 238, 242, ha}, 1, 0);
    draw_text(ui, ui->font_md, "cafeos.local/healthsafety/", 640, 444, (SDL_Color){246, 248, 252, ha}, 1, 0);

    /* Exact it_Has_a_Push.brlan 60-frame (1.000s) smooth cosine pulse at Push_EU_ENG y=651 */
    double phase = fmod((double)ticks * 0.001, 1.0);
    float pulse_f = 0.42f + 0.58f * (0.5f - 0.5f * cosf((float)(phase * 6.28318530717958647692)));
    Uint8 pa = (Uint8)(pulse_f * fade_in * 255.0f);
    SDL_Color pcol = {255, 255, 255, pa};
    draw_text_centered_xy(ui, ui->font_lg, "Press      to continue.", 640, 651, pcol);
    int acx = 602, acy = 651;
    if (ui->assets.health_a_badge) {
        SDL_SetTextureAlphaMod(ui->assets.health_a_badge, pa);
        draw_tex_centered(ui->r, ui->assets.health_a_badge, acx, acy, 34, 34);
        SDL_SetTextureAlphaMod(ui->assets.health_a_badge, 255);
    } else {
        draw_text_centered_xy(ui, ui->font_sm, "A", acx, acy, pcol);
    }
}

static void draw_wii_lcd_clock(UIContext *ui, const AppState *app, uint32_t ticks) {
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);

    float cf = app ? app->boot_clock_fade : 1.0f;
    if (cf < 0.45f) {
        Uint8 wa = (Uint8)((1.0f - cf / 0.45f) * 255.0f);
        draw_text_centered_xy(ui, ui->font_lg, "Wii Menu", 640, 553, (SDL_Color){42, 182, 240, wa});
    }

    if (cf > 0.25f) {
        Uint8 ca = (Uint8)(fminf(1.0f, (cf - 0.25f) / 0.75f) * 255.0f);
        int h24 = tm_now.tm_hour;
        bool is_pm = (h24 >= 12);
        int h12 = h24 % 12;
        if (h12 == 0) h12 = 12;
        int m = tm_now.tm_min;

        /* Exact my_Clock_a_Min.brlan 66-frame (1.100s) colon alpha curve */
        float fr = fmodf((float)ticks * 0.06f, 66.0f);
        float colon_f = 1.0f;
        if (fr < 5.0f) colon_f = 1.0f - (fr / 5.0f);
        else if (fr < 53.0f) colon_f = 0.0f;
        else if (fr < 63.0f) colon_f = (fr - 53.0f) / 10.0f;
        Uint8 colon_a = (Uint8)((float)ca * colon_f);

        if (ui->assets.clock_digits[0] && ui->assets.clock_colon) {
            /* Exact my_Clock_a.brlyt N_Clock1 centered at (640, 553) */
            int dw = 38, dh = 58, cw = 18;
            int d0 = h12 / 10;
            int d1 = h12 % 10;
            int m0 = m / 10;
            int m1 = m % 10;
            int total_w = (d0 > 0 ? dw : 0) + dw + cw + dw + dw + 52;
            int x = 640 - total_w / 2;
            int y = 524;

            if (d0 > 0 && ui->assets.clock_digits[d0]) {
                SDL_SetTextureAlphaMod(ui->assets.clock_digits[d0], ca);
                draw_tex(ui->r, ui->assets.clock_digits[d0], x, y, dw, dh);
                SDL_SetTextureAlphaMod(ui->assets.clock_digits[d0], 255);
                x += dw;
            }
            SDL_SetTextureAlphaMod(ui->assets.clock_digits[d1], ca);
            draw_tex(ui->r, ui->assets.clock_digits[d1], x, y, dw, dh);
            SDL_SetTextureAlphaMod(ui->assets.clock_digits[d1], 255);
            x += dw;
            if (colon_a > 2) {
                SDL_SetTextureAlphaMod(ui->assets.clock_colon, colon_a);
                draw_tex(ui->r, ui->assets.clock_colon, x - 2, y, cw + 4, dh);
                SDL_SetTextureAlphaMod(ui->assets.clock_colon, 255);
            }
            x += cw;
            SDL_SetTextureAlphaMod(ui->assets.clock_digits[m0], ca);
            draw_tex(ui->r, ui->assets.clock_digits[m0], x, y, dw, dh);
            SDL_SetTextureAlphaMod(ui->assets.clock_digits[m0], 255);
            x += dw;
            SDL_SetTextureAlphaMod(ui->assets.clock_digits[m1], ca);
            draw_tex(ui->r, ui->assets.clock_digits[m1], x, y, dw, dh);
            SDL_SetTextureAlphaMod(ui->assets.clock_digits[m1], 255);
            x += dw + 4;
            SDL_Texture *ampm = is_pm ? ui->assets.clock_pm : ui->assets.clock_am;
            if (ampm) {
                SDL_SetTextureAlphaMod(ampm, ca);
                draw_tex(ui->r, ampm, x, y + 28, 48, 30);
                SDL_SetTextureAlphaMod(ampm, 255);
            }
        } else {
            bool colon_on = colon_f > 0.5f;
            char clock_buf[32];
            snprintf(clock_buf, sizeof(clock_buf), colon_on ? "%d:%02d %s" : "%d %02d %s",
                     h12, m, is_pm ? "PM" : "AM");
            draw_text(ui, ui->font_clock, clock_buf, 640, 524, (SDL_Color){114, 118, 126, ca}, 1, 0);
        }
    }

    char wday[16], date_buf[48];
    strftime(wday, sizeof(wday), "%a", &tm_now);
    snprintf(date_buf, sizeof(date_buf), "%s %d/%d", wday, tm_now.tm_mon + 1, tm_now.tm_mday);
    draw_text_centered_xy(ui, ui->font_xl ? ui->font_xl : ui->font_lg, date_buf, 640, 626,
                          (SDL_Color){100, 104, 112, 255});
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
            int bw = (int)lroundf(250.0f * sc);
            int bh = (int)lroundf(132.0f * sc);
            draw_channel_banner_art(ui, ch, cx - bw / 2, cy - bh / 2, bw, bh, ticks, false);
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

    /* Horizontal sliding page transition + adjacent page edge peek (exact 02_grid_main.png) */
    int slide_px = (int)lroundf(app->page_slide_x * ((float)PAGE_STRIDE_X / (float)LOGICAL_W));
    if (abs(slide_px) > 1 && app->prev_page != app->current_page) {
        int dir = (app->page_slide_x > 0.0f) ? 1 : -1;
        int prev_off = slide_px - dir * PAGE_STRIDE_X;
        render_grid_page(ui, app, app->prev_page, prev_off, ticks, false);
        render_grid_page(ui, app, app->current_page, slide_px, ticks, false);
    } else {
        if (app->current_page > 0) {
            render_grid_page(ui, app, app->current_page - 1, -PAGE_STRIDE_X, ticks, false);
        }
        if (app->current_page < MAX_PAGES - 1) {
            render_grid_page(ui, app, app->current_page + 1, PAGE_STRIDE_X, ticks, false);
        }
        render_grid_page(ui, app, app->current_page, 0, ticks, true);
    }

    /* Exact my_IplTopBalloon_a_BalloonInOut.brlan: 6f scale 0.90 -> 1.00 + fade 0 -> 255 */
    if (app->tooltip_slot >= 0 && app->tooltip_alpha > 0.02f && fabsf(app->page_slide_x) < 2.0f) {
        int col = app->tooltip_slot % 4;
        int row = app->tooltip_slot / 4;
        int tx = GRID_X0 + col * (TILE_W + TILE_GAP_X) + TILE_W / 2;
        int ty = GRID_Y0 + row * (TILE_H + TILE_GAP_Y) + TILE_H + 6;
        float ts = 0.90f + 0.10f * app->tooltip_alpha;
        int tw = (int)lroundf(256.0f * ts);
        int th = (int)lroundf(50.0f * ts);
        int tcy = ty + 24;
        int idx = app->current_page * SLOTS_PER_PAGE + app->tooltip_slot;
        Uint8 a = (Uint8)(app->tooltip_alpha * 255.0f);

        if (ui->assets.tooltip_pill) {
            SDL_SetTextureAlphaMod(ui->assets.tooltip_pill, a);
            draw_tex_centered(ui->r, ui->assets.tooltip_pill, tx, tcy, tw, th);
            SDL_SetTextureAlphaMod(ui->assets.tooltip_pill, 255);
        } else {
            set_col(ui->r, 255, 255, 255, a);
            SDL_Rect fb = {tx - tw / 2, tcy - th / 2, tw, th};
            SDL_RenderFillRect(ui->r, &fb);
        }
        draw_text_single_line_fit(ui, ui->font_xs, NULL, app->channels[idx].title,
                                  tx, tcy - 8, (SDL_Color){58, 70, 88, a}, 1, tw - 32);
    }

    /* Page Arrows + optional Wii Remote + / - hover bubbles + click flash (exact my_IplTop_e.brlyt y=276) */
    int bob = (int)(3.0 * sin((double)ticks * 0.005));
    if (app->current_page > 0) {
        int aw = (int)lroundf(42.0f * app->arrow_l_scale);
        int ah = (int)lroundf(76.0f * app->arrow_l_scale);
        if (app->hover_id == 103 && ui->assets.btn_minus_bubble) {
            draw_tex_centered(ui->r, ui->assets.btn_minus_bubble, BTN_PREV_CX + 12, BTN_PREV_CY, 76, 76);
        }
        if (ui->assets.arrow_left) {
            draw_tex_centered(ui->r, ui->assets.arrow_left, BTN_PREV_CX - bob, BTN_PREV_CY, aw, ah);
            if (app->click_flash_timer > 0.0f && app->click_flash_id == 103) {
                Uint8 fa = (Uint8)fminf(200.0f, app->click_flash_timer * 1400.0f);
                draw_tex_add_centered(ui->r, ui->assets.arrow_left, BTN_PREV_CX - bob, BTN_PREV_CY,
                                      aw + 10, ah + 14, fa);
            }
        } else {
            draw_text(ui, ui->font_lg, "<", BTN_PREV_CX - bob, BTN_PREV_CY - 18,
                      (SDL_Color){58, 148, 225, 255}, 1, 0);
        }
    }
    if (app->current_page < MAX_PAGES - 1) {
        int aw = (int)lroundf(42.0f * app->arrow_r_scale);
        int ah = (int)lroundf(76.0f * app->arrow_r_scale);
        if (app->hover_id == 104 && ui->assets.btn_plus_bubble) {
            draw_tex_centered(ui->r, ui->assets.btn_plus_bubble, BTN_NEXT_CX - 12, BTN_NEXT_CY, 76, 76);
        }
        if (ui->assets.arrow_right) {
            draw_tex_centered(ui->r, ui->assets.arrow_right, BTN_NEXT_CX + bob, BTN_NEXT_CY, aw, ah);
            if (app->click_flash_timer > 0.0f && app->click_flash_id == 104) {
                Uint8 fa = (Uint8)fminf(200.0f, app->click_flash_timer * 1400.0f);
                draw_tex_add_centered(ui->r, ui->assets.arrow_right, BTN_NEXT_CX + bob, BTN_NEXT_CY,
                                      aw + 10, ah + 14, fa);
            }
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
    draw_wii_lcd_clock(ui, app, ticks);

    /* Left circular Wii button (exact my_IplTop_e.brlyt 124x126 @ (115, 606)) */
    int wii_w = (int)lroundf(124.0f * app->btn_wii_scale);
    int wii_h = (int)lroundf(126.0f * app->btn_wii_scale);
    if (ui->assets.btn_wii) {
        draw_tex_centered(ui->r, ui->assets.btn_wii, BTN_WII_CX, BTN_WII_CY, wii_w, wii_h);
    } else {
        set_col(ui->r, 248, 250, 252, 255);
        SDL_Rect wii_fb = {BTN_WII_CX - 54, BTN_WII_CY - 54, 108, 108};
        SDL_RenderFillRect(ui->r, &wii_fb);
        draw_text_centered_xy(ui, ui->font_md, "Wii", BTN_WII_CX, BTN_WII_CY,
                              (SDL_Color){98, 112, 132, 255});
    }

    /* SD Card button beside Wii button (exact mn_Sdcard_Btn.brlyt 68x84) */
    bool h_sd = point_in_rect(px, py, BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H);
    SDL_Texture *sd_tex = (h_sd && ui->assets.btn_sd_card_hover)
        ? ui->assets.btn_sd_card_hover : ui->assets.btn_sd_card;
    int sdw = (int)lroundf((float)BTN_SD_W * app->btn_sd_scale);
    int sdh = (int)lroundf((float)BTN_SD_H * app->btn_sd_scale);
    if (sd_tex) {
        draw_tex_centered(ui->r, sd_tex, BTN_SD_X + BTN_SD_W / 2, BTN_SD_Y + BTN_SD_H / 2, sdw, sdh);
    } else {
        set_col(ui->r, h_sd ? 245 : 226, h_sd ? 250 : 232, 240, 255);
        SDL_Rect sd_fb = {BTN_SD_X, BTN_SD_Y, BTN_SD_W, BTN_SD_H};
        SDL_RenderFillRect(ui->r, &sd_fb);
        draw_text_centered_xy(ui, ui->font_xs, "SD", BTN_SD_X + BTN_SD_W / 2,
                              BTN_SD_Y + BTN_SD_H / 2, (SDL_Color){80, 94, 114, 255});
    }

    /* Right circular Message Board button (exact my_IplTop_e.brlyt 124x126 @ (1165, 606)) */
    int mail_w = (int)lroundf(124.0f * app->btn_mail_scale);
    int mail_h = (int)lroundf(126.0f * app->btn_mail_scale);
    if (ui->assets.btn_mail) {
        draw_tex_centered(ui->r, ui->assets.btn_mail, BTN_MAIL_CX, BTN_MAIL_CY, mail_w, mail_h);
    } else {
        set_col(ui->r, 248, 250, 252, 255);
        SDL_Rect mail_fb = {BTN_MAIL_CX - 54, BTN_MAIL_CY - 54, 108, 108};
        SDL_RenderFillRect(ui->r, &mail_fb);
    }
    if (app->message_count > 0) {
        char mcnt[16];
        snprintf(mcnt, sizeof(mcnt), "%d", app->message_count);
        draw_text_centered_xy(ui, ui->font_md, mcnt, BTN_MAIL_CX, 635,
                              (SDL_Color){118, 124, 134, 255});
    }
}

static void render_channel_preview(UIContext *ui, const AppState *app, uint32_t ticks) {
    float e = ease_out_cubic(app->zoom_progress);
    const ChannelSlot *ch = &app->channels[app->preview_channel];

    if (e < 0.999f) {
        render_grid(ui, app, ticks);
        /* Exact my_TVMask_a_Apear.brlan: fade dim 0 -> 200/255 over first 10/16 of zoom, then opaque */
        float mask_t = fminf(1.0f, e / 0.625f);
        Uint8 dim_a = (e > 0.625f)
            ? (Uint8)(200.0f + ((e - 0.625f) / 0.375f) * 55.0f)
            : (Uint8)(mask_t * 200.0f);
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
    draw_channel_banner_art(ui, ch, bx, by, bw, bh, ticks, e > 0.35f);

    if (ui->assets.preview_tv_frame && e > 0.15f) {
        if (e < 0.999f) {
            Uint8 fa = (Uint8)(((e - 0.15f) / 0.85f) * 255.0f);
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
        bool hl = point_in_circle(px, py, PREVIEW_PREV_CX, PREVIEW_PREV_CY, PREVIEW_ARROW_R);
        bool hr = point_in_circle(px, py, PREVIEW_NEXT_CX, PREVIEW_NEXT_CY, PREVIEW_ARROW_R);
        if (hl && ui->assets.btn_minus_bubble) {
            SDL_SetTextureAlphaMod(ui->assets.btn_minus_bubble, aa);
            draw_tex_centered(ui->r, ui->assets.btn_minus_bubble, PREVIEW_PREV_CX + 10, PREVIEW_PREV_CY, 80, 80);
            SDL_SetTextureAlphaMod(ui->assets.btn_minus_bubble, 255);
        }
        if (ui->assets.arrow_left) {
            SDL_SetTextureAlphaMod(ui->assets.arrow_left, aa);
            draw_tex_centered(ui->r, ui->assets.arrow_left, PREVIEW_PREV_CX - bob, PREVIEW_PREV_CY,
                              hl ? 46 : 42, hl ? 84 : 76);
            SDL_SetTextureAlphaMod(ui->assets.arrow_left, 255);
            if (app->click_flash_timer > 0.0f && app->click_flash_id == 202) {
                Uint8 fa = (Uint8)fminf(200.0f, app->click_flash_timer * 1400.0f);
                draw_tex_add_centered(ui->r, ui->assets.arrow_left, PREVIEW_PREV_CX - bob, PREVIEW_PREV_CY,
                                      (hl ? 46 : 42) + 10, (hl ? 84 : 76) + 14, fa);
            }
        }
        if (hr && ui->assets.btn_plus_bubble) {
            SDL_SetTextureAlphaMod(ui->assets.btn_plus_bubble, aa);
            draw_tex_centered(ui->r, ui->assets.btn_plus_bubble, PREVIEW_NEXT_CX - 10, PREVIEW_NEXT_CY, 80, 80);
            SDL_SetTextureAlphaMod(ui->assets.btn_plus_bubble, 255);
        }
        if (ui->assets.arrow_right) {
            SDL_SetTextureAlphaMod(ui->assets.arrow_right, aa);
            draw_tex_centered(ui->r, ui->assets.arrow_right, PREVIEW_NEXT_CX + bob, PREVIEW_NEXT_CY,
                              hr ? 46 : 42, hr ? 84 : 76);
            SDL_SetTextureAlphaMod(ui->assets.arrow_right, 255);
            if (app->click_flash_timer > 0.0f && app->click_flash_id == 203) {
                Uint8 fa = (Uint8)fminf(200.0f, app->click_flash_timer * 1400.0f);
                draw_tex_add_centered(ui->r, ui->assets.arrow_right, PREVIEW_NEXT_CX + bob, PREVIEW_NEXT_CY,
                                      (hr ? 46 : 42) + 10, (hr ? 84 : 76) + 14, fa);
            }
        }
    }

    int tray_dy = (int)lroundf((1.0f - e) * 190.0f);
    int back_cx = PREVIEW_BACK_X + PREVIEW_BACK_W / 2;
    int back_cy = PREVIEW_BACK_Y + PREVIEW_BACK_H / 2 + tray_dy;
    int start_cx = PREVIEW_START_X + PREVIEW_START_W / 2;
    int start_cy = PREVIEW_START_Y + PREVIEW_START_H / 2 + tray_dy;
    int back_w = (int)lroundf((float)PREVIEW_BACK_W * app->preview_back_scale);
    int back_h = (int)lroundf((float)PREVIEW_BACK_H * app->preview_back_scale);
    int start_w = (int)lroundf((float)PREVIEW_START_W * app->preview_start_scale);
    int start_h = (int)lroundf((float)PREVIEW_START_H * app->preview_start_scale);

    if (ui->assets.btn_wii_menu) {
        draw_tex_centered(ui->r, ui->assets.btn_wii_menu, back_cx, back_cy, back_w, back_h);
        if (app->hover_id == 200) {
            draw_tex_add_centered(ui->r, ui->assets.btn_wii_menu, back_cx, back_cy, back_w + 4, back_h + 2, 42);
        }
    } else {
        draw_back_pill(ui, back_cx - back_w / 2, back_cy - back_h / 2, back_w, back_h,
                       "Wii Menu", app->hover_id == 200);
    }

    SDL_Texture *start_tex = ui->assets.btn_start;
    if (start_tex) {
        draw_tex_centered(ui->r, start_tex, start_cx, start_cy, start_w, start_h);
        if (app->hover_id == 201) {
            draw_tex_add_centered(ui->r, start_tex, start_cx, start_cy, start_w + 4, start_h + 2, 42);
        }
    } else {
        draw_back_pill(ui, start_cx - start_w / 2, start_cy - start_h / 2, start_w, start_h,
                       "Start", app->hover_id == 201);
    }
}

static void render_dark_tab_chrome_ex(UIContext *ui, const AppState *app, const char *tab_title,
                                      const char *right_stamp, bool use_dm_icon) {
    /* Matte black top header + white folder tab + 3px white line (exact Wii 4.3 System Settings / Data Management) */
    set_col(ui->r, 0, 0, 0, 255);
    SDL_Rect top_bar = {0, 0, LOGICAL_W, 98};
    SDL_RenderFillRect(ui->r, &top_bar);

    if (tab_title && tab_title[0]) {
        bool dm = (use_dm_icon && ui->assets.dm_hdr_tab);
        SDL_Texture *tab_tex = dm ? ui->assets.dm_hdr_tab : ui->assets.settings_hdr_tab;
        if (tab_tex) {
            draw_tex(ui->r, tab_tex, dm ? 68 : 48, 24, dm ? 520 : 540, 74);
        } else {
            set_col(ui->r, 240, 242, 246, 255);
            SDL_Rect tab = {68, 24, 520, 74};
            SDL_RenderFillRect(ui->r, &tab);
        }
        int title_x = dm ? 156 : 112;
        draw_text(ui, ui->font_lg, tab_title, title_x, 45, (SDL_Color){68, 74, 84, 255}, 0, 420);
    }
    if (right_stamp && right_stamp[0]) {
        draw_text(ui, ui->font_md, right_stamp, 1188, 44, (SDL_Color){220, 226, 234, 255}, 2, 0);
    }

    set_col(ui->r, 255, 255, 255, 255);
    SDL_Rect top_line = {0, 98, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &top_line);

    draw_wii_dark_scanlines(ui, 101, 465);

    set_col(ui->r, 255, 255, 255, 255);
    SDL_Rect bot_line = {0, 566, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &bot_line);

    set_col(ui->r, 0, 0, 0, 255);
    SDL_Rect bot_bar = {0, 569, LOGICAL_W, 151};
    SDL_RenderFillRect(ui->r, &bot_bar);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    bool h_back = point_in_rect(px, py, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H);
    draw_back_pill(ui, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H, "Back", h_back);
}

static void render_dark_tab_chrome(UIContext *ui, const AppState *app, const char *tab_title,
                                   const char *right_stamp) {
    render_dark_tab_chrome_ex(ui, app, tab_title, right_stamp, false);
}

static void render_subscreen_frame(UIContext *ui, const AppState *app, const char *title) {
    render_dark_tab_chrome(ui, app, title, NULL);
}

static void render_wii_options(UIContext *ui, const AppState *app) {
    /* Exact 1-to-1 Wii Options: matte black header + Wii logo top-right, dark scanlines center, black footer */
    render_dark_tab_chrome(ui, app, NULL, NULL);
    if (ui->assets.wii_logo_white) {
        draw_tex(ui->r, ui->assets.wii_logo_white, 1084, 22, 132, 58);
    } else {
        draw_text(ui, ui->font_xl, "Wii", 1196, 30, (SDL_Color){255, 255, 255, 255}, 2, 0);
    }

    int w1 = (int)lroundf((float)OPT_CARD_W * app->opt_data_scale);
    int h1 = (int)lroundf((float)OPT_CARD_H * app->opt_data_scale);
    int w2 = (int)lroundf((float)OPT_CARD_W * app->opt_set_scale);
    int h2 = (int)lroundf((float)OPT_CARD_H * app->opt_set_scale);

    if (ui->assets.opt_data_mgmt) {
        draw_tex_centered(ui->r, ui->assets.opt_data_mgmt, OPT_DATA_CX, OPT_BUBBLE_CY, w1, h1);
        if (app->hover_id == 300) {
            draw_tex_add_centered(ui->r, ui->assets.opt_data_mgmt, OPT_DATA_CX, OPT_BUBBLE_CY, w1 + 4, h1 + 4, 36);
        }
    } else if (ui->assets.bubble_data_mgmt) {
        draw_tex_centered(ui->r, ui->assets.bubble_data_mgmt, OPT_DATA_CX, OPT_BUBBLE_CY, 316, 316);
        draw_text_centered_xy(ui, ui->font_tile, "Data Management", OPT_DATA_CX, OPT_BUBBLE_CY + 58,
                              (SDL_Color){62, 74, 92, 255});
    }

    if (ui->assets.opt_wii_settings) {
        draw_tex_centered(ui->r, ui->assets.opt_wii_settings, OPT_SET_CX, OPT_BUBBLE_CY, w2, h2);
        if (app->hover_id == 301) {
            draw_tex_add_centered(ui->r, ui->assets.opt_wii_settings, OPT_SET_CX, OPT_BUBBLE_CY, w2 + 4, h2 + 4, 36);
        }
    } else if (ui->assets.bubble_wii_settings) {
        draw_tex_centered(ui->r, ui->assets.bubble_wii_settings, OPT_SET_CX, OPT_BUBBLE_CY, 316, 316);
        draw_text_centered_xy(ui, ui->font_tile, "Wii Settings", OPT_SET_CX, OPT_BUBBLE_CY + 58,
                              (SDL_Color){62, 74, 92, 255});
    }
}

static void render_data_mgmt(UIContext *ui, const AppState *app) {
    render_dark_tab_chrome_ex(ui, app, "Data Management", NULL, true);
    if (ui->assets.wii_logo_white) {
        draw_tex(ui->r, ui->assets.wii_logo_white, 1084, 22, 132, 58);
    }

    static const int card_cx[3] = {264, 640, 1016};
    SDL_Texture *cards[3] = {
        ui->assets.dm_card_channels,
        ui->assets.dm_card_savedata,
        ui->assets.dm_card_nand,
    };
    static const char *fallback_labels[3] = {"Channels / Games", "Save Data & Mii", "BYO-NAND"};

    for (int i = 0; i < 3; i++) {
        int cw = (int)lroundf(320.0f * app->dm_scale[i]);
        int ch = (int)lroundf(266.0f * app->dm_scale[i]);
        if (cards[i]) {
            draw_tex_centered(ui->r, cards[i], card_cx[i], 296, cw, ch);
            if (app->hover_id == 310 + i) {
                draw_tex_add_centered(ui->r, cards[i], card_cx[i], 296, cw + 4, ch + 4, 36);
            }
        } else {
            draw_pill_button(ui, card_cx[i] - 150, 230, 300, 100, fallback_labels[i],
                             app->hover_id == 310 + i, false);
        }
    }

    if (ui->assets.status_strip) {
        draw_tex(ui->r, ui->assets.status_strip, 120, 466, 1040, 68);
    } else if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 120, 466, 1040, 68);
    }
    char summary[256];
    snprintf(summary, sizeof(summary),
             "Titles: %d   |   Active Mii: %s   |   NAND: %s   |   Storage: %s",
             app->game_count,
             app->profiles[app->active_profile].name,
             app->sys.nand_present ? "READY" : "Not Installed",
             app->sys.storage_str);
    draw_text_centered_xy(ui, ui->font_sm, summary, 640, 500, (SDL_Color){54, 68, 90, 255});
}

static void render_library(UIContext *ui, const AppState *app) {
    render_dark_tab_chrome(ui, app, "Game Library", "Wii & GameCube");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool h_rescan = point_in_rect(px, py, 896, OPT_BACK_Y, 265, OPT_BACK_H);
    draw_back_pill(ui, 896, OPT_BACK_Y, 265, OPT_BACK_H, "Rescan USB", h_rescan);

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
        int ry = 114 + i * 112;
        bool hov = point_in_rect(px, py, 180, ry, 920, 100) || (app->library_selected == gi);
        SDL_Texture *card_tex = hov
            ? (ui->assets.library_card_hover ? ui->assets.library_card_hover : ui->assets.pill_hover)
            : (ui->assets.library_card_idle ? ui->assets.library_card_idle : ui->assets.pill_white);
        draw_tex_or_rect(ui->r, card_tex, 180, ry, 920, 100,
                         hov ? 186 : 246, hov ? 196 : 248, 255, 255);

        ChannelSlot tmp;
        memset(&tmp, 0, sizeof(tmp));
        tmp.type = CHAN_GAME;
        snprintf(tmp.title, sizeof(tmp.title), "%.63s", app->games[gi].title);
        SDL_Texture *thumb = banner_for_channel(&ui->assets, &tmp);
        if (thumb) {
            draw_tex(ui->r, thumb, 204, ry + 12, 148, 76);
        }
        draw_text_single_line_fit(ui, ui->font_lg, ui->font_md, app->games[gi].title,
                                  376, ry + 26,
                                  hov ? (SDL_Color){24, 34, 68, 255} : (SDL_Color){48, 62, 82, 255},
                                  0, 480);
        char info[64];
        snprintf(info, sizeof(info), "%s  |  %u MB", app->games[gi].ext, app->games[gi].size_mb);
        draw_text(ui, ui->font_sm, info, 1068, ry + 36,
                  hov ? (SDL_Color){42, 62, 118, 255} : (SDL_Color){96, 112, 134, 255}, 2, 0);
    }
}

static void render_profiles(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Mii Channel (Local Profiles)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool h_add = point_in_rect(px, py, 896, OPT_BACK_Y, 265, OPT_BACK_H);
    draw_pill_button(ui, 896, OPT_BACK_Y, 265, OPT_BACK_H, "+ New Mii", h_add, true);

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

static const char *k_setup_langs[4] = {"English", "Türkçe", "Français", "Español"};
static const char *k_setup_countries[12] = {
    "Turkey", "United States", "United Kingdom", "Germany",
    "France", "Spain", "Italy", "Japan",
    "Canada", "Netherlands", "Brazil", "Australia"
};

static void draw_orange_selection_brackets(SDL_Renderer *r, int x, int y, int w, int h) {
    int bx0 = x - 6, by0 = y - 5, bx1 = x + w + 6, by1 = y + h + 5;
    int arm = 18, th = 5;
    set_col(r, 232, 90, 28, 255);
    /* Top-left */
    SDL_Rect tlh = {bx0, by0, arm, th}, tlv = {bx0, by0, th, arm};
    /* Top-right */
    SDL_Rect trh = {bx1 - arm, by0, arm, th}, trv = {bx1 - th, by0, th, arm};
    /* Bottom-left */
    SDL_Rect blh = {bx0, by1 - th, arm, th}, blv = {bx0, by1 - arm, th, arm};
    /* Bottom-right */
    SDL_Rect brh = {bx1 - arm, by1 - th, arm, th}, brv = {bx1 - th, by1 - arm, th, arm};
    SDL_RenderFillRect(r, &tlh); SDL_RenderFillRect(r, &tlv);
    SDL_RenderFillRect(r, &trh); SDL_RenderFillRect(r, &trv);
    SDL_RenderFillRect(r, &blh); SDL_RenderFillRect(r, &blv);
    SDL_RenderFillRect(r, &brh); SDL_RenderFillRect(r, &brv);
}

static void render_setup_chrome(UIContext *ui, const char *tab_title) {
    set_col(ui->r, 0, 0, 0, 255);
    SDL_Rect top_bar = {0, 0, LOGICAL_W, 98};
    SDL_RenderFillRect(ui->r, &top_bar);

    if (tab_title && tab_title[0]) {
        if (ui->assets.settings_hdr_tab) {
            draw_tex(ui->r, ui->assets.settings_hdr_tab, 48, 24, 540, 74);
        } else {
            set_col(ui->r, 240, 242, 246, 255);
            SDL_Rect tab = {68, 24, 520, 74};
            SDL_RenderFillRect(ui->r, &tab);
        }
        draw_text(ui, ui->font_lg, tab_title, 112, 45, (SDL_Color){68, 74, 84, 255}, 0, 420);
    }

    set_col(ui->r, 255, 255, 255, 255);
    SDL_Rect top_line = {0, 98, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &top_line);

    draw_wii_dark_scanlines(ui, 101, 465);

    set_col(ui->r, 255, 255, 255, 255);
    SDL_Rect bot_line = {0, 566, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &bot_line);

    set_col(ui->r, 0, 0, 0, 255);
    SDL_Rect bot_bar = {0, 569, LOGICAL_W, 151};
    SDL_RenderFillRect(ui->r, &bot_bar);
}

static void draw_kb_tex_hover(SDL_Renderer *r, SDL_Texture *tex, int x, int y, int w, int h,
                              Uint8 fr, Uint8 fg, Uint8 fb, Uint8 fa, bool hovered) {
    if (tex && hovered) {
        SDL_SetTextureColorMod(tex, 196, 232, 255);
    }
    draw_tex_or_rect(r, tex, x, y, w, h, fr, fg, fb, fa);
    if (tex && hovered) {
        SDL_SetTextureColorMod(tex, 255, 255, 255);
    }
}

static void render_setup_keyboard(UIContext *ui, const AppState *app) {
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Top light sky input bar */
    set_col(ui->r, 236, 245, 252, 255);
    SDL_Rect top_bg = {0, 0, LOGICAL_W, 186};
    SDL_RenderFillRect(ui->r, &top_bg);

    /* Center keyboard bed */
    set_col(ui->r, 214, 224, 236, 255);
    SDL_Rect mid_bg = {0, 186, LOGICAL_W, 398};
    SDL_RenderFillRect(ui->r, &mid_bg);

    /* Bottom navigation bar */
    set_col(ui->r, 226, 234, 244, 255);
    SDL_Rect bot_bg = {0, 584, LOGICAL_W, 136};
    SDL_RenderFillRect(ui->r, &bot_bg);
    set_col(ui->r, 150, 198, 235, 255);
    SDL_Rect sep = {0, 584, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &sep);

    /* Crisp cyan-bordered rounded-rectangle text box */
    SDL_Texture *in_box = ui->assets.settings_pill_idle ? ui->assets.settings_pill_idle : ui->assets.pill_white;
    draw_tex_or_rect(ui->r, in_box, 180, 46, 920, 88, 255, 255, 255, 255);
    if (app->console_name[0]) {
        char shown[40];
        snprintf(shown, sizeof(shown), "%s_", app->console_name);
        draw_text_centered_xy(ui, ui->font_xl, shown, 640, 90, (SDL_Color){42, 56, 76, 255});
    } else {
        draw_text_centered_xy(ui, ui->font_lg, "Enter a nickname for your Wii.", 640, 90,
                              (SDL_Color){142, 168, 194, 255});
    }

    static const char *row0 = "1234567890";
    static const char *row1 = "qwertyuiop";
    static const char *row2 = "asdfghjkl-";
    static const char *row3 = "zxcvbnm,.!";
    bool upper = (app->setup_kb_shift || app->setup_kb_caps);

    for (int c = 0; c < 10; c++) {
        int kx = 118 + c * 86, ky = 206;
        bool h = point_in_rect(px, py, kx, ky, 78, 64);
        draw_kb_tex_hover(ui->r, ui->assets.kb_key_idle, kx, ky, 78, 64, h ? 210 : 244, h ? 236 : 248, 255, 255, h);
        char s[2] = {row0[c], '\0'};
        draw_text_centered_xy(ui, ui->font_md, s, kx + 39, ky + 32, (SDL_Color){48, 60, 78, 255});
    }
    /* Backspace */
    bool h_bksp = point_in_rect(px, py, 980, 206, 174, 64);
    draw_kb_tex_hover(ui->r, ui->assets.kb_key_wide, 980, 206, 174, 64, h_bksp ? 210 : 236, 232, 248, 255, h_bksp);
    if (ui->assets.kb_icon_bksp) draw_tex_centered(ui->r, ui->assets.kb_icon_bksp, 1067, 238, 48, 28);
    else draw_text_centered_xy(ui, ui->font_sm, "Bksp", 1067, 238, (SDL_Color){48, 60, 78, 255});

    for (int c = 0; c < 10; c++) {
        int kx = 140 + c * 86, ky = 280;
        bool h = point_in_rect(px, py, kx, ky, 78, 64);
        draw_kb_tex_hover(ui->r, ui->assets.kb_key_idle, kx, ky, 78, 64, h ? 210 : 244, h ? 236 : 248, 255, 255, h);
        char ch = row1[c];
        if (upper && ch >= 'a' && ch <= 'z') ch -= 32;
        char s[2] = {ch, '\0'};
        draw_text_centered_xy(ui, ui->font_md, s, kx + 39, ky + 32, (SDL_Color){48, 60, 78, 255});
    }
    bool h_ent = point_in_rect(px, py, 1004, 280, 150, 64);
    draw_kb_tex_hover(ui->r, ui->assets.kb_key_wide, 1004, 280, 150, 64, h_ent ? 210 : 236, 232, 248, 255, h_ent);
    if (ui->assets.kb_icon_enter) draw_tex_centered(ui->r, ui->assets.kb_icon_enter, 1079, 312, 42, 34);
    else draw_text_centered_xy(ui, ui->font_sm, "Done", 1079, 312, (SDL_Color){48, 60, 78, 255});

    /* Caps + row2 */
    bool h_caps = point_in_rect(px, py, 118, 354, 114, 64);
    draw_kb_tex_hover(ui->r, ui->assets.kb_key_wide, 118, 354, 114, 64,
                      (app->setup_kb_caps || h_caps) ? 186 : 236, 224, 252, 255,
                      (app->setup_kb_caps || h_caps));
    draw_text_centered_xy(ui, ui->font_sm, "Caps", 175, 386, (SDL_Color){48, 60, 78, 255});
    for (int c = 0; c < 10; c++) {
        int kx = 242 + c * 86, ky = 354;
        bool h = point_in_rect(px, py, kx, ky, 78, 64);
        draw_kb_tex_hover(ui->r, ui->assets.kb_key_idle, kx, ky, 78, 64, h ? 210 : 244, h ? 236 : 248, 255, 255, h);
        char ch = row2[c];
        if (upper && ch >= 'a' && ch <= 'z') ch -= 32;
        char s[2] = {ch, '\0'};
        draw_text_centered_xy(ui, ui->font_md, s, kx + 39, ky + 32, (SDL_Color){48, 60, 78, 255});
    }

    /* Shift + row3 */
    bool h_sh = point_in_rect(px, py, 118, 428, 128, 64);
    draw_kb_tex_hover(ui->r, ui->assets.kb_key_wide, 118, 428, 128, 64,
                      (app->setup_kb_shift || h_sh) ? 186 : 236, 224, 252, 255,
                      (app->setup_kb_shift || h_sh));
    draw_text_centered_xy(ui, ui->font_sm, "Shift", 182, 460, (SDL_Color){48, 60, 78, 255});
    for (int c = 0; c < 10; c++) {
        int kx = 256 + c * 86, ky = 428;
        bool h = point_in_rect(px, py, kx, ky, 78, 64);
        draw_kb_tex_hover(ui->r, ui->assets.kb_key_idle, kx, ky, 78, 64, h ? 210 : 244, h ? 236 : 248, 255, 255, h);
        char ch = row3[c];
        if (upper && ch >= 'a' && ch <= 'z') ch -= 32;
        char s[2] = {ch, '\0'};
        draw_text_centered_xy(ui, ui->font_md, s, kx + 39, ky + 32, (SDL_Color){48, 60, 78, 255});
    }

    /* Space bar */
    bool h_sp = point_in_rect(px, py, 430, 502, 420, 62);
    draw_kb_tex_hover(ui->r, ui->assets.kb_key_wide, 430, 502, 420, 62, h_sp ? 210 : 244, h_sp ? 236 : 248, 255, 255, h_sp);
    draw_text_centered_xy(ui, ui->font_md, "Space", 640, 533, (SDL_Color){58, 72, 92, 255});

    /* Quit & OK */
    bool h_q = point_in_rect(px, py, 124, 610, 260, 74);
    bool h_ok = point_in_rect(px, py, 896, 610, 260, 74);
    draw_kb_tex_hover(ui->r, ui->assets.kb_btn_cyan, 124, 610, 260, 74, h_q ? 226 : 248, 248, 255, 255, h_q);
    draw_text_centered_xy(ui, ui->font_lg, "Quit", 254, 647, (SDL_Color){48, 60, 78, 255});
    draw_kb_tex_hover(ui->r, ui->assets.kb_btn_cyan, 896, 610, 260, 74, h_ok ? 226 : 248, 248, 255, 255, h_ok);
    draw_text_centered_xy(ui, ui->font_lg, "OK", 1026, 647, (SDL_Color){48, 60, 78, 255});
}

static void render_setup(UIContext *ui, const AppState *app) {
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    if (app->setup_step == 0) {
        if (ui->assets.setup_welcome_wiimote) {
            draw_tex(ui->r, ui->assets.setup_welcome_wiimote, 0, 0, LOGICAL_W, LOGICAL_H);
        } else {
            set_col(ui->r, 244, 246, 250, 255);
            SDL_RenderClear(ui->r);
            draw_text_centered_xy(ui, ui->font_lg, "Press (A) to continue.", 640, 360,
                                  (SDL_Color){60, 68, 80, 255});
        }
        return;
    }

    if (app->setup_step == 1) {
        if (ui->assets.setup_lang_intro) {
            draw_tex(ui->r, ui->assets.setup_lang_intro, 0, 0, LOGICAL_W, LOGICAL_H);
        } else {
            set_col(ui->r, 244, 246, 250, 255);
            SDL_RenderClear(ui->r);
            draw_text_centered_xy(ui, ui->font_lg, "Select the system language.", 640, 360,
                                  (SDL_Color){60, 68, 80, 255});
        }
        return;
    }

    if (app->setup_step == 7 && app->setup_kb_open) {
        render_setup_keyboard(ui, app);
        return;
    }

    static const char *tab_titles[11] = {
        "", "", "Language", "Sensor Bar Position", "Date", "Time",
        "Widescreen Settings", "Console Nickname", "Country",
        "Parental Controls", "Screen Burn-in Reduction"
    };
    int st = (app->setup_step >= 0 && app->setup_step <= 10) ? app->setup_step : 2;
    render_setup_chrome(ui, tab_titles[st]);

    if (app->setup_step == 2) {
        for (int i = 0; i < 4; i++) {
            int bx = 340, by = 132 + i * 100, bw = 600, bh = 82;
            bool hov = point_in_rect(px, py, bx, by, bw, bh);
            draw_settings_pill(ui, bx, by, bw, bh, k_setup_langs[i], hov);
            if ((app->language_idx % 4) == i) {
                draw_orange_selection_brackets(ui->r, bx, by, bw, bh);
            }
        }
        draw_back_pill(ui, 826, 587, 335, 101, "Confirm", point_in_rect(px, py, 826, 587, 335, 101));
    } else if (app->setup_step == 3) {
        const char *opts[2] = {"Above TV", "Below TV"};
        for (int i = 0; i < 2; i++) {
            int bx = 340, by = 210 + i * 126, bw = 600, bh = 96;
            bool hov = point_in_rect(px, py, bx, by, bw, bh);
            draw_settings_pill(ui, bx, by, bw, bh, opts[i], hov);
            bool sel = (i == 0 && app->sensor_bar_above) || (i == 1 && !app->sensor_bar_above);
            if (sel) draw_orange_selection_brackets(ui->r, bx, by, bw, bh);
        }
        draw_back_pill(ui, 119, 587, 335, 101, "Back", point_in_rect(px, py, 119, 587, 335, 101));
        draw_back_pill(ui, 826, 587, 335, 101, "Confirm", point_in_rect(px, py, 826, 587, 335, 101));
    } else if (app->setup_step == 4) {
        static const int cx[3] = {420, 620, 840};
        char vals[3][16];
        snprintf(vals[0], sizeof(vals[0]), "%02d", app->setup_month);
        snprintf(vals[1], sizeof(vals[1]), "%02d", app->setup_day);
        snprintf(vals[2], sizeof(vals[2]), "%04d", app->setup_year);
        for (int f = 0; f < 3; f++) {
            bool hu = point_in_rect(px, py, cx[f] - 48, 200, 96, 56);
            bool hd = point_in_rect(px, py, cx[f] - 48, 382, 96, 56);
            SDL_Texture *tu = (hu && ui->assets.setup_arrow_up_hover)
                ? ui->assets.setup_arrow_up_hover : ui->assets.setup_arrow_up;
            SDL_Texture *td = (hd && ui->assets.setup_arrow_down_hover)
                ? ui->assets.setup_arrow_down_hover : ui->assets.setup_arrow_down;
            if (tu) draw_tex_centered(ui->r, tu, cx[f], 228, 96, 56);
            if (td) draw_tex_centered(ui->r, td, cx[f], 410, 96, 56);
            draw_text_centered_xy(ui, ui->font_home_hdr ? ui->font_home_hdr : ui->font_xl,
                                  vals[f], cx[f], 318, (SDL_Color){244, 248, 255, 255});
        }
        draw_text_centered_xy(ui, ui->font_home_hdr ? ui->font_home_hdr : ui->font_xl,
                              "/", 520, 318, (SDL_Color){196, 204, 218, 255});
        draw_text_centered_xy(ui, ui->font_home_hdr ? ui->font_home_hdr : ui->font_xl,
                              "/", 720, 318, (SDL_Color){196, 204, 218, 255});
        draw_back_pill(ui, 119, 587, 335, 101, "Back", point_in_rect(px, py, 119, 587, 335, 101));
        draw_back_pill(ui, 826, 587, 335, 101, "Confirm", point_in_rect(px, py, 826, 587, 335, 101));
    } else if (app->setup_step == 5) {
        static const int cx[2] = {520, 760};
        char vals[2][16];
        snprintf(vals[0], sizeof(vals[0]), "%02d", app->setup_hour);
        snprintf(vals[1], sizeof(vals[1]), "%02d", app->setup_minute);
        for (int f = 0; f < 2; f++) {
            bool hu = point_in_rect(px, py, cx[f] - 48, 200, 96, 56);
            bool hd = point_in_rect(px, py, cx[f] - 48, 382, 96, 56);
            SDL_Texture *tu = (hu && ui->assets.setup_arrow_up_hover)
                ? ui->assets.setup_arrow_up_hover : ui->assets.setup_arrow_up;
            SDL_Texture *td = (hd && ui->assets.setup_arrow_down_hover)
                ? ui->assets.setup_arrow_down_hover : ui->assets.setup_arrow_down;
            if (tu) draw_tex_centered(ui->r, tu, cx[f], 228, 96, 56);
            if (td) draw_tex_centered(ui->r, td, cx[f], 410, 96, 56);
            draw_text_centered_xy(ui, ui->font_home_hdr ? ui->font_home_hdr : ui->font_xl,
                                  vals[f], cx[f], 318, (SDL_Color){244, 248, 255, 255});
        }
        draw_text_centered_xy(ui, ui->font_home_hdr ? ui->font_home_hdr : ui->font_xl,
                              ":", 640, 316, (SDL_Color){196, 204, 218, 255});
        draw_back_pill(ui, 119, 587, 335, 101, "Back", point_in_rect(px, py, 119, 587, 335, 101));
        draw_back_pill(ui, 826, 587, 335, 101, "Confirm", point_in_rect(px, py, 826, 587, 335, 101));
    } else if (app->setup_step == 6) {
        int bx[2] = {216, 680};
        const char *lbl[2] = {"Standard (4:3)", "Widescreen (16:9)"};
        for (int i = 0; i < 2; i++) {
            bool hov = point_in_rect(px, py, bx[i], 204, 384, 232);
            draw_settings_pill(ui, bx[i], 204, 384, 232, lbl[i], hov);
            bool sel = (i == 0 && !app->widescreen_16_9) || (i == 1 && app->widescreen_16_9);
            if (sel) draw_orange_selection_brackets(ui->r, bx[i], 204, 384, 232);
        }
        draw_back_pill(ui, 119, 587, 335, 101, "Back", point_in_rect(px, py, 119, 587, 335, 101));
        draw_back_pill(ui, 826, 587, 335, 101, "Confirm", point_in_rect(px, py, 826, 587, 335, 101));

        if (app->setup_widescreen_modal) {
            set_col(ui->r, 0, 0, 0, 185);
            SDL_Rect veil = {0, 0, LOGICAL_W, LOGICAL_H};
            SDL_RenderFillRect(ui->r, &veil);
            if (ui->assets.wii_dialog_box) {
                draw_tex(ui->r, ui->assets.wii_dialog_box, 200, 140, 880, 440);
            }
            draw_text(ui, ui->font_md,
                      "Be sure to set your TV to display in\n"
                      "widescreen format when choosing the\n"
                      "Widescreen (16:9) setting on your Wii.",
                      640, 232, (SDL_Color){56, 66, 80, 255}, 1, 760);
            draw_back_pill(ui, 472, 446, 335, 101, "OK", point_in_rect(px, py, 472, 446, 335, 101));
        }
    } else if (app->setup_step == 7) {
        draw_text_centered_xy(ui, ui->font_md, "Select box below to edit Wii Console Nickname:",
                              640, 224, (SDL_Color){220, 226, 236, 255});
        bool h_box = point_in_rect(px, py, 340, 288, 600, 84);
        draw_settings_pill(ui, 340, 288, 600, 84, app->console_name[0] ? app->console_name : "Wii", h_box);
        draw_back_pill(ui, 119, 587, 335, 101, "Back", point_in_rect(px, py, 119, 587, 335, 101));
        draw_back_pill(ui, 826, 587, 335, 101, "Confirm", point_in_rect(px, py, 826, 587, 335, 101));
    } else if (app->setup_step == 8) {
        draw_text_centered_xy(ui, ui->font_md, "Select your country of residence.", 640, 124,
                              (SDL_Color){226, 232, 242, 255});
        for (int i = 0; i < 5; i++) {
            int ci = app->country_scroll + i;
            if (ci >= 12) break;
            int bx = 340, by = 156 + i * 78, bw = 600, bh = 66;
            bool hov = point_in_rect(px, py, bx, by, bw, bh);
            draw_settings_pill(ui, bx, by, bw, bh, k_setup_countries[ci], hov);
            if (app->country_idx == ci) {
                draw_orange_selection_brackets(ui->r, bx, by, bw, bh);
            }
        }
        if (ui->assets.setup_arrow_up) {
            bool hu = point_in_rect(px, py, 980, 180, 92, 44);
            draw_tex_centered(ui->r, ui->assets.setup_arrow_up, 1026, 202, hu ? 98 : 92, hu ? 48 : 44);
        }
        if (ui->assets.setup_arrow_down) {
            bool hd = point_in_rect(px, py, 980, 440, 92, 44);
            draw_tex_centered(ui->r, ui->assets.setup_arrow_down, 1026, 462, hd ? 98 : 92, hd ? 48 : 44);
        }
        draw_back_pill(ui, 119, 587, 335, 101, "Back", point_in_rect(px, py, 119, 587, 335, 101));
        draw_back_pill(ui, 826, 587, 335, 101, "OK", point_in_rect(px, py, 826, 587, 335, 101));
    } else if (app->setup_step == 9) {
        draw_text_centered_xy(ui, ui->font_xl, "Use Parental Controls?", 640, 326,
                              (SDL_Color){244, 248, 255, 255});
        draw_back_pill(ui, 268, 587, 335, 101, "Yes", point_in_rect(px, py, 268, 587, 335, 101));
        draw_back_pill(ui, 679, 587, 335, 101, "No", point_in_rect(px, py, 679, 587, 335, 101));
    } else {
        draw_text(ui, ui->font_lg,
                  "Your Wii console has a screen burn-in\n"
                  "reduction feature. To use it,\n"
                  "activate it in Wii Settings.",
                  640, 260, (SDL_Color){236, 242, 250, 255}, 1, 900);
        draw_back_pill(ui, 472, 587, 335, 101, "OK", point_in_rect(px, py, 472, 587, 335, 101));
    }
}

static void render_settings_page(UIContext *ui, const AppState *app, int page, int offset_x) {
    static const char *labels[8] = {
        "System & CafeOS IPC", "Internet / Wi-Fi",
        "Screen & Sound", "Wiimote & Bluetooth",
        "Initial Setup Wizard", "Console Power",
        "Data Management", "About CafeOS"
    };
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    int base = (page & 1) * 4;
    for (int i = 0; i < 4; i++) {
        int bx = 332 + offset_x;
        int by = 120 + i * 110;
        int bw = 616;
        int bh = 92;
        bool hov = (offset_x == 0) && point_in_rect(px, py, 332, by, bw, bh);
        draw_settings_pill(ui, bx, by, bw, bh, labels[base + i], hov);
    }
}

static void render_settings(UIContext *ui, const AppState *app) {
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* 1-to-1 Wii System Settings 1/2 */
    if (app->settings_tab < 0) {
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Wii System Settings %d", app->settings_page + 1);
        render_dark_tab_chrome(ui, app, hdr, NULL);

        if (app->settings_page == 0) {
            draw_text(ui, ui->font_sm, "Ver. 4.3E", 1188, 64, (SDL_Color){168, 172, 178, 255}, 2, 0);
        }

        /* Slide settings rows cleanly inside scanlined viewport */
        SDL_Rect content_clip = {296, 102, 688, 464};
        SDL_RenderSetClipRect(ui->r, &content_clip);
        int cur_off = (int)lroundf(app->settings_slide_x);
        if (cur_off != 0) {
            int prev_off = cur_off > 0 ? cur_off - LOGICAL_W : cur_off + LOGICAL_W;
            render_settings_page(ui, app, app->prev_settings_page, prev_off);
        }
        render_settings_page(ui, app, app->settings_page, cur_off);
        SDL_RenderSetClipRect(ui->r, NULL);

        if (app->settings_page > 0) {
            bool hl = point_in_circle(px, py, 240, 328, 44);
            if (hl && ui->assets.btn_minus_bubble) {
                draw_tex_centered(ui->r, ui->assets.btn_minus_bubble, 240, 328, 72, 72);
            }
            if (ui->assets.arrow_left) {
                draw_tex_centered(ui->r, ui->assets.arrow_left, 240, 328, hl ? 44 : 38, hl ? 80 : 70);
            }
        }
        if (app->settings_page < 1) {
            bool hr = point_in_circle(px, py, 1040, 328, 44);
            if (hr && ui->assets.btn_plus_bubble) {
                draw_tex_centered(ui->r, ui->assets.btn_plus_bubble, 1040, 328, 72, 72);
            }
            if (ui->assets.arrow_right) {
                draw_tex_centered(ui->r, ui->assets.arrow_right, 1040, 328, hr ? 44 : 38, hr ? 80 : 70);
            }
        }

        /* Compact [1] [2] page indicators flush beneath the white divider at y=569 */
        for (int p = 0; p < 2; p++) {
            int pbx = (p == 0) ? 876 : 914;
            int pby = 569;
            bool act = (app->settings_page == p);
            set_col(ui->r, act ? 242 : 96, act ? 245 : 100, act ? 250 : 108, 255);
            SDL_Rect box = {pbx, pby, 32, 28};
            SDL_RenderFillRect(ui->r, &box);
            set_col(ui->r, 255, 255, 255, act ? 255 : 150);
            SDL_RenderDrawRect(ui->r, &box);
            char num[4];
            snprintf(num, sizeof(num), "%d", p + 1);
            draw_text_centered_xy(ui, ui->font_sm, num, pbx + 16, pby + 14,
                                  act ? (SDL_Color){36, 40, 48, 255} : (SDL_Color){20, 22, 26, 255});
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
            {
                static const char *up_labels[3] = {
                    "CafeScale: OFF (Max FPS)",
                    "CafeScale: CAS Sharp",
                    "CafeScale: Ultra (AA+CAS)"
                };
                int um = (app->upscaler_mode >= 0 && app->upscaler_mode <= 2) ? app->upscaler_mode : 1;
                draw_pill_button(ui, 480, 372, 460, 56, up_labels[um],
                                 point_in_rect(px, py, 480, 372, 460, 56), um > 0);
            }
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

static SDL_Texture *shop_item_banner(const UIAssets *a, int id) {
    switch (id) {
        case 0: return a->banner_forecast;
        case 1: return a->banner_news;
        case 2: return a->banner_votes;
        case 3: return a->banner_internet;
        case 4: return a->banner_checkmii;
        case 5: return a->banner_hbc;
        default: return a->banner_shop;
    }
}

static void render_shop(UIContext *ui, const AppState *app, uint32_t ticks) {
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Bright pure white & aqua-cyan Wii Shop Channel backdrop */
    set_col(ui->r, 248, 252, 255, 255);
    SDL_RenderClear(ui->r);

    if (ui->assets.shop_bg_cards) {
        SDL_SetTextureAlphaMod(ui->assets.shop_bg_cards, 70);
        draw_tex(ui->r, ui->assets.shop_bg_cards, 0, 90, LOGICAL_W, 498);
        SDL_SetTextureAlphaMod(ui->assets.shop_bg_cards, 255);
    }

    set_col(ui->r, 0, 174, 239, 255);
    SDL_Rect top_rim = {0, 86, LOGICAL_W, 4};
    SDL_RenderFillRect(ui->r, &top_rim);
    SDL_Rect bot_rim = {0, 588, LOGICAL_W, 4};
    SDL_RenderFillRect(ui->r, &bot_rim);

    set_col(ui->r, 232, 244, 252, 255);
    SDL_Rect top_bg = {0, 0, LOGICAL_W, 86};
    SDL_RenderFillRect(ui->r, &top_bg);
    SDL_Rect bot_bg = {0, 592, LOGICAL_W, 128};
    SDL_RenderFillRect(ui->r, &bot_bg);

    if (ui->assets.shop_logo) {
        draw_tex(ui->r, ui->assets.shop_logo, 48, 6, 300, 75);
    } else {
        draw_text(ui, ui->font_xl, "Wii Shop Channel", 64, 24, (SDL_Color){0, 166, 235, 255}, 0, 0);
    }

    /* Wii Points pill on top-right */
    char pts_buf[48];
    snprintf(pts_buf, sizeof(pts_buf), "%d Wii Points", app->wii_points);
    draw_tex_or_rect(ui->r, ui->assets.pill_shop_idle ? ui->assets.pill_shop_idle : ui->assets.pill_white,
                     920, 16, 300, 56, 255, 255, 255, 255);
    draw_text_centered_xy(ui, ui->font_md, pts_buf, 1070, 44, (SDL_Color){0, 152, 218, 255});

    if (app->shop_view == 0) {
        /* Authentic Splash Screen */
        double t = (double)ticks * 0.001;
        int by = 228 + (int)lround(sin(t * 2.2) * 8.0);
        if (ui->assets.shop_bag_hero) {
            draw_tex_centered(ui->r, ui->assets.shop_bag_hero, 640, by, 188, 188);
        }
        draw_text_centered_xy(ui, ui->font_xl, "Welcome to the Wii Shop Channel", 640, 356,
                              (SDL_Color){0, 164, 234, 255});
        draw_text_centered_xy(ui, ui->font_sm,
                              "Download classic Wii Channels, homebrew tools, and check your WiiConnect24 services.",
                              640, 404, (SDL_Color){92, 112, 134, 255});

        draw_shop_pill(ui, 340, 452, 600, 90, "Start Shopping",
                       point_in_rect(px, py, 340, 452, 600, 90));
        draw_shop_pill(ui, 124, 610, 300, 82, "Wii Menu",
                       point_in_rect(px, py, 124, 610, 300, 82));
        draw_shop_pill(ui, 856, 610, 300, 82, "Account Activity",
                       point_in_rect(px, py, 856, 610, 300, 82));
        return;
    }

    /* Footer navigation */
    draw_shop_pill(ui, 124, 610, 260, 82, (app->shop_view == 1) ? "Wii Menu" : "Back",
                   point_in_rect(px, py, 124, 610, 260, 82));
    draw_shop_pill(ui, 900, 610, 260, 82, "Shopping Guide",
                   point_in_rect(px, py, 900, 610, 260, 82));

    if (app->shop_view == 1) {
        static const char *tiles[4] = {
            "Wii Channels", "WiiWare & Homebrew", "Add Wii Points", "Titles You've Downloaded"
        };
        static const char *subs[4] = {
            "Forecast, News, Everybody Votes, Internet, Check Mii Out",
            "Homebrew Channel & Utility Apps",
            "Redeem Free CafeOS Points Cards",
            "Manage Installed Shop Channels"
        };
        for (int i = 0; i < 4; i++) {
            int col = i % 2, row = i / 2;
            int bx = 136 + col * 524;
            int by = 148 + row * 184;
            bool hov = point_in_rect(px, py, bx, by, 484, 148);
            draw_shop_pill(ui, bx, by, 484, 148, "", hov);
            draw_text_centered_xy(ui, ui->font_lg, tiles[i], bx + 242, by + 56,
                                  (SDL_Color){0, 152, 224, 255});
            draw_text(ui, ui->font_xs, subs[i], bx + 242, by + 102,
                      (SDL_Color){86, 102, 124, 255}, 1, 430);
        }
        return;
    }

    if (app->shop_view == 2 || app->shop_view == 3 || app->shop_view == 6) {
        const char *hdr = (app->shop_view == 2) ? "Wii Channels Catalog"
                        : (app->shop_view == 3) ? "WiiWare & Homebrew Catalog"
                                                : "Titles You've Downloaded & Account";
        draw_text_centered_xy(ui, ui->font_md, hdr, 640, 114, (SDL_Color){42, 92, 138, 255});

        for (int i = 0; i < 6; i++) {
            int col = i % 3, row = i / 3;
            int cx = 86 + col * 384;
            int cy = 144 + row * 212;
            int cw = 340, ch = 186;
            bool installed = (app->shop_installed_mask & (1u << i)) != 0;
            bool hov = point_in_rect(px, py, cx, cy, cw, ch);
            int dw = hov ? cw + 6 : cw;
            int dh = hov ? ch + 4 : ch;
            int ccx = cx + cw / 2;
            int ccy = cy + ch / 2;
            SDL_Texture *card_bg = ui->assets.panel_card ? ui->assets.panel_card : ui->assets.pill_shop_idle;
            draw_tex_or_rect(ui->r, card_bg, ccx - dw / 2, ccy - dh / 2, dw, dh, 248, 252, 255, 255);
            if (hov && card_bg) {
                draw_tex_add_centered(ui->r, card_bg, ccx, ccy, dw + 2, dh + 2, 35);
            }
            SDL_Texture *bn = shop_item_banner(&ui->assets, i);
            if (bn) draw_tex(ui->r, bn, cx + 18, cy + 16, 304, 110);
            draw_text_single_line_fit(ui, ui->font_sm, ui->font_xs, state_shop_title(i),
                                      cx + cw / 2, cy + 144, (SDL_Color){40, 62, 88, 255}, 1, 310);
            char badge[32];
            int price = state_shop_price(i);
            if (installed) snprintf(badge, sizeof(badge), "Installed (Open)");
            else if (price == 0) snprintf(badge, sizeof(badge), "0 Wii Points (FREE)");
            else snprintf(badge, sizeof(badge), "%d Wii Points", price);
            draw_text_centered_xy(ui, ui->font_xs, badge, cx + cw / 2, cy + 168,
                                  installed ? (SDL_Color){24, 154, 88, 255}
                                            : (SDL_Color){0, 152, 224, 255});
        }
        return;
    }

    if (app->shop_view == 4) {
        int id = (app->shop_selected_item >= 0 && app->shop_selected_item < 6) ? app->shop_selected_item : 0;
        bool installed = (app->shop_installed_mask & (1u << id)) != 0;
        int price = state_shop_price(id);
        SDL_Texture *bn = shop_item_banner(&ui->assets, id);
        if (bn) draw_tex(ui->r, bn, 120, 134, 460, 236);
        draw_text(ui, ui->font_xl, state_shop_title(id), 620, 156, (SDL_Color){28, 72, 124, 255}, 0, 560);
        draw_text(ui, ui->font_md, state_shop_desc(id), 620, 214, (SDL_Color){72, 90, 114, 255}, 0, 560);

        char cost[64];
        snprintf(cost, sizeof(cost), installed ? "Status: Installed on Wii Menu" : "Cost: %d Wii Points", price);
        draw_text(ui, ui->font_md, cost, 620, 318, (SDL_Color){0, 158, 226, 255}, 0, 0);

        if (app->shop_downloading_id == id) {
            draw_text_centered_xy(ui, ui->font_md, "Downloading & Installing Channel to Wii Menu...",
                                  640, 434, (SDL_Color){0, 154, 224, 255});
            set_col(ui->r, 214, 228, 242, 255);
            SDL_Rect bar_bg = {320, 468, 640, 34};
            SDL_RenderFillRect(ui->r, &bar_bg);
            set_col(ui->r, 0, 174, 239, 255);
            SDL_Rect bar_fg = {320, 468, (int)(640.0f * fminf(1.0f, app->shop_download_anim)), 34};
            SDL_RenderFillRect(ui->r, &bar_fg);
        } else {
            const char *btn = installed ? "Launch Channel" : (price == 0 ? "Download (Free)" : "Download Now");
            draw_shop_pill(ui, 380, 432, 520, 92, btn,
                           point_in_rect(px, py, 380, 432, 520, 92));
        }
        return;
    }

    if (app->shop_view == 5) {
        draw_text_centered_xy(ui, ui->font_lg, "Redeem Wii Points Card", 640, 160,
                              (SDL_Color){32, 74, 122, 255});
        draw_shop_pill(ui, 220, 240, 390, 160, "+1,000 Wii Points",
                       point_in_rect(px, py, 220, 240, 390, 160));
        draw_shop_pill(ui, 670, 240, 390, 160, "+3,000 Wii Points",
                       point_in_rect(px, py, 670, 240, 390, 160));
    }
}

static void render_shop_app(UIContext *ui, const AppState *app, uint32_t ticks) {
    int id = (app->shop_app_id >= 0 && app->shop_app_id < 6) ? app->shop_app_id : 0;
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    render_dark_tab_chrome(ui, app, state_shop_title(id), "WiiConnect24");

    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 88, 122, 1104, 424);
    }

    if (id == 0) {
        /* Forecast Channel */
        draw_text(ui, ui->font_xl, "Global Forecast — Clear Sky  21°C / 70°F", 136, 166,
                  (SDL_Color){24, 98, 178, 255}, 0, 980);
        draw_text(ui, ui->font_md,
                  "Today: Sunny, Light Breeze 9 km/h\nTomorrow: Clear Skies, High 23°C / Low 14°C\nUV Index: Moderate  |  Humidity: 48%",
                  136, 248, (SDL_Color){56, 74, 98, 255}, 0, 980);
        draw_text(ui, ui->font_sm, "Region: Istanbul / Europe (CafeOS WiiConnect24 Feed)", 136, 466,
                  (SDL_Color){92, 114, 140, 255}, 0, 0);
    } else if (id == 1) {
        /* News Channel */
        draw_text(ui, ui->font_xl, "Wii News Channel — Top Headlines", 136, 160,
                  (SDL_Color){20, 108, 42, 255}, 0, 980);
        draw_text(ui, ui->font_md,
                  "1. CafeOS Vulkan Venus delivers smooth 60 FPS Wii gameplay\n"
                  "2. DualShock 4 Bluetooth & keyboard WASD controls now live\n"
                  "3. Wii Shop Channel reopens with Classic Channels & Homebrew",
                  136, 236, (SDL_Color){48, 66, 86, 255}, 0, 980);
    } else if (id == 2) {
        /* Everybody Votes Channel */
        draw_text(ui, ui->font_xl, "Everybody Votes — Question of the Day", 136, 160,
                  (SDL_Color){24, 124, 98, 255}, 0, 980);
        draw_text(ui, ui->font_lg, "Favorite Mario Kart Wii Vehicle?", 136, 234,
                  (SDL_Color){46, 60, 82, 255}, 0, 0);
        bool h0 = point_in_rect(px, py, 160, 312, 420, 96);
        bool h1 = point_in_rect(px, py, 700, 312, 420, 96);
        draw_settings_pill(ui, 160, 312, 420, 96, app->vote_choice[0] == 0 ? "Mach Bike (Voted!)" : "Mach Bike", h0);
        draw_settings_pill(ui, 700, 312, 420, 96, app->vote_choice[0] == 1 ? "Flame Runner (Voted!)" : "Flame Runner", h1);
        if (app->vote_choice[0] >= 0) {
            draw_text_centered_xy(ui, ui->font_md, "Worldwide Result: Mach Bike 48%  |  Flame Runner 52%",
                                  640, 458, (SDL_Color){24, 124, 98, 255});
        }
    } else if (id == 3) {
        /* Internet Channel */
        char netinfo[320];
        snprintf(netinfo, sizeof(netinfo),
                 "Wii Opera Browser Ready\n\nNetwork Status: %s\nGuest IP: %s\nHost Pad Bridge: %s (10.0.2.2:4446)",
                 app->sys.wifi_status, app->sys.ip_str,
                 app->pad_connected ? "DualShock Connected" : "Standby");
        draw_text(ui, ui->font_lg, "Internet Channel — Network Diagnostics", 136, 162,
                  (SDL_Color){24, 102, 174, 255}, 0, 980);
        draw_text(ui, ui->font_md, netinfo, 136, 238, (SDL_Color){48, 66, 92, 255}, 0, 980);
    } else if (id == 4) {
        /* Check Mii Out Channel */
        draw_text(ui, ui->font_xl, "Check Mii Out — Local Plaza Contest", 136, 160,
                  (SDL_Color){36, 118, 134, 255}, 0, 980);
        for (int i = 0; i < app->profile_count && i < 4; i++) {
            int mx = 220 + i * 260;
            if (ui->assets.mii_faces[i % 3]) {
                draw_tex_centered(ui->r, ui->assets.mii_faces[i % 3], mx, 310, 120, 140);
            }
            draw_text_centered_xy(ui, ui->font_md, app->profiles[i].name, mx, 418,
                                  (SDL_Color){48, 64, 86, 255});
        }
    } else {
        /* Homebrew Channel */
        draw_text(ui, ui->font_xl, "The Homebrew Channel — Open Game Library", 136, 162,
                  (SDL_Color){18, 108, 174, 255}, 0, 980);
        draw_text(ui, ui->font_md,
                  "Supports .dol & .elf Wii homebrew apps in /media/games.\n"
                  "Click below to browse installed homebrew and titles.",
                  136, 240, (SDL_Color){56, 72, 96, 255}, 0, 980);
        draw_settings_pill(ui, 380, 376, 520, 90, "Browse Homebrew & Titles",
                           point_in_rect(px, py, 380, 376, 520, 90));
    }
    (void)ticks;
}

static void render_error_display(UIContext *ui, const AppState *app);

static void render_screen_content(UIContext *ui, const AppState *app, ScreenId scr, uint32_t ticks) {
    switch (scr) {
        case SCREEN_HEALTH:          render_health(ui, app, ticks); break;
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
        case SCREEN_SHOP:            render_shop(ui, app, ticks); break;
        case SCREEN_SHOP_APP:        render_shop_app(ui, app, ticks); break;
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

    /* Top black band + blue hover tint (th_HomeBtn_d_hmMenu_bar_in) + white HOME Menu title + [House] Close pill */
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
    if (app->home_bar_top_hover > 0.01f) {
        Uint8 ba = (Uint8)(app->home_bar_top_hover * 110.0f * e);
        set_col(ui->r, 0, 42, 118, ba);
        SDL_Rect top_tint = {0, top_y, LOGICAL_W, 106};
        SDL_RenderFillRect(ui->r, &top_tint);
    }

    draw_text(ui, ui->font_home_hdr ? ui->font_home_hdr : ui->font_xl,
              "HOME Menu", 46, top_y + 30, (SDL_Color){255, 255, 255, overlay_a}, 0, 0);

    bool h_close = (app->hover_id == 400) || point_in_rect(px, py, HOME_CLOSE_X, HOME_CLOSE_Y, HOME_CLOSE_W, HOME_CLOSE_H);
    SDL_Texture *close_tex = (h_close && ui->assets.home_btn_close_hover)
        ? ui->assets.home_btn_close_hover : ui->assets.home_btn_close;
    float cs = app->home_btn_scale[0];
    int cw = (int)lroundf((float)HOME_CLOSE_W * cs);
    int ch = (int)lroundf((float)HOME_CLOSE_H * cs);
    int ccx = HOME_CLOSE_X + HOME_CLOSE_W / 2;
    int ccy = top_y + HOME_CLOSE_Y + HOME_CLOSE_H / 2;
    if (close_tex) {
        SDL_SetTextureAlphaMod(close_tex, overlay_a);
        draw_tex_centered(ui->r, close_tex, ccx, ccy, cw, ch);
        SDL_SetTextureAlphaMod(close_tex, 255);
    } else {
        draw_pill_button(ui, HOME_CLOSE_X, top_y + HOME_CLOSE_Y, HOME_CLOSE_W, HOME_CLOSE_H, "Close", h_close, false);
    }
    draw_text_centered_xy(ui, ui->font_pill ? ui->font_pill : ui->font_md, "Close", ccx + 22, ccy - 1,
                          (SDL_Color){60, 68, 82, overlay_a});

    /* Center 3 authentic puffy glossy white/ice-blue Wii HOME capsules (5f 1.00->1.07x hover) */
    struct { int x, y; const char *label; } caps[3] = {
        {HOME_MENU_X,  HOME_MENU_Y,  "Wii Menu"},
        {HOME_RESET_X, HOME_RESET_Y, "Reset"},
        {HOME_GUIDE_X, HOME_GUIDE_Y, "Operations Guide"},
    };
    for (int i = 0; i < 3; i++) {
        bool h = (app->hover_id == 401 + i) || point_in_rect(px, py, caps[i].x, caps[i].y, HOME_BTN_W, HOME_BTN_H);
        float bs = app->home_btn_scale[1 + i];
        int bw = (int)lroundf((float)HOME_BTN_W * bs);
        int bh = (int)lroundf((float)HOME_BTN_H * bs);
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
        draw_text_centered_xy(ui, ui->font_home_btn ? ui->font_home_btn : ui->font_lg, caps[i].label,
                              cx, cy - 2, (SDL_Color){45, 60, 86, overlay_a});
    }

    /* Bottom black band + th_HomeBtn_d_optn_bar_in cyan glow + Wiimote lift + P1|P2|P3|P4 pill */
    int bot_off = (int)lroundf((1.0f - e) * 168.0f);
    int bot_y = 574 + bot_off;
    if (ui->assets.home_footer) {
        SDL_SetTextureAlphaMod(ui->assets.home_footer, overlay_a);
        draw_tex(ui->r, ui->assets.home_footer, 0, bot_y, LOGICAL_W, 720 - 574);
        SDL_SetTextureAlphaMod(ui->assets.home_footer, 255);
    } else {
        set_col(ui->r, 0, 0, 0, (Uint8)(e * 242.0f));
        SDL_Rect bot_band = {0, bot_y, LOGICAL_W, 720 - 574};
        SDL_RenderFillRect(ui->r, &bot_band);
        set_col(ui->r, 178, 186, 198, overlay_a);
        SDL_Rect bot_line = {0, bot_y, LOGICAL_W, 2};
        SDL_RenderFillRect(ui->r, &bot_line);
    }
    if (app->home_bar_bot_hover > 0.01f) {
        Uint8 ga = (Uint8)(app->home_bar_bot_hover * 88.0f * e);
        set_col(ui->r, 52, 190, 237, ga);
        SDL_Rect bot_glow = {0, bot_y + 2, LOGICAL_W, 720 - 576};
        SDL_RenderFillRect(ui->r, &bot_glow);
    }

    /* Rounded P1 | P2 | P3 | P4 battery strip sitting on divider line */
    int bar_x = 370, bar_y = bot_y - 23, bar_w = 670, bar_h = 46;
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
        Uint8 pa = (p == 0) ? overlay_a : (Uint8)(overlay_a * 0.38f);
        if (p > 0 && !ui->assets.home_pbar_bg) {
            set_col(ui->r, 152, 160, 174, overlay_a);
            SDL_Rect div_l = {sx, bar_y + 4, 2, bar_h - 8};
            SDL_RenderFillRect(ui->r, &div_l);
        }
        if (ptex[p]) {
            SDL_SetTextureAlphaMod(ptex[p], pa);
            draw_tex(ui->r, ptex[p], sx + 16, bar_y + 10, 50, 26);
            SDL_SetTextureAlphaMod(ptex[p], 255);
        } else {
            char pl[8];
            snprintf(pl, sizeof(pl), "P%d", p + 1);
            draw_text(ui, ui->font_md, pl, sx + 20, bar_y + 9,
                      p == 0 ? (SDL_Color){245, 248, 255, overlay_a}
                             : (SDL_Color){114, 120, 132, overlay_a},
                      0, 0);
        }

        int bx = sx + 74, by = bar_y + 10;
        if (ui->assets.home_bat_outline) {
            SDL_SetTextureAlphaMod(ui->assets.home_bat_outline, pa);
            draw_tex(ui->r, ui->assets.home_bat_outline, bx, by, 54, 26);
            SDL_SetTextureAlphaMod(ui->assets.home_bat_outline, 255);
        } else {
            set_col(ui->r, p == 0 ? 220 : 105, p == 0 ? 228 : 112, p == 0 ? 240 : 124, pa);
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

    /* Real HD Wii Remote silhouette sticking up on bottom-left (lifts +28px on bottom bar hover) */
    if (ui->assets.home_wiimote) {
        int wm_lift = (int)lroundf(app->home_bar_bot_hover * 28.0f);
        SDL_SetTextureAlphaMod(ui->assets.home_wiimote, overlay_a);
        draw_tex(ui->r, ui->assets.home_wiimote, 216, bot_y - 24 - wm_lift, 114, 172);
        SDL_SetTextureAlphaMod(ui->assets.home_wiimote, 255);
    }

    bool h_wm = (app->hover_id == 404) || point_in_rect(px, py, HOME_WM_SET_X, HOME_WM_SET_Y, HOME_WM_SET_W, HOME_WM_SET_H);
    draw_text_centered_xy(ui, ui->font_home_btn ? ui->font_home_btn : ui->font_lg,
                          "Wii Remote Settings", 680, bot_y + 72,
                          h_wm ? (SDL_Color){92, 208, 255, overlay_a}
                               : (SDL_Color){245, 248, 255, overlay_a});
}

static void render_error_display(UIContext *ui, const AppState *app) {
    draw_wii_dark_scanlines(ui, 0, LOGICAL_H);

    if (ui->assets.wii_dialog_box) {
        draw_tex(ui->r, ui->assets.wii_dialog_box, 180, 120, 920, 400);
    } else {
        set_col(ui->r, 242, 245, 250, 255);
        SDL_Rect fb = {180, 120, 920, 400};
        SDL_RenderFillRect(ui->r, &fb);
    }

    char hdr[96];
    snprintf(hdr, sizeof(hdr), "Error-Code: %s  (PFID 6 / COS-ERROR)", app->error_code);
    draw_text(ui, ui->font_md, hdr, 640, 162, (SDL_Color){196, 48, 56, 255}, 1, 0);
    draw_text(ui, ui->font_lg, app->error_title, 640, 214, (SDL_Color){42, 52, 68, 255}, 1, 820);
    draw_text(ui, ui->font_md, app->error_body, 640, 294, (SDL_Color){66, 78, 96, 255}, 1, 820);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    draw_back_pill(ui, ERR_OK_X, ERR_OK_Y, ERR_OK_W, ERR_OK_H, "OK (Wii Menu)",
                   point_in_rect(px, py, ERR_OK_X, ERR_OK_Y, ERR_OK_W, ERR_OK_H));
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
        int tx = 594;
        int ty = (int)lroundf(-62.0f + te * 76.0f);
        Uint8 ta = (Uint8)(te * 255.0f);
        if (ui->assets.wii_toast_box) {
            SDL_SetTextureAlphaMod(ui->assets.wii_toast_box, ta);
            draw_tex(ui->r, ui->assets.wii_toast_box, tx, ty, 390, 56);
            SDL_SetTextureAlphaMod(ui->assets.wii_toast_box, 255);
        } else {
            draw_tex_or_rect(ui->r, ui->assets.pill_white, tx, ty, 390, 56, 246, 250, 255, ta);
        }
        draw_text_single_line_fit(ui, ui->font_sm, ui->font_xs, app->toast_msg, tx + 195, ty + 19,
                                  (SDL_Color){46, 60, 82, ta}, 1, 340);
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
        case CHAN_SHOP:
            sys_refresh_status(app);
            app->shop_view = 0;
            app->shop_downloading_id = -1;
            app->screen = SCREEN_SHOP;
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
        case CHAN_FORECAST:
        case CHAN_NEWS:
        case CHAN_VOTES:
        case CHAN_INTERNET:
        case CHAN_CHECKMII:
        case CHAN_HBC:
            sys_refresh_status(app);
            app->shop_app_id = ch->game_index;
            app->screen = SCREEN_SHOP_APP;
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
                audio_play_channel_jingle((int)app->channels[idx].type);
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
            app->click_flash_timer = 0.14f;
            app->click_flash_id = 103;
            app->prev_page = app->current_page;
            app->current_page--;
            app->page_slide_t = 0.0f;
            app->page_slide_dir = -1;
            app->page_slide_x = -(float)LOGICAL_W;
            return;
        }
        if (app->current_page < MAX_PAGES - 1 && point_in_circle(x, y, BTN_NEXT_CX, BTN_NEXT_CY, BTN_ARROW_R)) {
            audio_play_sfx(SFX_PAGE_FLIP);
            app->click_flash_timer = 0.14f;
            app->click_flash_id = 104;
            app->prev_page = app->current_page;
            app->current_page++;
            app->page_slide_t = 0.0f;
            app->page_slide_dir = 1;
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
            audio_stop_channel_jingle();
            app->zoom_opening = false;
            app->zoom_closing = true;
            return;
        }
        if (point_in_rect(x, y, PREVIEW_START_X, PREVIEW_START_Y, PREVIEW_START_W, PREVIEW_START_H)) {
            audio_play_sfx(SFX_SELECT);
            audio_stop_channel_jingle();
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
                    app->click_flash_timer = 0.14f;
                    app->click_flash_id = 202;
                    audio_play_sfx(SFX_PAGE_FLIP);
                    audio_play_channel_jingle((int)app->channels[next].type);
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
                    app->click_flash_timer = 0.14f;
                    app->click_flash_id = 203;
                    audio_play_sfx(SFX_PAGE_FLIP);
                    audio_play_channel_jingle((int)app->channels[next].type);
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
                app->health_start_tick = SDL_GetTicks();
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

    /* Setup handles its own dedicated Wii 4.3 Back/Confirm/OK/Yes/No navigation before falling into OPT_BACK_X */
    if (app->screen == SCREEN_SETUP) {
        if (app->setup_step == 0) {
            audio_play_sfx(SFX_BOOT);
            app->setup_step = 1;
            app->setup_intro_timer = 1.2f;
            return;
        }
        if (app->setup_step == 1) {
            audio_play_sfx(SFX_SELECT);
            app->setup_intro_timer = 0.0f;
            app->setup_step = 2;
            return;
        }
        if (app->setup_step == 7 && app->setup_kb_open) {
            static const char *row0 = "1234567890";
            static const char *row1 = "qwertyuiop";
            static const char *row2 = "asdfghjkl-";
            static const char *row3 = "zxcvbnm,.!";
            bool upper = (app->setup_kb_shift || app->setup_kb_caps);
            char typed = 0;
            for (int c = 0; c < 10; c++) {
                if (point_in_rect(x, y, 118 + c * 86, 206, 78, 64)) { typed = row0[c]; break; }
                if (point_in_rect(x, y, 140 + c * 86, 280, 78, 64)) { typed = row1[c]; break; }
                if (point_in_rect(x, y, 242 + c * 86, 354, 78, 64)) { typed = row2[c]; break; }
                if (point_in_rect(x, y, 256 + c * 86, 428, 78, 64)) { typed = row3[c]; break; }
            }
            if (typed) {
                if (upper && typed >= 'a' && typed <= 'z') typed -= 32;
                size_t len = strlen(app->console_name);
                if (len < 16) {
                    app->console_name[len] = typed;
                    app->console_name[len + 1] = '\0';
                }
                if (app->setup_kb_shift) app->setup_kb_shift = false;
                audio_play_sfx(SFX_KEY);
                return;
            }
            if (point_in_rect(x, y, 430, 502, 420, 62)) {
                size_t len = strlen(app->console_name);
                if (len > 0 && len < 16) {
                    app->console_name[len] = ' ';
                    app->console_name[len + 1] = '\0';
                }
                audio_play_sfx(SFX_KEY);
                return;
            }
            if (point_in_rect(x, y, 980, 206, 174, 64)) {
                size_t len = strlen(app->console_name);
                if (len > 0) app->console_name[len - 1] = '\0';
                audio_play_sfx(SFX_BACK);
                return;
            }
            if (point_in_rect(x, y, 118, 354, 114, 64)) {
                app->setup_kb_caps = !app->setup_kb_caps;
                audio_play_sfx(SFX_SELECT);
                return;
            }
            if (point_in_rect(x, y, 118, 428, 128, 64)) {
                app->setup_kb_shift = !app->setup_kb_shift;
                audio_play_sfx(SFX_SELECT);
                return;
            }
            if (point_in_rect(x, y, 124, 610, 260, 74)) {
                audio_play_sfx(SFX_BACK);
                if (!app->console_name[0]) snprintf(app->console_name, sizeof(app->console_name), "Wii");
                app->setup_kb_open = false;
                return;
            }
            if (point_in_rect(x, y, 1004, 280, 150, 64) || point_in_rect(x, y, 896, 610, 260, 74)) {
                audio_play_sfx(SFX_SELECT);
                if (!app->console_name[0]) snprintf(app->console_name, sizeof(app->console_name), "Wii");
                app->setup_kb_open = false;
                return;
            }
            return;
        }
        if (app->setup_step == 6 && app->setup_widescreen_modal) {
            if (point_in_rect(x, y, 472, 446, 335, 101)) {
                audio_play_sfx(SFX_SELECT);
                app->setup_widescreen_modal = false;
                app->setup_step = 7;
            }
            return;
        }
        if (app->setup_step == 2) {
            for (int i = 0; i < 4; i++) {
                if (point_in_rect(x, y, 340, 132 + i * 100, 600, 82)) {
                    audio_play_sfx(SFX_SELECT);
                    app->language_idx = i;
                    return;
                }
            }
            if (point_in_rect(x, y, 826, 587, 335, 101)) {
                audio_play_sfx(SFX_SELECT);
                app->setup_step = 3;
            }
            return;
        }
        if (app->setup_step == 3) {
            if (point_in_rect(x, y, 340, 210, 600, 96)) {
                audio_play_sfx(SFX_SELECT);
                app->sensor_bar_above = true;
                return;
            }
            if (point_in_rect(x, y, 340, 336, 600, 96)) {
                audio_play_sfx(SFX_SELECT);
                app->sensor_bar_above = false;
                return;
            }
        } else if (app->setup_step == 4) {
            static const int cx[3] = {420, 620, 840};
            for (int f = 0; f < 3; f++) {
                if (point_in_rect(x, y, cx[f] - 48, 200, 96, 56)) {
                    audio_play_sfx(SFX_KEY);
                    if (f == 0) app->setup_month = (app->setup_month % 12) + 1;
                    else if (f == 1) app->setup_day = (app->setup_day % 31) + 1;
                    else if (app->setup_year < 2050) app->setup_year++;
                    return;
                }
                if (point_in_rect(x, y, cx[f] - 48, 382, 96, 56)) {
                    audio_play_sfx(SFX_KEY);
                    if (f == 0) app->setup_month = (app->setup_month <= 1) ? 12 : app->setup_month - 1;
                    else if (f == 1) app->setup_day = (app->setup_day <= 1) ? 31 : app->setup_day - 1;
                    else if (app->setup_year > 2006) app->setup_year--;
                    return;
                }
            }
        } else if (app->setup_step == 5) {
            static const int cx[2] = {520, 760};
            for (int f = 0; f < 2; f++) {
                if (point_in_rect(x, y, cx[f] - 48, 200, 96, 56)) {
                    audio_play_sfx(SFX_KEY);
                    if (f == 0) app->setup_hour = (app->setup_hour + 1) % 24;
                    else app->setup_minute = (app->setup_minute + 1) % 60;
                    return;
                }
                if (point_in_rect(x, y, cx[f] - 48, 382, 96, 56)) {
                    audio_play_sfx(SFX_KEY);
                    if (f == 0) app->setup_hour = (app->setup_hour + 23) % 24;
                    else app->setup_minute = (app->setup_minute + 59) % 60;
                    return;
                }
            }
        } else if (app->setup_step == 6) {
            if (point_in_rect(x, y, 216, 204, 384, 232)) {
                audio_play_sfx(SFX_SELECT);
                app->widescreen_16_9 = false;
                return;
            }
            if (point_in_rect(x, y, 680, 204, 384, 232)) {
                audio_play_sfx(SFX_SELECT);
                app->widescreen_16_9 = true;
                return;
            }
        } else if (app->setup_step == 7) {
            if (point_in_rect(x, y, 340, 288, 600, 84)) {
                audio_play_sfx(SFX_SELECT);
                app->setup_kb_open = true;
                return;
            }
        } else if (app->setup_step == 8) {
            for (int i = 0; i < 5; i++) {
                int ci = app->country_scroll + i;
                if (ci >= 12) break;
                if (point_in_rect(x, y, 340, 156 + i * 78, 600, 66)) {
                    audio_play_sfx(SFX_SELECT);
                    app->country_idx = ci;
                    return;
                }
            }
            if (point_in_rect(x, y, 980, 180, 92, 44) && app->country_scroll > 0) {
                app->country_scroll--;
                audio_play_sfx(SFX_PAGE_FLIP);
                return;
            }
            if (point_in_rect(x, y, 980, 440, 92, 44) && app->country_scroll < 7) {
                app->country_scroll++;
                audio_play_sfx(SFX_PAGE_FLIP);
                return;
            }
        } else if (app->setup_step == 9) {
            if (point_in_rect(x, y, 268, 587, 335, 101)) {
                audio_play_sfx(SFX_SELECT);
                app->parental_enabled = true;
                app->setup_step = 10;
                return;
            }
            if (point_in_rect(x, y, 679, 587, 335, 101)) {
                audio_play_sfx(SFX_SELECT);
                app->parental_enabled = false;
                app->setup_step = 10;
                return;
            }
            return;
        } else if (app->setup_step == 10) {
            if (point_in_rect(x, y, 472, 587, 335, 101)) {
                audio_play_sfx(SFX_BOOT);
                app->setup_done = true;
                state_save_config(app);
                state_add_message(app, "Welcome to your new Wii console! Initial Setup completed.");
                app->transition_alpha = 1.0f;
                app->health_start_tick = SDL_GetTicks();
                app->screen = SCREEN_HEALTH;
            }
            return;
        }

        if (point_in_rect(x, y, 119, 587, 335, 101)) {
            audio_play_sfx(SFX_BACK);
            if (app->setup_step > 2) app->setup_step--;
            return;
        }
        if (point_in_rect(x, y, 826, 587, 335, 101)) {
            audio_play_sfx(SFX_SELECT);
            if (app->setup_step == 6 && app->widescreen_16_9 && !app->setup_widescreen_modal) {
                app->setup_widescreen_modal = true;
            } else if (app->setup_step < 10) {
                app->setup_step++;
            }
            return;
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

    if (app->screen == SCREEN_SHOP) {
        if (app->shop_view == 0) {
            if (point_in_rect(x, y, 340, 452, 600, 90)) {
                audio_play_sfx(SFX_SELECT);
                app->shop_view = 1;
                return;
            }
            if (point_in_rect(x, y, 124, 610, 300, 82)) {
                audio_play_sfx(SFX_BACK);
                app->screen = SCREEN_GRID;
                return;
            }
            if (point_in_rect(x, y, 856, 610, 300, 82)) {
                audio_play_sfx(SFX_SELECT);
                app->shop_view = 6;
                return;
            }
            return;
        }
        if (point_in_rect(x, y, 124, 610, 260, 82)) {
            audio_play_sfx(SFX_BACK);
            if (app->shop_view == 1) app->screen = SCREEN_GRID;
            else if (app->shop_view == 4) app->shop_view = 2;
            else app->shop_view = 1;
            return;
        }
        if (point_in_rect(x, y, 900, 610, 260, 82)) {
            audio_play_sfx(SFX_SELECT);
            state_set_toast(app, "Wii Shop: Browse Channels, Homebrew & Earn Free Points", 2600);
            return;
        }
        if (app->shop_view == 1) {
            for (int i = 0; i < 4; i++) {
                int col = i % 2, row = i / 2;
                int bx = 136 + col * 524, by = 148 + row * 184;
                if (point_in_rect(x, y, bx, by, 484, 148)) {
                    audio_play_sfx(SFX_SELECT);
                    if (i == 0) app->shop_view = 2;
                    else if (i == 1) app->shop_view = 3;
                    else if (i == 2) app->shop_view = 5;
                    else app->shop_view = 6;
                    return;
                }
            }
        } else if (app->shop_view == 2 || app->shop_view == 3 || app->shop_view == 6) {
            for (int i = 0; i < 6; i++) {
                int col = i % 3, row = i / 3;
                int cx = 86 + col * 384, cy = 144 + row * 212;
                if (point_in_rect(x, y, cx, cy, 340, 186)) {
                    audio_play_sfx(SFX_SELECT);
                    app->shop_selected_item = i;
                    app->shop_view = 4;
                    return;
                }
            }
        } else if (app->shop_view == 4) {
            if (app->shop_downloading_id < 0 && point_in_rect(x, y, 380, 432, 520, 92)) {
                int id = (app->shop_selected_item >= 0 && app->shop_selected_item < 6) ? app->shop_selected_item : 0;
                if (app->shop_installed_mask & (1u << id)) {
                    audio_play_sfx(SFX_SELECT);
                    app->shop_app_id = id;
                    app->screen = SCREEN_SHOP_APP;
                } else if (app->wii_points < state_shop_price(id)) {
                    audio_play_sfx(SFX_ERROR);
                    state_set_toast(app, "Not enough Wii Points — Add Free Points!", 2400);
                } else {
                    audio_play_sfx(SFX_SELECT);
                    app->shop_downloading_id = id;
                    app->shop_download_anim = 0.0f;
                }
                return;
            }
        } else if (app->shop_view == 5) {
            if (point_in_rect(x, y, 220, 240, 390, 160)) {
                app->wii_points += 1000;
                state_save_config(app);
                state_rebuild_channels(app);
                audio_play_sfx(SFX_BOOT);
                state_set_toast(app, "+1,000 Wii Points added!", 2200);
                return;
            }
            if (point_in_rect(x, y, 670, 240, 390, 160)) {
                app->wii_points += 3000;
                state_save_config(app);
                state_rebuild_channels(app);
                audio_play_sfx(SFX_BOOT);
                state_set_toast(app, "+3,000 Wii Points added!", 2200);
                return;
            }
        }
        return;
    }

    if (app->screen == SCREEN_SHOP_APP) {
        if (point_in_rect(x, y, OPT_BACK_X, OPT_BACK_Y, OPT_BACK_W, OPT_BACK_H)) {
            audio_play_sfx(SFX_BACK);
            app->screen = SCREEN_GRID;
            return;
        }
        if (app->shop_app_id == 2) {
            if (point_in_rect(x, y, 160, 312, 420, 96)) {
                app->vote_choice[0] = 0;
                audio_play_sfx(SFX_SELECT);
                return;
            }
            if (point_in_rect(x, y, 700, 312, 420, 96)) {
                app->vote_choice[0] = 1;
                audio_play_sfx(SFX_SELECT);
                return;
            }
        } else if (app->shop_app_id == 5) {
            if (point_in_rect(x, y, 380, 376, 520, 90)) {
                audio_play_sfx(SFX_SELECT);
                sys_scan_games(app);
                app->screen = SCREEN_LIBRARY;
                return;
            }
        }
        return;
    }

    if (app->screen == SCREEN_LIBRARY) {
        if (point_in_rect(x, y, 896, OPT_BACK_Y, 265, OPT_BACK_H)) {
            audio_play_sfx(SFX_SELECT);
            sys_scan_games(app);
            state_set_toast(app, "Game library refreshed", 2400);
            return;
        }
        for (int i = 0; i < 4 && (app->library_scroll + i) < app->game_count; i++) {
            int ry = 114 + i * 112;
            if (point_in_rect(x, y, 180, ry, 920, 100)) {
                audio_play_sfx(SFX_SELECT);
                sys_launch_game(app, &app->games[app->library_scroll + i]);
                return;
            }
        }
    } else if (app->screen == SCREEN_MII_PROFILES) {
        if (point_in_rect(x, y, 896, OPT_BACK_Y, 265, OPT_BACK_H) && app->profile_count < MAX_PROFILES) {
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
    } else if (app->screen == SCREEN_SETTINGS) {
        if (app->settings_tab < 0) {
            int base = app->settings_page * 4;
            for (int i = 0; i < 4; i++) {
                int bx = 332;
                int by = 120 + i * 110;
                if (point_in_rect(x, y, bx, by, 616, 92)) {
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
            if ((app->settings_page > 0 && point_in_circle(x, y, 240, 328, 44)) ||
                point_in_rect(x, y, 876, 569, 32, 28)) {
                if (app->settings_page != 0) {
                    audio_play_sfx(SFX_PAGE_FLIP);
                    app->prev_settings_page = app->settings_page;
                    app->settings_page = 0;
                    app->settings_slide_t = 0.0f;
                    app->settings_slide_dir = -1;
                    app->settings_slide_x = -(float)LOGICAL_W;
                }
            } else if ((app->settings_page < 1 && point_in_circle(x, y, 1040, 328, 44)) ||
                       point_in_rect(x, y, 914, 569, 32, 28)) {
                if (app->settings_page != 1) {
                    audio_play_sfx(SFX_PAGE_FLIP);
                    app->prev_settings_page = app->settings_page;
                    app->settings_page = 1;
                    app->settings_slide_t = 0.0f;
                    app->settings_slide_dir = 1;
                    app->settings_slide_x = (float)LOGICAL_W;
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
            } else if (point_in_rect(x, y, 480, 372, 460, 56)) {
                app->upscaler_mode = (app->upscaler_mode + 1) % 3;
                state_save_config(app);
                audio_play_sfx(SFX_SELECT);
                state_set_toast(app, "CafeScale mode saved (applies on next game launch)", 2200);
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
