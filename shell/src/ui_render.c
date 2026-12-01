#include "ui_render.h"
#include "assets.h"
#include "audio.h"
#include "sys_backend.h"
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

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
};

/* Grid & Dock Geometry (1280x720 logical space) */
#define GRID_X0 104
#define GRID_Y0 42
#define TILE_W 248
#define TILE_H 128
#define TILE_GAP_X 26
#define TILE_GAP_Y 20

#define BTN_WII_CX 126
#define BTN_WII_CY 616
#define BTN_WII_R 50

#define BTN_MAIL_CX 1154
#define BTN_MAIL_CY 616
#define BTN_MAIL_R 50

#define BTN_PREV_CX 48
#define BTN_PREV_CY 254
#define BTN_NEXT_CX 1232
#define BTN_NEXT_CY 254
#define BTN_ARROW_R 34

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
    ui->font_tile = open_font_fallback(17);
    ui->font_md = open_font_fallback(21);
    ui->font_lg = open_font_fallback(28);
    ui->font_xl = open_font_fallback(38);
    ui->font_clock = open_font_fallback(38);
    return ui;
}

void ui_shutdown(UIContext *ui) {
    if (!ui) return;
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

/* ---- Drawing Primitives ---- */

static void set_col(SDL_Renderer *r, Uint8 cr, Uint8 cg, Uint8 cb, Uint8 ca) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
}

