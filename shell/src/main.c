#include "audio.h"
#include "state.h"
#include "sys_backend.h"
#include "ui_render.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void begin_channel_zoom(AppState *app, int slot, int idx) {
    int col = slot % 4;
    int row = slot / 4;
    app->zoom_slot = slot;
    app->zoom_origin_x = (float)(108 + col * (256 + 14));
    app->zoom_origin_y = (float)(61 + row * (140 + 12));
    app->zoom_origin_w = 256.0f;
    app->zoom_origin_h = 140.0f;
    app->zoom_progress = 0.01f;
    app->zoom_opening = true;
    app->zoom_closing = false;
    app->preview_channel = idx;
    app->screen = SCREEN_CHANNEL_PREVIEW;
    audio_play_channel_jingle((int)app->channels[idx].type);
}

static void set_focus_pointer(AppState *app, int x, int y, bool play_sfx) {
    bool moved = (abs((int)app->pointer_x - x) > 4 || abs((int)app->pointer_y - y) > 4);
    app->pointer_x = (float)x;
    app->pointer_y = (float)y;
    app->pointer_visible = true;
    ui_handle_hover(app, x, y);
    if (play_sfx && moved) {
        audio_play_sfx(SFX_HOVER);
    }
}

static int find_point_idx(int x, int y, const int pts[][2], int n) {
    int best = 0;
    int best_d2 = 0x7fffffff;
    for (int i = 0; i < n; i++) {
        int dx = x - pts[i][0];
        int dy = y - pts[i][1];
        int d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

static void handle_key(AppState *app, SDL_Keycode sym) {
    if (app->screen == SCREEN_HEALTH) {
        if (sym == SDLK_RETURN || sym == SDLK_SPACE || sym == SDLK_a) {
            audio_play_sfx(SFX_BOOT);
            app->transition_alpha = 0.85f;
            cafe_ipc_switch_fg(2);
            app->screen = SCREEN_GRID;
        }
        return;
    }

    if (app->screen == SCREEN_SETUP && (app->setup_step == 0 || app->setup_step == 1)) {
        if (sym == SDLK_RETURN || sym == SDLK_SPACE || sym == SDLK_a) {
            ui_handle_click(app, 640, 360);
        }
        return;
    }

    if (app->screen != SCREEN_SETUP && (sym == SDLK_h || sym == SDLK_HOME || sym == SDLK_F1)) {
        if (app->screen == SCREEN_HOME_MENU) {
            audio_play_sfx(SFX_BACK);
            app->home_closing = true;
        } else {
            audio_play_sfx(SFX_SELECT);
            app->prev_screen = app->screen;
            app->home_anim = 0.01f;
            app->home_closing = false;
            cafe_ipc_switch_fg(5);
            cafe_ipc_refresh(&app->cafe_ipc);
            app->screen = SCREEN_HOME_MENU;
            set_focus_pointer(app, 353, 210, false);
        }
        return;
    }

    if (sym == SDLK_ESCAPE || sym == SDLK_BACKSPACE) {
        if (app->screen == SCREEN_SETUP) {
            if (app->setup_step == 7 && app->setup_kb_open) {
                size_t len = strlen(app->console_name);
                if (sym == SDLK_BACKSPACE && len > 0) {
                    app->console_name[len - 1] = '\0';
                    audio_play_sfx(SFX_BACK);
                } else if (sym == SDLK_ESCAPE) {
                    if (!app->console_name[0]) snprintf(app->console_name, sizeof(app->console_name), "Wii");
                    app->setup_kb_open = false;
                    audio_play_sfx(SFX_BACK);
                }
            } else if (app->setup_step == 6 && app->setup_widescreen_modal) {
                app->setup_widescreen_modal = false;
                audio_play_sfx(SFX_BACK);
            } else if (app->setup_step > 2) {
                app->setup_step--;
                audio_play_sfx(SFX_BACK);
            }
            return;
        }
        if (app->screen == SCREEN_HOME_MENU) {
            audio_play_sfx(SFX_BACK);
            app->home_closing = true;
        } else if (app->screen == SCREEN_CHANNEL_PREVIEW) {
            audio_play_sfx(SFX_BACK);
            audio_stop_channel_jingle();
            app->zoom_opening = false;
            app->zoom_closing = true;
        } else if (app->screen == SCREEN_SHOP) {
            audio_play_sfx(SFX_BACK);
            if (app->shop_view == 0 || app->shop_view == 1) app->screen = SCREEN_GRID;
            else if (app->shop_view == 4) app->shop_view = 2;
            else app->shop_view = 1;
        } else if (app->screen == SCREEN_SETTINGS && app->settings_tab >= 0) {
            audio_play_sfx(SFX_BACK);
            app->settings_tab = -1;
        } else if (app->screen == SCREEN_SETTINGS || app->screen == SCREEN_DATA_MGMT) {
            audio_play_sfx(SFX_BACK);
            app->screen = SCREEN_WII_OPTIONS;
        } else if (app->game_running && app->game_paused && app->screen != SCREEN_HOME_MENU) {
            audio_play_sfx(SFX_BACK);
            app->prev_screen = SCREEN_GRID;
            app->screen = SCREEN_HOME_MENU;
            app->home_anim = 1.0f;
            app->home_closing = false;
        } else if (app->screen != SCREEN_GRID) {
            audio_play_sfx(SFX_BACK);
            cafe_ipc_switch_fg(2);
            app->screen = SCREEN_GRID;
        }
        return;
    }

    /* Normalize WASD to directional navigation across ALL CafeOS menus */
    if (sym == SDLK_w) sym = SDLK_UP;
    else if (sym == SDLK_s) sym = SDLK_DOWN;
    else if (sym == SDLK_a) sym = SDLK_LEFT;
    else if (sym == SDLK_d) sym = SDLK_RIGHT;

    if (app->screen == SCREEN_GRID) {
        if (sym == SDLK_o) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.5f;
            app->screen = SCREEN_WII_OPTIONS;
            set_focus_pointer(app, 927, 351, false);
            return;
        }
        if (sym == SDLK_m) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.5f;
            sys_refresh_status(app);
            app->screen = SCREEN_MESSAGES;
            return;
        }
        if ((sym == SDLK_PAGEUP || sym == SDLK_q) && app->current_page > 0) {
            app->prev_page = app->current_page;
            app->current_page--;
            app->page_slide_t = 0.0f;
            app->page_slide_dir = -1;
            app->page_slide_x = -(float)LOGICAL_W;
            audio_play_sfx(SFX_PAGE_FLIP);
            return;
        }
        if ((sym == SDLK_PAGEDOWN || sym == SDLK_e) && app->current_page < MAX_PAGES - 1) {
            app->prev_page = app->current_page;
            app->current_page++;
            app->page_slide_t = 0.0f;
            app->page_slide_dir = 1;
            app->page_slide_x = (float)LOGICAL_W;
            audio_play_sfx(SFX_PAGE_FLIP);
            return;
        }
        if (sym == SDLK_RIGHT) {
            app->using_keyboard_focus = true;
            if (app->selected_slot < 0) app->selected_slot = 0;
            else if ((app->selected_slot % 4) == 3 && app->current_page < MAX_PAGES - 1) {
                app->prev_page = app->current_page;
                app->current_page++;
                app->page_slide_t = 0.0f;
                app->page_slide_dir = 1;
                app->page_slide_x = (float)LOGICAL_W;
                app->selected_slot -= 3;
                audio_play_sfx(SFX_PAGE_FLIP);
                return;
            } else if ((app->selected_slot % 4) < 3) {
                app->selected_slot++;
            }
            audio_play_sfx(SFX_HOVER);
        } else if (sym == SDLK_LEFT) {
            app->using_keyboard_focus = true;
            if (app->selected_slot < 0) app->selected_slot = 0;
            else if ((app->selected_slot % 4) == 0 && app->current_page > 0) {
                app->prev_page = app->current_page;
                app->current_page--;
                app->page_slide_t = 0.0f;
                app->page_slide_dir = -1;
                app->page_slide_x = -(float)LOGICAL_W;
                app->selected_slot += 3;
                audio_play_sfx(SFX_PAGE_FLIP);
                return;
            } else if ((app->selected_slot % 4) > 0) {
                app->selected_slot--;
            }
            audio_play_sfx(SFX_HOVER);
        } else if (sym == SDLK_DOWN) {
            app->using_keyboard_focus = true;
            if (app->selected_slot < 0) app->selected_slot = 0;
            else if (app->selected_slot < 8) app->selected_slot += 4;
            audio_play_sfx(SFX_HOVER);
        } else if (sym == SDLK_UP) {
            app->using_keyboard_focus = true;
            if (app->selected_slot < 0) app->selected_slot = 0;
            else if (app->selected_slot >= 4) app->selected_slot -= 4;
            audio_play_sfx(SFX_HOVER);
        } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            int slot = (app->selected_slot >= 0) ? app->selected_slot : 0;
            int idx = app->current_page * SLOTS_PER_PAGE + slot;
            if (app->channels[idx].type != CHAN_EMPTY) {
                audio_play_sfx(SFX_ZOOM);
                begin_channel_zoom(app, slot, idx);
            }
        }
    } else if (app->screen == SCREEN_CHANNEL_PREVIEW) {
        if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            ui_handle_click(app, 860, 622); /* Start */
        } else if (sym == SDLK_LEFT || sym == SDLK_PAGEUP || sym == SDLK_q) {
            ui_handle_click(app, 64, 280);
        } else if (sym == SDLK_RIGHT || sym == SDLK_PAGEDOWN || sym == SDLK_e) {
            ui_handle_click(app, 1216, 280);
        }
    } else if (app->screen == SCREEN_WII_OPTIONS) {
        if (sym == SDLK_LEFT) {
            set_focus_pointer(app, 352, 334, true);
        } else if (sym == SDLK_RIGHT) {
            set_focus_pointer(app, 928, 334, true);
        } else if (sym == SDLK_TAB) {
            int nx = (app->pointer_x < 640.0f) ? 928 : 352;
            set_focus_pointer(app, nx, 334, true);
        } else if (sym == SDLK_DOWN) {
            set_focus_pointer(app, 274, 641, true);
        } else if (sym == SDLK_UP) {
            set_focus_pointer(app, (app->pointer_x < 640.0f) ? 352 : 928, 334, true);
        } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            int tx = (app->pointer_y > 550.0f) ? 274 : ((app->pointer_x < 640.0f) ? 352 : 928);
            int ty = (app->pointer_y > 550.0f) ? 641 : 334;
            ui_handle_click(app, tx, ty);
        }
    } else if (app->screen == SCREEN_DATA_MGMT) {
        static const int card_cx[3] = {264, 640, 1016};
        if (sym == SDLK_LEFT && app->data_tab > 0) {
            app->data_tab--;
            set_focus_pointer(app, card_cx[app->data_tab], 292, true);
        } else if (sym == SDLK_RIGHT && app->data_tab < 2) {
            app->data_tab++;
            set_focus_pointer(app, card_cx[app->data_tab], 292, true);
        } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            int tab = (app->data_tab >= 0 && app->data_tab < 3) ? app->data_tab : 0;
            ui_handle_click(app, card_cx[tab], 292);
        }
    } else if (app->screen == SCREEN_LIBRARY) {
        if (sym == SDLK_r) {
            ui_handle_click(app, 1064, 641);
            return;
        }
        if (app->game_count <= 0) return;
        if (app->library_selected >= app->game_count) app->library_selected = app->game_count - 1;
        if (app->library_selected < 0) app->library_selected = 0;

        if (sym == SDLK_DOWN && app->library_selected < app->game_count - 1) {
            app->library_selected++;
            if (app->library_selected >= app->library_scroll + 4) {
                app->library_scroll = app->library_selected - 3;
            }
            int row = app->library_selected - app->library_scroll;
            set_focus_pointer(app, 640, 114 + row * 112 + 50, true);
        } else if (sym == SDLK_UP && app->library_selected > 0) {
            app->library_selected--;
            if (app->library_selected < app->library_scroll) {
                app->library_scroll = app->library_selected;
            }
            int row = app->library_selected - app->library_scroll;
            set_focus_pointer(app, 640, 114 + row * 112 + 50, true);
        } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            if (app->library_selected < app->library_scroll) app->library_scroll = app->library_selected;
            if (app->library_selected >= app->library_scroll + 4) app->library_scroll = app->library_selected - 3;
            int row = app->library_selected - app->library_scroll;
            ui_handle_click(app, 640, 114 + row * 112 + 50);
        }
    } else if (app->screen == SCREEN_SHOP) {
        if (app->shop_view == 0) {
            static const int pts0[3][2] = {{640, 496}, {274, 650}, {1006, 650}};
            int cur = find_point_idx((int)app->pointer_x, (int)app->pointer_y, pts0, 3);
            if (sym == SDLK_UP) set_focus_pointer(app, 640, 496, true);
            else if (sym == SDLK_DOWN || sym == SDLK_LEFT || sym == SDLK_RIGHT || sym == SDLK_TAB) {
                cur = (sym == SDLK_LEFT) ? 1 : (sym == SDLK_RIGHT ? 2 : (cur + 1) % 3);
                set_focus_pointer(app, pts0[cur][0], pts0[cur][1], true);
            } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
                ui_handle_click(app, pts0[cur][0], pts0[cur][1]);
            }
        } else if (app->shop_view == 1) {
            static const int pts1[4][2] = {{378, 222}, {902, 222}, {378, 406}, {902, 406}};
            int cur = find_point_idx((int)app->pointer_x, (int)app->pointer_y, pts1, 4);
            if (sym == SDLK_RIGHT) cur = (cur % 2 == 0) ? cur + 1 : cur;
            else if (sym == SDLK_LEFT) cur = (cur % 2 == 1) ? cur - 1 : cur;
            else if (sym == SDLK_DOWN) cur = (cur < 2) ? cur + 2 : cur;
            else if (sym == SDLK_UP) cur = (cur >= 2) ? cur - 2 : cur;
            else if (sym == SDLK_TAB) cur = (cur + 1) % 4;
            if (sym == SDLK_RETURN || sym == SDLK_SPACE) ui_handle_click(app, pts1[cur][0], pts1[cur][1]);
            else set_focus_pointer(app, pts1[cur][0], pts1[cur][1], true);
        } else if (app->shop_view == 2 || app->shop_view == 3 || app->shop_view == 6) {
            static const int pts2[6][2] = {
                {256, 237}, {640, 237}, {1024, 237},
                {256, 449}, {640, 449}, {1024, 449}
            };
            int cur = find_point_idx((int)app->pointer_x, (int)app->pointer_y, pts2, 6);
            if (sym == SDLK_RIGHT && (cur % 3) < 2) cur++;
            else if (sym == SDLK_LEFT && (cur % 3) > 0) cur--;
            else if (sym == SDLK_DOWN && cur < 3) cur += 3;
            else if (sym == SDLK_UP && cur >= 3) cur -= 3;
            else if (sym == SDLK_TAB) cur = (cur + 1) % 6;
            if (sym == SDLK_RETURN || sym == SDLK_SPACE) ui_handle_click(app, pts2[cur][0], pts2[cur][1]);
            else set_focus_pointer(app, pts2[cur][0], pts2[cur][1], true);
        } else if (app->shop_view == 4) {
            if (sym == SDLK_RETURN || sym == SDLK_SPACE) ui_handle_click(app, 640, 478);
        } else if (app->shop_view == 5) {
            int cur = (app->pointer_x > 640.0f) ? 1 : 0;
            if (sym == SDLK_LEFT) set_focus_pointer(app, 415, 320, true);
            else if (sym == SDLK_RIGHT) set_focus_pointer(app, 865, 320, true);
            else if (sym == SDLK_RETURN || sym == SDLK_SPACE) ui_handle_click(app, cur ? 865 : 415, 320);
        }
    } else if (app->screen == SCREEN_SHOP_APP) {
        if (app->shop_app_id == 2) {
            int cur = (app->pointer_x > 640.0f) ? 1 : 0;
            if (sym == SDLK_LEFT) set_focus_pointer(app, 370, 360, true);
            else if (sym == SDLK_RIGHT) set_focus_pointer(app, 910, 360, true);
            else if (sym == SDLK_RETURN || sym == SDLK_SPACE) ui_handle_click(app, cur ? 910 : 370, 360);
        } else if (app->shop_app_id == 5 && (sym == SDLK_RETURN || sym == SDLK_SPACE)) {
            ui_handle_click(app, 640, 421);
        }
    } else if (app->screen == SCREEN_SETTINGS) {
        if (app->settings_tab < 0) {
            static const int rows[4][2] = {{640, 168}, {640, 280}, {640, 392}, {640, 504}};
            int cur = find_point_idx((int)app->pointer_x, (int)app->pointer_y, rows, 4);
            if (sym == SDLK_UP && cur > 0) {
                set_focus_pointer(app, rows[cur - 1][0], rows[cur - 1][1], true);
            } else if (sym == SDLK_DOWN && cur < 3) {
                set_focus_pointer(app, rows[cur + 1][0], rows[cur + 1][1], true);
            } else if ((sym == SDLK_LEFT || sym == SDLK_PAGEUP) && app->settings_page > 0) {
                audio_play_sfx(SFX_PAGE_FLIP);
                app->prev_settings_page = app->settings_page;
                app->settings_page = 0;
                app->settings_slide_t = 0.0f;
                app->settings_slide_dir = -1;
                app->settings_slide_x = -(float)LOGICAL_W;
            } else if ((sym == SDLK_RIGHT || sym == SDLK_PAGEDOWN) && app->settings_page < 1) {
                audio_play_sfx(SFX_PAGE_FLIP);
                app->prev_settings_page = app->settings_page;
                app->settings_page = 1;
                app->settings_slide_t = 0.0f;
                app->settings_slide_dir = 1;
                app->settings_slide_x = (float)LOGICAL_W;
            } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
                ui_handle_click(app, rows[cur][0], rows[cur][1]);
            }
        } else {
            static const int tab1_pts[1][2] = {{230, 251}};
            static const int tab2_pts[6][2] = {
                {180, 233}, {340, 233}, {260, 314}, {590, 314}, {280, 400}, {710, 400}
            };
            static const int tab3_pts[2][2] = {{270, 270}, {650, 270}};
            static const int tab5_pts[2][2] = {{240, 292}, {540, 292}};
            const int (*pts)[2] = NULL;
            int npts = 0;
            if (app->settings_tab == 1) { pts = tab1_pts; npts = 1; }
            else if (app->settings_tab == 2) { pts = tab2_pts; npts = 6; }
            else if (app->settings_tab == 3) { pts = tab3_pts; npts = 2; }
            else if (app->settings_tab == 5) { pts = tab5_pts; npts = 2; }

            if (pts && npts > 0) {
                int cur = find_point_idx((int)app->pointer_x, (int)app->pointer_y, pts, npts);
                if (sym == SDLK_RIGHT || sym == SDLK_DOWN || sym == SDLK_TAB) {
                    cur = (cur + 1) % npts;
                    set_focus_pointer(app, pts[cur][0], pts[cur][1], true);
                } else if (sym == SDLK_LEFT || sym == SDLK_UP) {
                    cur = (cur + npts - 1) % npts;
                    set_focus_pointer(app, pts[cur][0], pts[cur][1], true);
                } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
                    ui_handle_click(app, pts[cur][0], pts[cur][1]);
                }
            }
        }
    } else if (app->screen == SCREEN_HOME_MENU) {
        static const int home_pts[5][2] = {
            {350, 233},  /* 0: Wii Menu */
            {930, 233},  /* 1: Reset */
            {640, 427},  /* 2: Operations Guide / Settings */
            {640, 650},  /* 3: Wii Remote Settings */
            {1116, 69}   /* 4: Close / Resume */
        };
        int cur = find_point_idx((int)app->pointer_x, (int)app->pointer_y, home_pts, 5);
        if (sym == SDLK_RIGHT || sym == SDLK_DOWN || sym == SDLK_TAB) {
            cur = (cur + 1) % 5;
            set_focus_pointer(app, home_pts[cur][0], home_pts[cur][1], true);
        } else if (sym == SDLK_LEFT || sym == SDLK_UP) {
            cur = (cur + 4) % 5;
            set_focus_pointer(app, home_pts[cur][0], home_pts[cur][1], true);
        } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            ui_handle_click(app, home_pts[cur][0], home_pts[cur][1]);
        }
    } else if (app->screen == SCREEN_SETUP) {
        if (app->setup_step == 0 || app->setup_step == 1) {
            if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
                ui_handle_click(app, 640, 360);
            }
            return;
        }
        if (app->setup_step == 7 && app->setup_kb_open) {
            if (sym == SDLK_RETURN) ui_handle_click(app, 1026, 647);
            return;
        }
        if (app->setup_step == 6 && app->setup_widescreen_modal) {
            if (sym == SDLK_RETURN || sym == SDLK_SPACE) ui_handle_click(app, 640, 495);
            return;
        }
        if (sym == SDLK_UP || sym == SDLK_LEFT) {
            if (app->setup_step == 2) { app->language_idx = (app->language_idx + 3) % 4; audio_play_sfx(SFX_HOVER); }
            else if (app->setup_step == 3) { app->sensor_bar_above = true; audio_play_sfx(SFX_HOVER); }
            else if (app->setup_step == 6) { app->widescreen_16_9 = false; audio_play_sfx(SFX_HOVER); }
            else if (app->setup_step == 8 && app->country_idx > 0) {
                app->country_idx--;
                if (app->country_idx < app->country_scroll) app->country_scroll = app->country_idx;
                audio_play_sfx(SFX_HOVER);
            }
        } else if (sym == SDLK_DOWN || sym == SDLK_RIGHT) {
            if (app->setup_step == 2) { app->language_idx = (app->language_idx + 1) % 4; audio_play_sfx(SFX_HOVER); }
            else if (app->setup_step == 3) { app->sensor_bar_above = false; audio_play_sfx(SFX_HOVER); }
            else if (app->setup_step == 6) { app->widescreen_16_9 = true; audio_play_sfx(SFX_HOVER); }
            else if (app->setup_step == 8 && app->country_idx < 11) {
                app->country_idx++;
                if (app->country_idx >= app->country_scroll + 5) app->country_scroll = app->country_idx - 4;
                audio_play_sfx(SFX_HOVER);
            }
        } else if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            if (app->setup_step == 9) ui_handle_click(app, 960, 643);
            else if (app->setup_step == 10) ui_handle_click(app, 640, 643);
            else ui_handle_click(app, 1033, 643);
        }
    } else if (app->screen == SCREEN_ERROR_DISPLAY) {
        if (sym == SDLK_RETURN || sym == SDLK_SPACE) {
            ui_handle_click(app, 640, 637);
        }
    }
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    fprintf(stderr, "CAFEOS_SHELL_STAGE: start\n"); fflush(stderr);
    SDL_SetHint("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR", "0");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint("SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD", "0");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "CAFEOS_SHELL_ERROR: SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    fprintf(stderr, "CAFEOS_SHELL_STAGE: sdl_init_ok\n"); fflush(stderr);

    Uint32 win_flags = SDL_WINDOW_SHOWN | SDL_WINDOW_BORDERLESS | SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_Window *win = SDL_CreateWindow("CafeOS Wii Edition",
                                       SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED,
                                       LOGICAL_W, LOGICAL_H,
                                       win_flags);
    if (!win) {
        win = SDL_CreateWindow("CafeOS Wii Edition",
                               SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED,
                               LOGICAL_W, LOGICAL_H,
                               SDL_WINDOW_SHOWN);
    }
    if (!win) {
        fprintf(stderr, "CAFEOS_SHELL_ERROR: SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    fprintf(stderr, "CAFEOS_SHELL_STAGE: window_ok\n"); fflush(stderr);

    const char *drv_hint = getenv("SDL_RENDER_DRIVER");
    SDL_Renderer *renderer = NULL;
    if (drv_hint && strcmp(drv_hint, "software") == 0) {
        renderer = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    } else {
        renderer = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer) {
            renderer = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        }
    }
    if (!renderer) {
        fprintf(stderr, "CAFEOS_SHELL_ERROR: SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderSetLogicalSize(renderer, LOGICAL_W, LOGICAL_H);
    SDL_ShowCursor(SDL_DISABLE);
    SDL_StartTextInput();
    sys_set_window(win);
    fprintf(stderr, "CAFEOS_SHELL_STAGE: renderer_ok\n"); fflush(stderr);

    UIContext *ui = ui_init(renderer);
    if (!ui) {
        fprintf(stderr, "CAFEOS_SHELL_ERROR: ui_init failed\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    fprintf(stderr, "CAFEOS_SHELL_STAGE: ui_ok\n"); fflush(stderr);

    audio_init();
    fprintf(stderr, "CAFEOS_SHELL_STAGE: audio_ok\n"); fflush(stderr);

    AppState app;
    state_init(&app);
    audio_set_ambient_enabled(app.ambient_sound);
    audio_set_sfx_enabled(app.sfx_sound);
    sys_scan_games(&app);
    sys_refresh_status(&app);
    fprintf(stderr, "CAFEOS_SHELL_STAGE: status_ok\n"); fflush(stderr);

    /* Open any attached game controllers */
    SDL_GameController *pad = NULL;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            break;
        }
    }
    sys_set_pad_ref(&pad);

    fprintf(stdout, "CAFEOS_SHELL_READY\n");
    fflush(stdout);
    fprintf(stderr, "CAFEOS_SHELL_READY\n");
    fflush(stderr);

    const char *force_native = getenv("CAFEOS_FORCE_NATIVE_SHELL");
    if (app.sys.nand_present && (!force_native || strcmp(force_native, "1") != 0)) {
        fprintf(stderr, "CAFEOS_AUTOBOOT_REAL_NAND\n");
        fflush(stderr);
        sys_launch_nand(&app);
    }

    Uint32 last_ticks = SDL_GetTicks();
    while (!app.should_quit) {
        if (app.game_running && !app.game_paused) {
            sys_game_poll(&app);
            last_ticks = SDL_GetTicks();
            continue;
        }
        Uint32 frame_start = SDL_GetTicks();
        bool pointer_moved = false;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    app.should_quit = true;
                    break;
                case SDL_WINDOWEVENT:
                    if (ev.window.event == SDL_WINDOWEVENT_ENTER ||
                        ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                        SDL_ShowCursor(SDL_DISABLE);
                    } else if (ev.window.event == SDL_WINDOWEVENT_RESIZED ||
                               ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                        SDL_RenderSetLogicalSize(renderer, LOGICAL_W, LOGICAL_H);
                        SDL_ShowCursor(SDL_DISABLE);
                    }
                    break;
                case SDL_MOUSEMOTION: {
                    float nx = (float)ev.motion.x;
                    float ny = (float)ev.motion.y;
                    if (nx < 0.0f) nx = 0.0f;
                    if (nx > (float)(LOGICAL_W - 1)) nx = (float)(LOGICAL_W - 1);
                    if (ny < 0.0f) ny = 0.0f;
                    if (ny > (float)(LOGICAL_H - 1)) ny = (float)(LOGICAL_H - 1);
                    app.pointer_x = nx;
                    app.pointer_y = ny;
                    app.pointer_visible = true;
                    app.using_keyboard_focus = false;
                    pointer_moved = true;
                    break;
                }
                case SDL_MOUSEBUTTONDOWN:
                    app.using_keyboard_focus = false;
                    if (ev.button.button == SDL_BUTTON_LEFT) {
                        app.pointer_down = true;
                        app.pointer_x = (float)ev.button.x;
                        app.pointer_y = (float)ev.button.y;
                        ui_handle_click(&app, ev.button.x, ev.button.y);
                    } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                        handle_key(&app, SDLK_ESCAPE);
                    } else if (ev.button.button == SDL_BUTTON_MIDDLE) {
                        handle_key(&app, SDLK_h);
                    }
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (ev.button.button == SDL_BUTTON_LEFT) {
                        app.pointer_down = false;
                    }
                    break;
                case SDL_TEXTINPUT:
                    if (app.screen == SCREEN_SETUP && app.setup_step == 7) {
                        size_t len = strlen(app.console_name);
                        char c0 = ev.text.text[0];
                        if (len < 16 && c0 >= 32 && c0 < 127) {
                            app.console_name[len] = c0;
                            app.console_name[len + 1] = '\0';
                            audio_play_sfx(SFX_KEY);
                        }
                    }
                    break;
                case SDL_KEYDOWN:
                    if (ev.key.keysym.sym == SDLK_F11) {
                        Uint32 fl = SDL_GetWindowFlags(win);
                        SDL_SetWindowFullscreen(win, (fl & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                        SDL_RenderSetLogicalSize(renderer, LOGICAL_W, LOGICAL_H);
                        break;
                    }
                    handle_key(&app, ev.key.keysym.sym);
                    break;
                case SDL_CONTROLLERDEVICEADDED:
                    if (!pad && SDL_IsGameController(ev.cdevice.which)) {
                        pad = SDL_GameControllerOpen(ev.cdevice.which);
                    }
                    break;
                case SDL_CONTROLLERDEVICEREMOVED:
                    if (pad) {
                        SDL_Joystick *joy = SDL_GameControllerGetJoystick(pad);
                        if (!joy || SDL_JoystickInstanceID(joy) == ev.cdevice.which) {
                            SDL_GameControllerClose(pad);
                            pad = NULL;
                            for (int i = 0; i < SDL_NumJoysticks(); i++) {
                                if (SDL_IsGameController(i)) {
                                    pad = SDL_GameControllerOpen(i);
                                    break;
                                }
                            }
                        }
                    }
                    break;
                case SDL_CONTROLLERBUTTONDOWN:
                    if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
                        app.pointer_down = true;
                        if (app.screen == SCREEN_HEALTH) handle_key(&app, SDLK_RETURN);
                        else if (app.screen == SCREEN_SETUP && app.setup_step <= 1) handle_key(&app, SDLK_RETURN);
                        else if (app.screen == SCREEN_GRID && app.using_keyboard_focus) handle_key(&app, SDLK_RETURN);
                        else ui_handle_click(&app, (int)app.pointer_x, (int)app.pointer_y);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                        handle_key(&app, SDLK_ESCAPE);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_Y) {
                        if (app.screen == SCREEN_GRID) handle_key(&app, SDLK_o);
                        else if (app.screen == SCREEN_LIBRARY) handle_key(&app, SDLK_r);
                        else ui_handle_click(&app, (int)app.pointer_x, (int)app.pointer_y);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_X) {
                        if (app.screen == SCREEN_GRID) handle_key(&app, SDLK_m);
                        else if (app.screen == SCREEN_CHANNEL_PREVIEW) handle_key(&app, SDLK_RETURN);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) {
                        handle_key(&app, SDLK_PAGEUP);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
                        handle_key(&app, SDLK_PAGEDOWN);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                        handle_key(&app, SDLK_RETURN);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE) {
                        handle_key(&app, SDLK_HOME);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
                        handle_key(&app, SDLK_LEFT);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
                        handle_key(&app, SDLK_RIGHT);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_UP) {
                        handle_key(&app, SDLK_UP);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
                        handle_key(&app, SDLK_DOWN);
                    }
                    break;
                case SDL_CONTROLLERBUTTONUP:
                    if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
                        app.pointer_down = false;
                    }
                    break;
            }
        }

        /* Analog stick virtual pointer movement (Left or Right stick) */
        Uint32 now = SDL_GetTicks();
        float dt = (float)(now - last_ticks) / 1000.0f;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.001f) dt = 0.001f;
        last_ticks = now;

        if (pad) {
            Sint16 lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
            Sint16 ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
            Sint16 rx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX);
            Sint16 ry = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY);
            Sint16 ax = (abs(rx) > abs(lx)) ? rx : lx;
            Sint16 ay = (abs(ry) > abs(ly)) ? ry : ly;
            if (abs(ax) > 6000 || abs(ay) > 6000) {
                app.pointer_x += ((float)ax / 32768.0f) * 620.0f * dt;
                app.pointer_y += ((float)ay / 32768.0f) * 620.0f * dt;
                if (app.pointer_x < 0) app.pointer_x = 0;
                if (app.pointer_x > LOGICAL_W - 1) app.pointer_x = LOGICAL_W - 1;
                if (app.pointer_y < 0) app.pointer_y = 0;
                if (app.pointer_y > LOGICAL_H - 1) app.pointer_y = LOGICAL_H - 1;
                app.pointer_visible = true;
                app.using_keyboard_focus = false;
                pointer_moved = true;
            }
        }

        if (pointer_moved) {
            ui_handle_hover(&app, (int)app.pointer_x, (int)app.pointer_y);
        }

        app.pad_connected = (pad != NULL);
        audio_set_music_mode(app.screen == SCREEN_SHOP ? 1 : 0);
        state_step_animations(&app, dt);
        if (app.game_want_resume) {
            app.game_want_resume = false;
            sys_game_resume(&app);
            continue;
        }
        ui_render(ui, &app, now);

        Uint32 elapsed = SDL_GetTicks() - frame_start;
        if (elapsed < 16) {
            SDL_Delay(16 - elapsed);
        }
    }

    if (app.game_running) {
        sys_game_stop(&app);
    }
    sys_set_pad_ref(NULL);
    if (pad) SDL_GameControllerClose(pad);
    audio_shutdown();
    ui_shutdown(ui);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