static void fill_circle(SDL_Renderer *r, int cx, int cy, int rad) {
    for (int dy = -rad; dy <= rad; dy++) {
        int dx = (int)sqrt((double)(rad * rad - dy * dy));
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

static void draw_circle_outline(SDL_Renderer *r, int cx, int cy, int rad, int thickness) {
    for (int t = 0; t < thickness; t++) {
        int rr = rad - t;
        if (rr <= 0) break;
        for (int a = 0; a < 360; a++) {
            double rad_a = (double)a * M_PI / 180.0;
            int px = cx + (int)lround(cos(rad_a) * rr);
            int py = cy + (int)lround(sin(rad_a) * rr);
            SDL_RenderDrawPoint(r, px, py);
        }
    }
}

static void fill_rounded_rect(SDL_Renderer *r, int x, int y, int w, int h, int rad) {
    if (rad <= 0) {
        SDL_Rect rc = {x, y, w, h};
        SDL_RenderFillRect(r, &rc);
        return;
    }
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    SDL_Rect center = {x + rad, y, w - 2 * rad, h};
    SDL_Rect left = {x, y + rad, rad, h - 2 * rad};
    SDL_Rect right = {x + w - rad, y + rad, rad, h - 2 * rad};
    SDL_RenderFillRect(r, &center);
    SDL_RenderFillRect(r, &left);
    SDL_RenderFillRect(r, &right);
    fill_circle(r, x + rad, y + rad, rad);
    fill_circle(r, x + w - rad - 1, y + rad, rad);
    fill_circle(r, x + rad, y + h - rad - 1, rad);
    fill_circle(r, x + w - rad - 1, y + h - rad - 1, rad);
}

static void draw_rounded_border(SDL_Renderer *r, int x, int y, int w, int h, int rad, int thick) {
    for (int t = 0; t < thick; t++) {
        int xx = x + t, yy = y + t, ww = w - 2 * t, hh = h - 2 * t;
        int rr = rad - t;
        if (rr < 1) rr = 1;
        SDL_RenderDrawLine(r, xx + rr, yy, xx + ww - rr, yy);
        SDL_RenderDrawLine(r, xx + rr, yy + hh - 1, xx + ww - rr, yy + hh - 1);
        SDL_RenderDrawLine(r, xx, yy + rr, xx, yy + hh - rr);
        SDL_RenderDrawLine(r, xx + ww - 1, yy + rr, xx + ww - 1, yy + hh - rr);
        for (int a = 0; a <= 90; a++) {
            double ang = (double)a * M_PI / 180.0;
            int dx = (int)lround(cos(ang) * rr);
            int dy = (int)lround(sin(ang) * rr);
            SDL_RenderDrawPoint(r, xx + rr - dx, yy + rr - dy);
            SDL_RenderDrawPoint(r, xx + ww - 1 - rr + dx, yy + rr - dy);
            SDL_RenderDrawPoint(r, xx + rr - dx, yy + hh - 1 - rr + dy);
            SDL_RenderDrawPoint(r, xx + ww - 1 - rr + dx, yy + hh - 1 - rr + dy);
        }
    }
}

static void draw_text(UIContext *ui, TTF_Font *font, const char *txt, int x, int y,
                      SDL_Color col, int align, int max_w) {
    if (!font || !txt || !txt[0]) return;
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

static bool point_in_rect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

static bool point_in_circle(int px, int py, int cx, int cy, int r) {
    int dx = px - cx;
    int dy = py - cy;
    return dx * dx + dy * dy <= r * r;
}

static void draw_tex_centered(SDL_Renderer *r, SDL_Texture *tex, int cx, int cy, int w, int h) {
    if (!tex) return;
    SDL_Rect dst = {cx - w / 2, cy - h / 2, w, h};
    SDL_RenderCopy(r, tex, NULL, &dst);
}

static void draw_pill_button(UIContext *ui, int x, int y, int w, int h,
                             const char *label, bool hovered, bool primary) {
    set_col(ui->r, 150, 164, 182, 110);
    fill_rounded_rect(ui->r, x + 2, y + 4, w, h, h / 2);

    if (primary) {
        set_col(ui->r, hovered ? 46 : 30, hovered ? 186 : 162, 248, 255);
    } else {
        set_col(ui->r, hovered ? 248 : 238, hovered ? 252 : 244, 252, 255);
    }
    fill_rounded_rect(ui->r, x, y, w, h, h / 2);

    /* Top glossy sheen */
    set_col(ui->r, 255, 255, 255, primary ? 55 : 130);
    fill_rounded_rect(ui->r, x + 8, y + 3, w - 16, h / 2 - 4, (h / 2 - 4));

    if (hovered) {
        set_col(ui->r, 42, 188, 255, 255);
        draw_rounded_border(ui->r, x - 2, y - 2, w + 4, h + 4, h / 2 + 2, 3);
    } else {
        set_col(ui->r, primary ? 20 : 120, primary ? 130 : 185, primary ? 210 : 225, 255);
        draw_rounded_border(ui->r, x, y, w, h, h / 2, 2);
    }

    SDL_Color tc = primary ? (SDL_Color){255, 255, 255, 255} : (SDL_Color){68, 76, 88, 255};
    draw_text(ui, ui->font_md, label, x + w / 2, y + (h - 24) / 2, tc, 1, 0);
}

static void draw_wii_background(UIContext *ui) {
    set_col(ui->r, 235, 237, 241, 255);
    SDL_RenderClear(ui->r);
    set_col(ui->r, 224, 227, 234, 255);
    for (int y = 0; y < LOGICAL_H; y += 5) {
        SDL_RenderDrawLine(ui->r, 0, y, LOGICAL_W, y);
        SDL_RenderDrawLine(ui->r, 0, y + 1, LOGICAL_W, y + 1);
    }
}

/* ---- Animated Rich Wii Channel Banner Art ---- */

static void draw_channel_banner_art(UIContext *ui, const ChannelSlot *ch,
                                    int x, int y, int w, int h, uint32_t ticks, bool large) {
    /* Glossy inner canvas */
    set_col(ui->r, 248, 251, 255, 255);
    fill_rounded_rect(ui->r, x, y, w, h, large ? 22 : 15);

    double t = (double)ticks * 0.001;
    int icx = large ? (x + w / 4) : (x + 42);
    int icy = y + h / 2;
    int tx = large ? (x + w / 2 + 80) : (x + 80);
    int tw = large ? 420 : (w - 86);

    if (ch->type == CHAN_DISC) {
        /* Sky-silver gradient */
        set_col(ui->r, 230, 242, 252, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h / 2, large ? 18 : 12);

        /* Rotating Wii optical disc */
        int dr = large ? 78 : 30;
        set_col(ui->r, 224, 234, 246, 255);
        fill_circle(ui->r, icx, icy, dr);
        set_col(ui->r, 56, 178, 248, 255);
        draw_circle_outline(ui->r, icx, icy, dr, large ? 4 : 2);
        /* Rotating specular spoke */
        double ang = t * 1.8;
        int sx = icx + (int)(cos(ang) * (dr - 4));
        int sy = icy + (int)(sin(ang) * (dr - 4));
        int sx2 = icx - (int)(cos(ang) * (dr - 4));
        int sy2 = icy - (int)(sin(ang) * (dr - 4));
        set_col(ui->r, 255, 255, 255, 210);
        SDL_RenderDrawLine(ui->r, sx2, sy2, sx, sy);
        set_col(ui->r, 175, 195, 218, 255);
        fill_circle(ui->r, icx, icy, dr / 3);
        set_col(ui->r, 248, 251, 255, 255);
        fill_circle(ui->r, icx, icy, dr / 6);

        /* Mini GameCube disc accent */
        int gcr = large ? 26 : 11;
        set_col(ui->r, 128, 108, 228, 220);
        fill_circle(ui->r, icx + dr - gcr / 2, icy + dr - gcr / 2, gcr);
        set_col(ui->r, 255, 255, 255, 255);
        fill_circle(ui->r, icx + dr - gcr / 2, icy + dr - gcr / 2, gcr / 3);

        draw_text(ui, large ? ui->font_xl : ui->font_tile, "Disc Channel",
                  tx, large ? (icy - 34) : (y + 34),
                  (SDL_Color){48, 58, 74, 255}, large ? 1 : 0, large ? 0 : tw);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 74),
                  (SDL_Color){92, 114, 140, 255}, large ? 1 : 0, tw);
    } else if (ch->type == CHAN_MII) {
        /* Sky-blue wave banner */
        set_col(ui->r, 214, 240, 255, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h - 8, large ? 18 : 12);
        set_col(ui->r, 98, 192, 252, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, large ? 42 : 16, large ? 18 : 10);

        /* 3 gently bobbing colorful Mii silhouettes */
        static const SDL_Color cols[3] = {
            {42, 162, 248, 255}, {242, 92, 92, 255}, {72, 195, 115, 255}
        };
        for (int m = 0; m < 3; m++) {
            int bob = (int)(sin(t * 2.5 + m * 1.4) * (large ? 6.0 : 2.5));
            int mx = icx - (large ? 36 : 14) + m * (large ? 36 : 14);
            int my = icy + bob;
            int hr = large ? 16 : 7;
            set_col(ui->r, cols[m].r, cols[m].g, cols[m].b, 255);
            fill_circle(ui->r, mx, my - hr, hr);
            fill_rounded_rect(ui->r, mx - hr, my + 2, hr * 2, hr * 2, hr / 2);
        }

        draw_text(ui, large ? ui->font_xl : ui->font_tile, "Mii Channel",
                  tx, large ? (icy - 34) : (y + 36),
                  (SDL_Color){34, 72, 116, 255}, large ? 1 : 0, 0);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 76),
                  (SDL_Color){68, 112, 152, 255}, large ? 1 : 0, tw);
    } else if (ch->type == CHAN_PHOTO) {
        /* Warm pastel-gold polaroid banner */
        set_col(ui->r, 255, 246, 224, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h - 8, large ? 18 : 12);
        set_col(ui->r, 246, 186, 56, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, large ? 42 : 16, large ? 18 : 10);

        int pw = large ? 86 : 36;
        int ph = large ? 94 : 40;
        set_col(ui->r, 255, 255, 255, 255);
        fill_rounded_rect(ui->r, icx - pw / 2, icy - ph / 2, pw, ph, 6);
        set_col(ui->r, 224, 168, 52, 255);
        draw_rounded_border(ui->r, icx - pw / 2, icy - ph / 2, pw, ph, 6, 2);
        set_col(ui->r, 98, 188, 245, 255);
        fill_rounded_rect(ui->r, icx - pw / 2 + 6, icy - ph / 2 + 6, pw - 12, ph - 18, 4);

        draw_text(ui, large ? ui->font_xl : ui->font_tile, "Photo Channel",
                  tx, large ? (icy - 34) : (y + 36),
                  (SDL_Color){92, 66, 22, 255}, large ? 1 : 0, 0);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 76),
                  (SDL_Color){142, 108, 48, 255}, large ? 1 : 0, tw);
    } else if (ch->type == CHAN_LIBRARY) {
        /* Glossy aqua-teal game library banner */
        set_col(ui->r, 226, 250, 244, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h - 8, large ? 18 : 12);
        set_col(ui->r, 45, 194, 148, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, large ? 42 : 16, large ? 18 : 10);

        int gs = large ? 32 : 13;
        set_col(ui->r, 42, 186, 142, 255);
        fill_rounded_rect(ui->r, icx - gs - 3, icy - gs - 3, gs, gs, 4);
        fill_rounded_rect(ui->r, icx + 3, icy - gs - 3, gs, gs, 4);
        fill_rounded_rect(ui->r, icx - gs - 3, icy + 3, gs, gs, 4);
        fill_rounded_rect(ui->r, icx + 3, icy + 3, gs, gs, 4);

        draw_text(ui, large ? ui->font_xl : ui->font_tile, "Game Library",
                  tx, large ? (icy - 34) : (y + 36),
                  (SDL_Color){28, 78, 66, 255}, large ? 1 : 0, 0);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 76),
                  (SDL_Color){68, 128, 112, 255}, large ? 1 : 0, tw);
    } else if (ch->type == CHAN_WIIMOTE) {
        /* Crisp silver Wiimote + pulsing blue LEDs */
        set_col(ui->r, 234, 242, 254, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h - 8, large ? 18 : 12);
        set_col(ui->r, 64, 138, 232, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, large ? 42 : 16, large ? 18 : 10);

        int rw = large ? 36 : 16;
        int rh = large ? 104 : 44;
        set_col(ui->r, 255, 255, 255, 255);
        fill_rounded_rect(ui->r, icx - rw / 2, icy - rh / 2, rw, rh, 6);
        set_col(ui->r, 72, 148, 238, 255);
        draw_rounded_border(ui->r, icx - rw / 2, icy - rh / 2, rw, rh, 6, 2);
        fill_circle(ui->r, icx, icy - rh / 6, large ? 6 : 3);
        int pulse_a = 140 + (int)(110.0 * sin(t * 4.0));
        set_col(ui->r, 34, 185, 255, (Uint8)pulse_a);
        fill_circle(ui->r, icx - (large ? 8 : 3), icy + rh / 3, large ? 4 : 2);

        draw_text(ui, large ? ui->font_xl : ui->font_tile, "Wiimote & Sync",
                  tx, large ? (icy - 34) : (y + 36),
                  (SDL_Color){36, 58, 96, 255}, large ? 1 : 0, 0);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 76),
                  (SDL_Color){78, 108, 148, 255}, large ? 1 : 0, tw);
    } else if (ch->type == CHAN_NAND) {
        /* Deep indigo-cyan CafeOS orbital banner */
        set_col(ui->r, 234, 232, 252, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h - 8, large ? 18 : 12);
        set_col(ui->r, 128, 112, 232, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, large ? 42 : 16, large ? 18 : 10);

        int nr = large ? 44 : 18;
        set_col(ui->r, 128, 112, 232, 255);
        draw_circle_outline(ui->r, icx, icy, nr, large ? 4 : 2);
        set_col(ui->r, 42, 186, 252, 255);
        int ox = icx + (int)(cos(t * 2.4) * nr);
        int oy = icy + (int)(sin(t * 2.4) * nr);
        fill_circle(ui->r, ox, oy, large ? 8 : 4);

        draw_text(ui, large ? ui->font_xl : ui->font_tile, "NAND & CafeOS",
                  tx, large ? (icy - 34) : (y + 36),
                  (SDL_Color){56, 46, 118, 255}, large ? 1 : 0, 0);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 76),
                  (SDL_Color){98, 92, 152, 255}, large ? 1 : 0, tw);
    } else {
        /* Discovered Game Channel */
        set_col(ui->r, 236, 245, 255, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, h - 8, large ? 18 : 12);
        set_col(ui->r, ch->accent_r, ch->accent_g, ch->accent_b, 255);
        fill_rounded_rect(ui->r, x + 4, y + 4, w - 8, large ? 42 : 16, large ? 18 : 10);
        fill_circle(ui->r, icx, icy, large ? 44 : 18);
        set_col(ui->r, 255, 255, 255, 255);
        fill_circle(ui->r, icx, icy, large ? 14 : 6);

        draw_text(ui, large ? ui->font_xl : ui->font_tile, ch->title,
                  tx, large ? (icy - 34) : (y + 34),
                  (SDL_Color){42, 54, 72, 255}, large ? 1 : 0, large ? 520 : tw);
        draw_text(ui, large ? ui->font_md : ui->font_xs, ch->subtitle,
                  tx, large ? (icy + 18) : (y + 76),
                  (SDL_Color){98, 114, 134, 255}, large ? 1 : 0, tw);
    }

    /* Subtle top glass highlight */
    set_col(ui->r, 255, 255, 255, 70);
    fill_rounded_rect(ui->r, x + 8, y + 6, w - 16, h / 4, 8);
}

static void draw_pointer(UIContext *ui, const AppState *app) {
    if (!app->pointer_visible || app->screen == SCREEN_HEALTH) return;
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Subtle cyan motion trail */
    for (int i = 5; i >= 1; i--) {
        int alpha = (6 - i) * 14;
        set_col(ui->r, 64, 198, 255, (Uint8)alpha);
        fill_circle(ui->r, (int)app->pointer_trail_x[i], (int)app->pointer_trail_y[i], 6 - i);
    }

    if (ui->assets.cursor_p1) {
        /* Uploaded 85x126 P1 Wii hand pointer scaled cleanly with subtle velocity tilt */
        SDL_Rect dst = {px - 14, py - 4, 48, 72};
        SDL_Point pivot = {14, 4};
        SDL_RenderCopyEx(ui->r, ui->assets.cursor_p1, NULL, &dst,
                         (double)app->pointer_tilt, &pivot, SDL_FLIP_NONE);
        return;
    }

    /* Vector fallback */
    set_col(ui->r, 28, 174, 255, 255);
    fill_rounded_rect(ui->r, px - 2, py - 2, 20, 28, 8);
    set_col(ui->r, 255, 255, 255, 255);
    fill_rounded_rect(ui->r, px + 1, py + 1, 14, 22, 6);
}

/* ---- Screen Renderers ---- */

static void render_health(UIContext *ui, uint32_t ticks) {
    set_col(ui->r, 0, 0, 0, 255);
    SDL_RenderClear(ui->r);

    /* Subtle warning triangle icon */
    int cx = 368, cy = 152;
    set_col(ui->r, 245, 210, 72, 255);
    SDL_RenderDrawLine(ui->r, cx, cy - 16, cx - 16, cy + 12);
    SDL_RenderDrawLine(ui->r, cx, cy - 16, cx + 16, cy + 12);
    SDL_RenderDrawLine(ui->r, cx - 16, cy + 12, cx + 16, cy + 12);
    draw_text(ui, ui->font_sm, "!", cx, cy - 8, (SDL_Color){245, 210, 72, 255}, 1, 0);

    draw_text(ui, ui->font_lg, "WARNING-HEALTH AND SAFETY", 660, 138,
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

static void render_grid(UIContext *ui, const AppState *app, uint32_t ticks) {
    draw_wii_background(ui);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    int hovered_occupied_slot = -1;

    /* 4x3 CRT-Bezel Channel Grid */
    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        int col = i % 4;
        int row = i / 4;
        int bx = GRID_X0 + col * (TILE_W + TILE_GAP_X);
        int by = GRID_Y0 + row * (TILE_H + TILE_GAP_Y);
        float sc = app->tile_scale[i];
        int w = (int)lroundf((float)TILE_W * sc);
        int h = (int)lroundf((float)TILE_H * sc);
        int x = bx - (w - TILE_W) / 2;
        int y = by - (h - TILE_H) / 2;

        int idx = app->current_page * SLOTS_PER_PAGE + i;
        const ChannelSlot *ch = &app->channels[idx];
        bool hovered = point_in_rect(px, py, bx, by, TILE_W, TILE_H) || (app->selected_slot == i);
        if (hovered && ch->type != CHAN_EMPTY) hovered_occupied_slot = i;

        /* Soft drop shadow */
        set_col(ui->r, 170, 178, 190, 115);
        fill_rounded_rect(ui->r, x + 2, y + 5, w, h, 17);

        if (ch->type == CHAN_EMPTY) {
            /* Authentic recessed empty Wii CRT channel */
            set_col(ui->r, 212, 216, 223, 255);
            fill_rounded_rect(ui->r, x, y, w, h, 16);
            set_col(ui->r, 224, 227, 233, 255);
            fill_rounded_rect(ui->r, x + 5, y + 5, w - 10, h - 10, 13);

            int phase = (int)((ticks / 75 + (uint32_t)i * 11) % 14);
            set_col(ui->r, 210, 215, 223, 255);
            for (int sy = y + 14 + phase; sy < y + h - 14; sy += 14) {
                SDL_RenderDrawLine(ui->r, x + 14, sy, x + w - 14, sy);
            }
            /* Subtle diagonal shimmer */
            int sweep = (int)(((ticks / 22) + (uint32_t)i * 47) % (uint32_t)(w + 80)) - 40;
            if (sweep > 10 && sweep < w - 30) {
                set_col(ui->r, 236, 240, 246, 140);
                SDL_RenderDrawLine(ui->r, x + sweep, y + 8, x + sweep + 18, y + h - 8);
            }
        } else {
            draw_channel_banner_art(ui, ch, x, y, w, h, ticks, false);
        }

        if (hovered) {
            int glow_a = 195 + (int)(60.0 * sin((double)ticks * 0.009));
            set_col(ui->r, 40, 188, 255, (Uint8)glow_a);
            draw_rounded_border(ui->r, x - 3, y - 3, w + 6, h + 6, 18, 4);
        } else {
            set_col(ui->r, 184, 192, 204, 255);
            draw_rounded_border(ui->r, x, y, w, h, 16, 2);
        }
    }

    /* Floating Wii tooltip pill below hovered occupied channel */
    if (hovered_occupied_slot >= 0) {
        int col = hovered_occupied_slot % 4;
        int row = hovered_occupied_slot / 4;
        int tx = GRID_X0 + col * (TILE_W + TILE_GAP_X) + TILE_W / 2;
        int ty = GRID_Y0 + row * (TILE_H + TILE_GAP_Y) + TILE_H + 8;
        if (row == 2) ty -= 24;
        int idx = app->current_page * SLOTS_PER_PAGE + hovered_occupied_slot;
        set_col(ui->r, 255, 255, 255, 240);
        fill_rounded_rect(ui->r, tx - 94, ty, 188, 28, 14);
        set_col(ui->r, 155, 192, 224, 255);
        draw_rounded_border(ui->r, tx - 94, ty, 188, 28, 14, 1);
        draw_text(ui, ui->font_xs, app->channels[idx].title, tx, ty + 6,
                  (SDL_Color){65, 76, 92, 255}, 1, 0);
    }

    /* Real uploaded PNG Page Arrows with subtle horizontal bob */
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

    /* Authentic Curved Brushed-Silver Bottom Wii Dock */
    set_col(ui->r, 206, 212, 220, 255);
    SDL_Rect dock_base = {0, 540, LOGICAL_W, 180};
    SDL_RenderFillRect(ui->r, &dock_base);

    /* Subtle metallic horizontal shading on wings */
    set_col(ui->r, 222, 227, 234, 255);
    SDL_Rect dock_hi = {0, 540, LOGICAL_W, 24};
    SDL_RenderFillRect(ui->r, &dock_hi);

    /* Central curved clock valley */
    set_col(ui->r, 235, 237, 241, 255);
    fill_rounded_rect(ui->r, 290, 514, 700, 68, 34);

    /* Crisp bright cyan Wii dock rim line */
    set_col(ui->r, 56, 194, 248, 255);
    SDL_Rect trim_l = {0, 540, 304, 3};
    SDL_Rect trim_r = {976, 540, 304, 3};
    SDL_RenderFillRect(ui->r, &trim_l);
    SDL_RenderFillRect(ui->r, &trim_r);
    set_col(ui->r, 150, 198, 228, 255);
    SDL_RenderDrawLine(ui->r, 304, 582, 976, 582);

    /* Live Wii Clock (gently blinking colon) & Date */
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    char clock_buf[32], date_buf[48];
    bool colon_on = ((ticks / 500) % 2) == 0;
    snprintf(clock_buf, sizeof(clock_buf), colon_on ? "%02d:%02d" : "%02d %02d",
             tm_now.tm_hour, tm_now.tm_min);
    strftime(date_buf, sizeof(date_buf), "%a %m/%d", &tm_now);
    draw_text(ui, ui->font_clock, clock_buf, 640, 594, (SDL_Color){92, 100, 114, 255}, 1, 0);
    draw_text(ui, ui->font_md, date_buf, 640, 650, (SDL_Color){114, 122, 136, 255}, 1, 0);

    /* Left circular Wii button (uploaded glossy PNG) */
    int wii_sz = (int)lroundf(104.0f * app->btn_wii_scale);
    if (ui->assets.btn_wii) {
        draw_tex_centered(ui->r, ui->assets.btn_wii, BTN_WII_CX, BTN_WII_CY, wii_sz, wii_sz);
    } else {
        set_col(ui->r, 248, 250, 252, 255);
        fill_circle(ui->r, BTN_WII_CX, BTN_WII_CY, BTN_WII_R);
        draw_text(ui, ui->font_md, "Wii", BTN_WII_CX, BTN_WII_CY - 12,
                  (SDL_Color){98, 112, 132, 255}, 1, 0);
    }

    /* Recessed SD Card icon button beside Wii button */
    bool h_sd = point_in_rect(px, py, 206, 592, 54, 48);
    set_col(ui->r, h_sd ? 245 : 226, h_sd ? 250 : 232, 240, 255);
    fill_rounded_rect(ui->r, 206, 592, 54, 48, 10);
    set_col(ui->r, h_sd ? 42 : 162, h_sd ? 188 : 174, h_sd ? 255 : 190, 255);
    draw_rounded_border(ui->r, 206, 592, 54, 48, 10, h_sd ? 3 : 2);
    /* Mini SD card graphic */
    set_col(ui->r, 98, 122, 150, 255);
    fill_rounded_rect(ui->r, 222, 601, 22, 28, 3);
    draw_text(ui, ui->font_xs, "SD", 233, 606, (SDL_Color){255, 255, 255, 255}, 1, 0);

    /* Subtle HOME quick pill symmetrical near Mail button */
    bool h_home = point_in_rect(px, py, 1012, 596, 74, 42);
    set_col(ui->r, h_home ? 245 : 228, h_home ? 250 : 234, 242, 255);
    fill_rounded_rect(ui->r, 1012, 596, 74, 42, 21);
    set_col(ui->r, h_home ? 42 : 162, h_home ? 188 : 174, h_home ? 255 : 190, 255);
    draw_rounded_border(ui->r, 1012, 596, 74, 42, 21, h_home ? 3 : 2);
    draw_text(ui, ui->font_xs, "HOME", 1049, 608, (SDL_Color){80, 94, 114, 255}, 1, 0);

    /* Right circular Message Board button (uploaded glossy PNG) */
    int mail_sz = (int)lroundf(104.0f * app->btn_mail_scale);
    if (ui->assets.btn_mail) {
        draw_tex_centered(ui->r, ui->assets.btn_mail, BTN_MAIL_CX, BTN_MAIL_CY, mail_sz, mail_sz);
    } else {
        set_col(ui->r, 248, 250, 252, 255);
        fill_circle(ui->r, BTN_MAIL_CX, BTN_MAIL_CY, BTN_MAIL_R);
    }
    if (app->message_count > 0) {
        set_col(ui->r, 42, 186, 255, 255);
        fill_circle(ui->r, BTN_MAIL_CX + 30, BTN_MAIL_CY - 28, 8);
        set_col(ui->r, 255, 255, 255, 255);
        draw_circle_outline(ui->r, BTN_MAIL_CX + 30, BTN_MAIL_CY - 28, 8, 2);
    }

    /* Page indicator dots in top-right */
    for (int p = 0; p < MAX_PAGES; p++) {
        set_col(ui->r, p == app->current_page ? 42 : 185,
                p == app->current_page ? 186 : 194,
                p == app->current_page ? 255 : 206, 255);
        fill_circle(ui->r, 1136 + p * 18, 22, p == app->current_page ? 5 : 4);
    }
}

static void render_channel_preview(UIContext *ui, const AppState *app, uint32_t ticks) {
    /* Dark Wii TV bezel */
    set_col(ui->r, 28, 32, 40, 255);
    SDL_RenderClear(ui->r);

    set_col(ui->r, 48, 54, 66, 255);
    fill_rounded_rect(ui->r, 134, 46, 1012, 472, 32);
    set_col(ui->r, 78, 88, 104, 255);
    draw_rounded_border(ui->r, 134, 46, 1012, 472, 32, 3);

    const ChannelSlot *ch = &app->channels[app->preview_channel];
    draw_channel_banner_art(ui, ch, 150, 62, 980, 440, ticks, true);

    /* Side arrow navigation in Preview */
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    if (ui->assets.arrow_left) {
        bool hl = point_in_circle(px, py, 64, 280, 36);
        draw_tex_centered(ui->r, ui->assets.arrow_left, 64, 280, hl ? 44 : 38, hl ? 80 : 70);
    }
    if (ui->assets.arrow_right) {
        bool hr = point_in_circle(px, py, 1216, 280, 36);
        draw_tex_centered(ui->r, ui->assets.arrow_right, 1216, 280, hr ? 44 : 38, hr ? 80 : 70);
    }

    /* Bottom metallic tray + real uploaded PNG Wii Menu & Start pills */
    set_col(ui->r, 214, 220, 228, 255);
    SDL_Rect tray = {0, 536, LOGICAL_W, 184};
    SDL_RenderFillRect(ui->r, &tray);
    set_col(ui->r, 64, 192, 248, 255);
    SDL_Rect rim = {0, 536, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &rim);

    bool h_back = point_in_rect(px, py, 270, 574, 290, 84);
    bool h_start = point_in_rect(px, py, 720, 574, 290, 84);
    int bw = h_back ? 306 : 290;
    int bh = h_back ? 89 : 84;
    int sw = h_start ? 306 : 290;
    int sh = h_start ? 89 : 84;

    if (ui->assets.btn_wii_menu) {
        draw_tex_centered(ui->r, ui->assets.btn_wii_menu, 415, 616, bw, bh);
    } else {
        draw_pill_button(ui, 270, 574, 290, 84, "Wii Menu", h_back, false);
    }
    if (ui->assets.btn_start) {
        draw_tex_centered(ui->r, ui->assets.btn_start, 865, 616, sw, sh);
    } else {
        draw_pill_button(ui, 720, 574, 290, 84, "Start", h_start, true);
    }
}

static void render_subscreen_frame(UIContext *ui, const AppState *app, const char *title) {
    draw_wii_background(ui);
    set_col(ui->r, 250, 252, 255, 255);
    fill_rounded_rect(ui->r, 64, 42, 1152, 540, 22);
    set_col(ui->r, 182, 194, 210, 255);
    draw_rounded_border(ui->r, 64, 42, 1152, 540, 22, 2);

    set_col(ui->r, 42, 174, 245, 255);
    fill_rounded_rect(ui->r, 64, 42, 1152, 68, 22);
    SDL_Rect fix = {64, 82, 1152, 28};
    SDL_RenderFillRect(ui->r, &fix);
    draw_text(ui, ui->font_lg, title, 98, 56, (SDL_Color){255, 255, 255, 255}, 0, 0);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    bool h_back = point_in_rect(px, py, 64, 616, 200, 60);
    draw_pill_button(ui, 64, 616, 200, 60, "Back", h_back, false);
}

static void render_wii_options(UIContext *ui, const AppState *app) {
    draw_wii_background(ui);

    /* Top Wii Options header bar */
    set_col(ui->r, 224, 228, 235, 255);
    SDL_Rect top = {0, 0, LOGICAL_W, 88};
    SDL_RenderFillRect(ui->r, &top);
    set_col(ui->r, 64, 194, 248, 255);
    SDL_Rect rim = {0, 88, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &rim);
    draw_text(ui, ui->font_xl, "Wii Options", 80, 22, (SDL_Color){92, 100, 114, 255}, 0, 0);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Two Giant Glossy Wii Option Bubbles */
    int c1x = 400, c2x = 880, cy = 336, rad = 142;
    bool h_data = point_in_circle(px, py, c1x, cy, rad);
    bool h_set = point_in_circle(px, py, c2x, cy, rad);

    /* Left: Data Management */
    int r1 = h_data ? rad + 8 : rad;
    set_col(ui->r, 175, 184, 196, 120);
    fill_circle(ui->r, c1x + 4, cy + 8, r1);
    set_col(ui->r, 248, 250, 253, 255);
    fill_circle(ui->r, c1x, cy, r1);
    set_col(ui->r, h_data ? 40 : 120, h_data ? 190 : 196, 248, 255);
    draw_circle_outline(ui->r, c1x, cy, r1, h_data ? 6 : 4);
    /* Storage icon */
    set_col(ui->r, 82, 168, 232, 255);
    fill_rounded_rect(ui->r, c1x - 42, cy - 56, 84, 60, 12);
    set_col(ui->r, 255, 255, 255, 255);
    fill_rounded_rect(ui->r, c1x - 24, cy - 42, 48, 22, 4);
    draw_text(ui, ui->font_md, "Data Management", c1x, cy + 32,
              (SDL_Color){72, 82, 98, 255}, 1, 0);

    /* Right: Wii Settings */
    int r2 = h_set ? rad + 8 : rad;
    set_col(ui->r, 175, 184, 196, 120);
    fill_circle(ui->r, c2x + 4, cy + 8, r2);
    set_col(ui->r, 248, 250, 253, 255);
    fill_circle(ui->r, c2x, cy, r2);
    set_col(ui->r, h_set ? 40 : 120, h_set ? 190 : 196, 248, 255);
    draw_circle_outline(ui->r, c2x, cy, r2, h_set ? 6 : 4);
    /* Wrench/Gear icon */
    set_col(ui->r, 98, 128, 164, 255);
    fill_circle(ui->r, c2x, cy - 26, 32);
    set_col(ui->r, 248, 250, 253, 255);
    fill_circle(ui->r, c2x, cy - 26, 14);
    draw_text(ui, ui->font_md, "Wii Settings", c2x, cy + 32,
              (SDL_Color){72, 82, 98, 255}, 1, 0);

    /* Bottom bar with Back pill and Ver stamp */
    set_col(ui->r, 212, 218, 226, 255);
    SDL_Rect bot = {0, 588, LOGICAL_W, 132};
    SDL_RenderFillRect(ui->r, &bot);
    set_col(ui->r, 64, 194, 248, 255);
    SDL_Rect brim = {0, 588, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &brim);

    draw_pill_button(ui, 72, 622, 210, 62, "Back", point_in_rect(px, py, 72, 622, 210, 62), false);
    draw_text(ui, ui->font_sm, "Ver. 4.3E (CafeOS)", 1204, 642,
              (SDL_Color){92, 104, 122, 255}, 2, 0);
}

static void render_data_mgmt(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Wii Data Management");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    const char *tabs[] = {"Channels / Games", "Save Data & Mii", "BYO-NAND Storage"};
    for (int t = 0; t < 3; t++) {
        int tx = 110 + t * 350;
        draw_pill_button(ui, tx, 136, 310, 52, tabs[t],
                         point_in_rect(px, py, tx, 136, 310, 52) || app->data_tab == t,
                         app->data_tab == t);
    }

    char line[256];
    if (app->data_tab == 0) {
        snprintf(line, sizeof(line), "Installed / USB Game Titles: %d   |   Storage: %s",
                 app->game_count, app->sys.storage_str);
        draw_text(ui, ui->font_md, line, 110, 232, (SDL_Color){50, 62, 80, 255}, 0, 1020);
        draw_pill_button(ui, 110, 310, 320, 60, "Open Game Library",
                         point_in_rect(px, py, 110, 310, 320, 60), true);
    } else if (app->data_tab == 1) {
        snprintf(line, sizeof(line), "Local Avatar Profiles: %d   |   Active: %s",
                 app->profile_count, app->profiles[app->active_profile].name);
        draw_text(ui, ui->font_md, line, 110, 232, (SDL_Color){50, 62, 80, 255}, 0, 1020);
        draw_pill_button(ui, 110, 310, 320, 60, "Open Mii Channel",
                         point_in_rect(px, py, 110, 310, 320, 60), true);
    } else {
        snprintf(line, sizeof(line), "NAND Directory: %s   |   Status: %s",
                 app->nand_path, app->sys.nand_present ? "READY" : "Not Installed");
        draw_text(ui, ui->font_md, line, 110, 232, (SDL_Color){50, 62, 80, 255}, 0, 1020);
        draw_pill_button(ui, 110, 310, 320, 60, "Open NAND Loader",
                         point_in_rect(px, py, 110, 310, 320, 60), true);
    }
}

static void render_library(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Game Library (Wii & GameCube)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool h_rescan = point_in_rect(px, py, 980, 616, 236, 60);
    draw_pill_button(ui, 980, 616, 236, 60, "Rescan USB", h_rescan, true);

    if (app->game_count == 0) {
        draw_text(ui, ui->font_md,
                  "No Wii or GameCube titles found yet.\n\n"
                  "Supported formats: .rvz, .wbfs, .iso, .gcm, .dol, .elf\n"
                  "Add files to /var/lib/cafeos/games or plug in a USB drive under /media.",
                  640, 240, (SDL_Color){92, 104, 122, 255}, 1, 900);
        return;
    }

    for (int i = 0; i < 6 && (app->library_scroll + i) < app->game_count; i++) {
        int gi = app->library_scroll + i;
        int ry = 132 + i * 70;
        bool hov = point_in_rect(px, py, 96, ry, 1088, 58) || (app->library_selected == gi);
        set_col(ui->r, hov ? 228 : 242, hov ? 245 : 246, 255, 255);
        fill_rounded_rect(ui->r, 96, ry, 1088, 58, 14);
        set_col(ui->r, hov ? 24 : 185, hov ? 176 : 196, hov ? 255 : 212, 255);
        draw_rounded_border(ui->r, 96, ry, 1088, 58, 14, hov ? 3 : 1);

        draw_text(ui, ui->font_md, app->games[gi].title, 120, ry + 15, (SDL_Color){42, 52, 68, 255}, 0, 740);
        char info[64];
        snprintf(info, sizeof(info), "%s  |  %u MB", app->games[gi].ext, app->games[gi].size_mb);
        draw_text(ui, ui->font_sm, info, 1156, ry + 18, (SDL_Color){98, 112, 130, 255}, 2, 0);
    }
}

static void render_profiles(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Mii Channel (Local Profiles)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    bool h_add = point_in_rect(px, py, 960, 616, 256, 60);
    draw_pill_button(ui, 960, 616, 256, 60, "+ New Mii", h_add, true);

    static const SDL_Color shirt_cols[] = {
        {42, 165, 245, 255}, {235, 85, 85, 255}, {65, 190, 120, 255},
        {242, 168, 45, 255}, {152, 105, 232, 255}
    };

    for (int i = 0; i < app->profile_count && i < 8; i++) {
        int col = i % 4;
        int row = i / 4;
        int x = 104 + col * 276;
        int y = 148 + row * 204;
        bool active = (i == app->active_profile);
        bool hov = point_in_rect(px, py, x, y, 244, 176);

        set_col(ui->r, active ? 228 : 246, active ? 246 : 248, 255, 255);
        fill_rounded_rect(ui->r, x, y, 244, 176, 18);
        set_col(ui->r, (hov || active) ? 24 : 185, (hov || active) ? 176 : 196, (hov || active) ? 255 : 212, 255);
        draw_rounded_border(ui->r, x, y, 244, 176, 18, (hov || active) ? 3 : 2);

        SDL_Color sc = shirt_cols[app->profiles[i].color_idx % 5];
        set_col(ui->r, sc.r, sc.g, sc.b, 255);
        fill_circle(ui->r, x + 122, y + 60, 24);
        fill_rounded_rect(ui->r, x + 90, y + 88, 64, 34, 14);
        draw_text(ui, ui->font_md, app->profiles[i].name, x + 122, y + 132,
                  (SDL_Color){45, 55, 72, 255}, 1, 0);
    }
}

static void render_photo(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Photo Channel (Media & Screenshots)");
    draw_text(ui, ui->font_md,
              "Photo Channel Gallery\n\n"
              "Place PNG or JPEG images inside /var/lib/cafeos/media or plug in an SD/USB drive\n"
              "to view photos and console screenshots.",
              640, 260, (SDL_Color){84, 98, 118, 255}, 1, 900);
}

static void render_wiimote(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Wiimote & Controller Sync");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    draw_text(ui, ui->font_md, "Bluetooth Adapter Status:", 110, 142, (SDL_Color){50, 62, 80, 255}, 0, 0);
    draw_text(ui, ui->font_sm, app->sys.bt_status, 110, 178, (SDL_Color){92, 108, 128, 255}, 0, 1020);

    for (int p = 0; p < 4; p++) {
        int x = 110 + p * 270;
        int y = 236;
        set_col(ui->r, 240, 244, 250, 255);
        fill_rounded_rect(ui->r, x, y, 244, 146, 16);
        set_col(ui->r, p == 0 ? 24 : 185, p == 0 ? 176 : 196, p == 0 ? 255 : 212, 255);
        draw_rounded_border(ui->r, x, y, 244, 146, 16, p == 0 ? 3 : 1);

        char pl[32];
        snprintf(pl, sizeof(pl), "Player %d", p + 1);
        draw_text(ui, ui->font_md, pl, x + 122, y + 26, (SDL_Color){45, 58, 76, 255}, 1, 0);
        draw_text(ui, ui->font_sm, p == 0 ? "Pointer / Active" : "Standby",
                  x + 122, y + 86, (SDL_Color){100, 114, 132, 255}, 1, 0);
    }

    bool h_pair = point_in_rect(px, py, 110, 434, 340, 64);
    bool h_pt = point_in_rect(px, py, 480, 434, 400, 64);
    draw_pill_button(ui, 110, 434, 340, 64, "Scan & Pair Wiimote", h_pair, true);
    draw_pill_button(ui, 480, 434, 400, 64,
                     app->bt_passthrough ? "BT Passthrough: ON" : "BT Passthrough: OFF",
                     h_pt, false);
}

static void render_nand(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "BYO-NAND & vWii Loader (nn_cmpt)");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    draw_text(ui, ui->font_md,
              "CafeOS ships 100% clean-room with zero copyrighted Nintendo files.\n"
              "If you own a real Wii, copy your own BootMii/Dolphin NAND dump to:\n"
              "    /var/lib/cafeos/nand\n",
              110, 148, (SDL_Color){52, 64, 82, 255}, 0, 1040);

    char st[128];
    snprintf(st, sizeof(st), "Detected User NAND: %s",
             app->sys.nand_present ? "READY (/var/lib/cafeos/nand/sys/uid.sys found)" : "Not installed");
    draw_text(ui, ui->font_md, st, 110, 310,
              app->sys.nand_present ? (SDL_Color){35, 148, 82, 255} : (SDL_Color){175, 86, 62, 255},
              0, 1040);

    bool h_boot = point_in_rect(px, py, 110, 410, 360, 66);
    bool h_ipc = point_in_rect(px, py, 500, 410, 360, 66);
    draw_pill_button(ui, 110, 410, 360, 66, "Boot User NAND Menu", h_boot, app->sys.nand_present);
    draw_pill_button(ui, 500, 410, 360, 66, "Open CafeOS IPC Monitor", h_ipc, false);
}

static void render_messages(UIContext *ui, const AppState *app) {
    draw_wii_background(ui);
    /* Calendar paper tint */
    set_col(ui->r, 224, 234, 245, 255);
    SDL_Rect bg = {0, 0, LOGICAL_W, 560};
    SDL_RenderFillRect(ui->r, &bg);

    /* Subtle calendar grid lines */
    set_col(ui->r, 206, 218, 232, 255);
    for (int gx = 80; gx < LOGICAL_W; gx += 120) SDL_RenderDrawLine(ui->r, gx, 80, gx, 540);
    for (int gy = 100; gy < 540; gy += 88) SDL_RenderDrawLine(ui->r, 60, gy, LOGICAL_W - 60, gy);

    draw_text(ui, ui->font_xl, "Wii Message Board", 80, 26, (SDL_Color){78, 92, 114, 255}, 0, 0);

    /* Today's Play History Memo on left */
    set_col(ui->r, 252, 250, 238, 255);
    fill_rounded_rect(ui->r, 80, 106, 380, 404, 18);
    set_col(ui->r, 198, 192, 168, 255);
    draw_rounded_border(ui->r, 80, 106, 380, 404, 18, 2);
    draw_text(ui, ui->font_md, "Today's Play History", 270, 128, (SDL_Color){98, 86, 64, 255}, 1, 0);
    char memo[160];
    snprintf(memo, sizeof(memo), "Console: %s\nActive Mii: %s\nTitles Found: %d\nMCP IPC: %s",
             app->console_name,
             app->profiles[app->active_profile].name,
             app->game_count,
             app->cafe_ipc.connected ? "ONLINE" : "LOCAL");
    draw_text(ui, ui->font_sm, memo, 110, 196, (SDL_Color){106, 98, 82, 255}, 0, 320);

    /* Mail cards on right */
    for (int i = 0; i < 5 && (app->messages_scroll + i) < app->message_count; i++) {
        int mi = app->messages_scroll + i;
        int ry = 106 + i * 82;
        set_col(ui->r, 250, 252, 255, 255);
        fill_rounded_rect(ui->r, 490, ry, 710, 68, 14);
        set_col(ui->r, 130, 194, 238, 255);
        draw_rounded_border(ui->r, 490, ry, 710, 68, 14, 2);
        draw_text(ui, ui->font_xs, app->messages[mi].date_str, 512, ry + 10,
                  (SDL_Color){40, 138, 210, 255}, 0, 0);
        draw_text(ui, ui->font_sm, app->messages[mi].text, 512, ry + 32,
                  (SDL_Color){52, 62, 78, 255}, 0, 670);
    }

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    set_col(ui->r, 212, 218, 226, 255);
    SDL_Rect bot = {0, 560, LOGICAL_W, 160};
    SDL_RenderFillRect(ui->r, &bot);
    set_col(ui->r, 64, 194, 248, 255);
    SDL_Rect brim = {0, 560, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &brim);
    draw_pill_button(ui, 72, 608, 220, 64, "Wii Menu",
                     point_in_rect(px, py, 72, 608, 220, 64), false);
}

static void render_setup(UIContext *ui, const AppState *app) {
    render_subscreen_frame(ui, app, "Wii Initial Setup Wizard");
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
    render_subscreen_frame(ui, app, "Wii System Settings");
    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;

    /* Page 0 / Page 1 2x2 Glossy Wii Settings Tile Selector */
    if (app->settings_tab < 0) {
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
            int col = i % 2, row = i / 2;
            int tx = 136 + col * 524;
            int ty = 152 + row * 196;
            bool hov = point_in_rect(px, py, tx, ty, 484, 158);
            set_col(ui->r, 172, 182, 196, 110);
            fill_rounded_rect(ui->r, tx + 3, ty + 5, 484, 158, 20);
            set_col(ui->r, hov ? 242 : 252, hov ? 250 : 254, 255, 255);
            fill_rounded_rect(ui->r, tx, ty, 484, 158, 20);
            set_col(ui->r, hov ? 40 : 128, hov ? 188 : 196, 248, 255);
            draw_rounded_border(ui->r, tx, ty, 484, 158, 20, hov ? 4 : 2);
            draw_text(ui, ui->font_lg, labels[base + i], tx + 242, ty + 42,
                      (SDL_Color){56, 68, 86, 255}, 1, 0);
            draw_text(ui, ui->font_sm, subs[base + i], tx + 242, ty + 96,
                      (SDL_Color){106, 122, 142, 255}, 1, 0);
        }

        if (app->settings_page > 0 && ui->assets.arrow_left) {
            draw_tex_centered(ui->r, ui->assets.arrow_left, 94, 330, 38, 70);
        }
        if (app->settings_page < 1 && ui->assets.arrow_right) {
            draw_tex_centered(ui->r, ui->assets.arrow_right, 1186, 330, 38, 70);
        }
        char pinfo[32];
        snprintf(pinfo, sizeof(pinfo), "Page %d / 2", app->settings_page + 1);
        draw_text(ui, ui->font_sm, pinfo, 1180, 636, (SDL_Color){92, 106, 126, 255}, 2, 0);
        return;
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
            draw_pill_button(ui, 110, 206, 140, 54, "Vol -",
                             point_in_rect(px, py, 110, 206, 140, 54), false);
            draw_pill_button(ui, 270, 206, 140, 54, "Vol +",
                             point_in_rect(px, py, 270, 206, 140, 54), true);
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

static void render_home_menu(UIContext *ui, const AppState *app) {
    /* Translucent-style Wii HOME Menu overlay */
    set_col(ui->r, 24, 30, 40, 255);
    SDL_RenderClear(ui->r);

    /* Top dark header strip */
    set_col(ui->r, 14, 18, 26, 255);
    SDL_Rect top = {0, 0, LOGICAL_W, 96};
    SDL_RenderFillRect(ui->r, &top);
    set_col(ui->r, 42, 182, 252, 255);
    SDL_Rect top_rim = {0, 96, LOGICAL_W, 3};
    SDL_RenderFillRect(ui->r, &top_rim);

    draw_text(ui, ui->font_xl, "HOME Menu", 72, 24, (SDL_Color){255, 255, 255, 255}, 0, 0);
    char badge[96];
    snprintf(badge, sizeof(badge), "PFID 5 (COS-HBM)  |  Foreground: PFID %d  |  MCP: %s",
             app->cafe_ipc.active_pfid > 0 ? app->cafe_ipc.active_pfid : 2,
             app->cafe_ipc.connected ? "ONLINE" : "LOCAL");
    draw_text(ui, ui->font_sm, badge, 960, 38, (SDL_Color){135, 212, 255, 255}, 2, 0);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    draw_pill_button(ui, 1000, 20, 220, 56, "Close",
                     point_in_rect(px, py, 1000, 20, 220, 56), false);

    /* Central glossy Wii HOME buttons */
    draw_pill_button(ui, 160, 178, 430, 74, "Resume",
                     point_in_rect(px, py, 160, 178, 430, 74), true);
    draw_pill_button(ui, 690, 178, 430, 74, "Controller / Wiimote Sync",
                     point_in_rect(px, py, 690, 178, 430, 74), false);
    draw_pill_button(ui, 160, 294, 430, 74, "Cafe OS RAMPID / IPC Monitor",
                     point_in_rect(px, py, 160, 294, 430, 74), false);
    draw_pill_button(ui, 690, 294, 430, 74, "Test Error Display (PFID 6)",
                     point_in_rect(px, py, 690, 294, 430, 74), false);
    draw_pill_button(ui, 160, 410, 430, 74, "Wii Menu (PFID 2)",
                     point_in_rect(px, py, 160, 410, 430, 74), false);
    draw_pill_button(ui, 690, 410, 430, 74, "Power Options",
                     point_in_rect(px, py, 690, 410, 430, 74), false);

    /* Bottom dark bar with P1-P4 Wiimote Battery Indicators */
    set_col(ui->r, 14, 18, 26, 255);
    SDL_Rect bot = {0, 578, LOGICAL_W, 142};
    SDL_RenderFillRect(ui->r, &bot);
    set_col(ui->r, 58, 72, 92, 255);
    SDL_Rect bot_rim = {0, 578, LOGICAL_W, 2};
    SDL_RenderFillRect(ui->r, &bot_rim);

    for (int p = 0; p < 4; p++) {
        int bx = 130 + p * 276;
        int by = 618;
        set_col(ui->r, 28, 36, 48, 255);
        fill_rounded_rect(ui->r, bx, by, 210, 58, 12);
        set_col(ui->r, p == 0 ? 42 : 74, p == 0 ? 182 : 86, p == 0 ? 252 : 104, 255);
        draw_rounded_border(ui->r, bx, by, 210, 58, 12, 2);

        char pl[16];
        snprintf(pl, sizeof(pl), "P%d", p + 1);
        draw_text(ui, ui->font_md, pl, bx + 26, by + 16,
                  p == 0 ? (SDL_Color){125, 212, 255, 255} : (SDL_Color){130, 140, 156, 255}, 0, 0);
        for (int b = 0; b < 4; b++) {
            set_col(ui->r, p == 0 ? 42 : 76, p == 0 ? 188 : 86, p == 0 ? 255 : 98, 255);
            SDL_Rect bar = {bx + 86 + b * 22, by + 18, 16, 22};
            SDL_RenderFillRect(ui->r, &bar);
        }
    }
}

static void render_error_display(UIContext *ui, const AppState *app) {
    set_col(ui->r, 18, 20, 26, 255);
    SDL_RenderClear(ui->r);

    set_col(ui->r, 34, 38, 48, 255);
    fill_rounded_rect(ui->r, 160, 100, 960, 520, 22);
    set_col(ui->r, 224, 72, 72, 255);
    draw_rounded_border(ui->r, 160, 100, 960, 520, 22, 3);

    char hdr[96];
    snprintf(hdr, sizeof(hdr), "Error-Code: %s  (PFID 6 / COS-ERROR)", app->error_code);
    draw_text(ui, ui->font_md, hdr, 640, 138, (SDL_Color){255, 130, 130, 255}, 1, 0);
    draw_text(ui, ui->font_lg, app->error_title, 640, 194, (SDL_Color){255, 255, 255, 255}, 1, 860);
    draw_text(ui, ui->font_md, app->error_body, 640, 286, (SDL_Color){215, 222, 232, 255}, 1, 860);

    int px = (int)app->pointer_x;
    int py = (int)app->pointer_y;
    draw_pill_button(ui, 490, 510, 300, 68, "OK (Wii Menu)",
                     point_in_rect(px, py, 490, 510, 300, 68), true);
}

void ui_render(UIContext *ui, const AppState *app, uint32_t ticks) {
    switch (app->screen) {
        case SCREEN_HEALTH:         render_health(ui, ticks); break;
        case SCREEN_GRID:           render_grid(ui, app, ticks); break;
        case SCREEN_CHANNEL_PREVIEW: render_channel_preview(ui, app, ticks); break;
        case SCREEN_WII_OPTIONS:    render_wii_options(ui, app); break;
        case SCREEN_DATA_MGMT:      render_data_mgmt(ui, app); break;
        case SCREEN_LIBRARY:        render_library(ui, app); break;
        case SCREEN_MII_PROFILES:   render_profiles(ui, app); break;
        case SCREEN_PHOTO:          render_photo(ui, app); break;
        case SCREEN_WIIMOTE:        render_wiimote(ui, app); break;
        case SCREEN_NAND:           render_nand(ui, app); break;
        case SCREEN_SETTINGS:       render_settings(ui, app); break;
        case SCREEN_SETUP:          render_setup(ui, app); break;
        case SCREEN_MESSAGES:       render_messages(ui, app); break;
        case SCREEN_HOME_MENU:      render_home_menu(ui, app); break;
        case SCREEN_ERROR_DISPLAY:  render_error_display(ui, app); break;
    }

    if (app->transition_alpha > 0.01f) {
        Uint8 a = (Uint8)(app->transition_alpha * 180.0f);
        set_col(ui->r, 255, 255, 255, a);
        SDL_Rect full = {0, 0, LOGICAL_W, LOGICAL_H};
        SDL_RenderFillRect(ui->r, &full);
    }

    if (app->toast_msg[0] && ticks < app->toast_until) {
        set_col(ui->r, 24, 34, 48, 225);
        fill_rounded_rect(ui->r, 340, 22, 600, 44, 22);
        set_col(ui->r, 48, 182, 255, 255);
        draw_rounded_border(ui->r, 340, 22, 600, 44, 22, 2);
        draw_text(ui, ui->font_sm, app->toast_msg, 640, 34, (SDL_Color){255, 255, 255, 255}, 1, 0);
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
        } else if (point_in_rect(x, y, 206, 592, 54, 48)) {
            new_hover = 102;
        } else if (app->current_page > 0 && point_in_circle(x, y, BTN_PREV_CX, BTN_PREV_CY, BTN_ARROW_R)) {
            new_hover = 103;
        } else if (app->current_page < MAX_PAGES - 1 && point_in_circle(x, y, BTN_NEXT_CX, BTN_NEXT_CY, BTN_ARROW_R)) {
            new_hover = 104;
        } else if (point_in_rect(x, y, 1012, 596, 74, 42)) {
            new_hover = 105;
        }
    }
    if (new_hover != app->hover_id && new_hover >= 0) {
        audio_play_sfx(SFX_HOVER);
    }
    app->hover_id = new_hover;
}

static void open_channel_action(AppState *app, const ChannelSlot *ch) {
    switch (ch->type) {
        case CHAN_DISC:
            if (ch->game_index >= 0 && ch->game_index < app->game_count) {
                sys_launch_game(app, &app->games[ch->game_index]);
            } else {
                app->screen = SCREEN_LIBRARY;
            }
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
                audio_play_sfx(SFX_ZOOM);
                app->transition_alpha = 0.7f;
                app->preview_channel = idx;
                app->screen = SCREEN_CHANNEL_PREVIEW;
            }
            return;
        }
        if (app->current_page > 0 && point_in_circle(x, y, BTN_PREV_CX, BTN_PREV_CY, BTN_ARROW_R)) {
            audio_play_sfx(SFX_PAGE_FLIP);
            app->current_page--;
            return;
        }
        if (app->current_page < MAX_PAGES - 1 && point_in_circle(x, y, BTN_NEXT_CX, BTN_NEXT_CY, BTN_ARROW_R)) {
            audio_play_sfx(SFX_PAGE_FLIP);
            app->current_page++;
            return;
        }
        if (point_in_circle(x, y, BTN_WII_CX, BTN_WII_CY, BTN_WII_R)) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.7f;
            app->screen = SCREEN_WII_OPTIONS;
            return;
        }
        if (point_in_circle(x, y, BTN_MAIL_CX, BTN_MAIL_CY, BTN_MAIL_R)) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.7f;
            sys_refresh_status(app);
            app->screen = SCREEN_MESSAGES;
            return;
        }
        if (point_in_rect(x, y, 206, 592, 54, 48)) {
            audio_play_sfx(SFX_SELECT);
            sys_scan_games(app);
            app->screen = SCREEN_LIBRARY;
            return;
        }
        if (point_in_rect(x, y, 1012, 596, 74, 42)) {
            audio_play_sfx(SFX_SELECT);
            app->prev_screen = SCREEN_GRID;
            cafe_ipc_switch_fg(5);
            cafe_ipc_refresh(&app->cafe_ipc);
            app->screen = SCREEN_HOME_MENU;
            return;
        }
        return;
    }

    if (app->screen == SCREEN_CHANNEL_PREVIEW) {
        if (point_in_rect(x, y, 270, 574, 290, 84)) {
            audio_play_sfx(SFX_BACK);
            app->transition_alpha = 0.6f;
            app->screen = SCREEN_GRID;
            return;
        }
        if (point_in_rect(x, y, 720, 574, 290, 84)) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.6f;
            open_channel_action(app, &app->channels[app->preview_channel]);
            return;
        }
        if (point_in_circle(x, y, 64, 280, 36)) {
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
        if (point_in_circle(x, y, 1216, 280, 36)) {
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
        if (point_in_circle(x, y, 400, 336, 142)) {
            audio_play_sfx(SFX_SELECT);
            sys_refresh_status(app);
            app->data_tab = 0;
            app->screen = SCREEN_DATA_MGMT;
            return;
        }
        if (point_in_circle(x, y, 880, 336, 142)) {
            audio_play_sfx(SFX_SELECT);
            sys_refresh_status(app);
            app->settings_page = 0;
            app->settings_tab = -1;
            app->screen = SCREEN_SETTINGS;
            return;
        }
        if (point_in_rect(x, y, 72, 622, 210, 62)) {
            audio_play_sfx(SFX_BACK);
            app->screen = SCREEN_GRID;
            return;
        }
        return;
    }

    if (app->screen == SCREEN_MESSAGES) {
        if (point_in_rect(x, y, 72, 608, 220, 64)) {
            audio_play_sfx(SFX_BACK);
            app->screen = SCREEN_GRID;
        }
        return;
    }

    if (app->screen == SCREEN_HOME_MENU) {
        if (point_in_rect(x, y, 1000, 20, 220, 56) || point_in_rect(x, y, 160, 178, 430, 74)) {
            audio_play_sfx(SFX_BACK);
            cafe_ipc_switch_fg(2);
            app->screen = (app->prev_screen == SCREEN_HOME_MENU) ? SCREEN_GRID : app->prev_screen;
            return;
        }
        if (point_in_rect(x, y, 690, 178, 430, 74)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            sys_refresh_status(app);
            app->screen = SCREEN_WIIMOTE;
            return;
        }
        if (point_in_rect(x, y, 160, 294, 430, 74)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->settings_tab = 0;
            sys_refresh_status(app);
            app->screen = SCREEN_SETTINGS;
            return;
        }
        if (point_in_rect(x, y, 690, 294, 430, 74)) {
            audio_play_sfx(SFX_ERROR);
            state_show_error(app, "150-9001", "OSFatal / erreula Diagnostic Test",
                             "Simulated Cafe OS Error Display (PFID 6 / RAMPID 6).\n"
                             "Select OK to restore PFID 2 (System Menu).");
            return;
        }
        if (point_in_rect(x, y, 160, 410, 430, 74)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->screen = SCREEN_GRID;
            return;
        }
        if (point_in_rect(x, y, 690, 410, 430, 74)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->settings_tab = 5;
            sys_refresh_status(app);
            app->screen = SCREEN_SETTINGS;
            return;
        }
        return;
    }

    if (app->screen == SCREEN_ERROR_DISPLAY) {
        if (point_in_rect(x, y, 490, 510, 300, 68)) {
            audio_play_sfx(SFX_SELECT);
            cafe_ipc_switch_fg(2);
            app->screen = SCREEN_GRID;
        }
        return;
    }

    /* Common Back button on sub-screens */
    if (point_in_rect(x, y, 64, 616, 200, 60)) {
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
        for (int t = 0; t < 3; t++) {
            int tx = 110 + t * 350;
            if (point_in_rect(x, y, tx, 136, 310, 52)) {
                audio_play_sfx(SFX_SELECT);
                app->data_tab = t;
                return;
            }
        }
        if (point_in_rect(x, y, 110, 310, 320, 60)) {
            audio_play_sfx(SFX_SELECT);
            if (app->data_tab == 0) { sys_scan_games(app); app->screen = SCREEN_LIBRARY; }
            else if (app->data_tab == 1) app->screen = SCREEN_MII_PROFILES;
            else app->screen = SCREEN_NAND;
        }
        return;
    }

    if (app->screen == SCREEN_LIBRARY) {
        if (point_in_rect(x, y, 980, 616, 236, 60)) {
            audio_play_sfx(SFX_SELECT);
            sys_scan_games(app);
            state_set_toast(app, "Game library refreshed", 2000);
            return;
        }
        for (int i = 0; i < 6 && (app->library_scroll + i) < app->game_count; i++) {
            int ry = 132 + i * 70;
            if (point_in_rect(x, y, 96, ry, 1088, 58)) {
                audio_play_sfx(SFX_SELECT);
                sys_launch_game(app, &app->games[app->library_scroll + i]);
                return;
            }
        }
    } else if (app->screen == SCREEN_MII_PROFILES) {
        if (point_in_rect(x, y, 960, 616, 256, 60) && app->profile_count < MAX_PROFILES) {
            audio_play_sfx(SFX_SELECT);
            int idx = app->profile_count++;
            snprintf(app->profiles[idx].name, sizeof(app->profiles[idx].name), "Player %d", idx + 1);
            app->profiles[idx].color_idx = idx % 5;
            app->profiles[idx].style_idx = idx % 3;
            app->active_profile = idx;
            state_save_profiles(app);
            state_save_config(app);
            state_rebuild_channels(app);
            state_set_toast(app, "New Mii profile created", 2000);
            return;
        }
        for (int i = 0; i < app->profile_count && i < 8; i++) {
            int col = i % 4, row = i / 4;
            int px = 104 + col * 276, py = 148 + row * 204;
            if (point_in_rect(x, y, px, py, 244, 176)) {
                audio_play_sfx(SFX_SELECT);
                app->active_profile = i;
                state_save_config(app);
                state_rebuild_channels(app);
                state_set_toast(app, "Active Mii switched", 1800);
                return;
            }
        }
    } else if (app->screen == SCREEN_WIIMOTE) {
        if (point_in_rect(x, y, 110, 434, 340, 64)) {
            audio_play_sfx(SFX_SELECT);
            sys_bt_scan_pair(app);
            return;
        }
        if (point_in_rect(x, y, 480, 434, 400, 64)) {
            audio_play_sfx(SFX_SELECT);
            app->bt_passthrough = !app->bt_passthrough;
            state_save_config(app);
            state_rebuild_channels(app);
            return;
        }
    } else if (app->screen == SCREEN_NAND) {
        if (point_in_rect(x, y, 110, 410, 360, 66)) {
            audio_play_sfx(SFX_SELECT);
            sys_launch_nand(app);
            return;
        }
        if (point_in_rect(x, y, 500, 410, 360, 66)) {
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
                int col = i % 2, row = i / 2;
                int tx = 136 + col * 524, ty = 152 + row * 196;
                if (point_in_rect(x, y, tx, ty, 484, 158)) {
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
            if (app->settings_page > 0 && point_in_circle(x, y, 94, 330, 36)) {
                audio_play_sfx(SFX_PAGE_FLIP);
                app->settings_page = 0;
            } else if (app->settings_page < 1 && point_in_circle(x, y, 1186, 330, 36)) {
                audio_play_sfx(SFX_PAGE_FLIP);
                app->settings_page = 1;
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
