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
    app->zoom_origin_x = (float)(104 + col * (248 + 26));
    app->zoom_origin_y = (float)(42 + row * (128 + 20));
    app->zoom_origin_w = 248.0f;
    app->zoom_origin_h = 128.0f;
    app->zoom_progress = 0.01f;
    app->zoom_opening = true;
    app->zoom_closing = false;
    app->preview_channel = idx;
    app->screen = SCREEN_CHANNEL_PREVIEW;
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

    if (sym == SDLK_h || sym == SDLK_HOME || sym == SDLK_F1) {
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
        }
        return;
    }

    if (sym == SDLK_ESCAPE || sym == SDLK_BACKSPACE) {
        if (app->screen == SCREEN_HOME_MENU) {
            audio_play_sfx(SFX_BACK);
            app->home_closing = true;
        } else if (app->screen == SCREEN_CHANNEL_PREVIEW) {
            audio_play_sfx(SFX_BACK);
            app->zoom_opening = false;
            app->zoom_closing = true;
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

    if (app->screen == SCREEN_GRID) {
        if (sym == SDLK_w) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.5f;
            app->screen = SCREEN_WII_OPTIONS;
            return;
        }
        if (sym == SDLK_m) {
            audio_play_sfx(SFX_SELECT);
            app->transition_alpha = 0.5f;
            sys_refresh_status(app);
            app->screen = SCREEN_MESSAGES;
            return;
        }
        if (sym == SDLK_RIGHT) {
            app->using_keyboard_focus = true;
            if (app->selected_slot < 0) app->selected_slot = 0;
            else if ((app->selected_slot % 4) == 3 && app->current_page < MAX_PAGES - 1) {
                app->prev_page = app->current_page;
                app->current_page++;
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
            ui_handle_click(app, 865, 616); /* Start */
        } else if (sym == SDLK_LEFT) {
            ui_handle_click(app, 64, 280);
        } else if (sym == SDLK_RIGHT) {
            ui_handle_click(app, 1216, 280);
        }
    }
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    fprintf(stderr, "CAFEOS_SHELL_STAGE: start\n"); fflush(stderr);
    SDL_SetHint("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR", "0");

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

    fprintf(stdout, "CAFEOS_SHELL_READY\n");
    fflush(stdout);
    fprintf(stderr, "CAFEOS_SHELL_READY\n");
    fflush(stderr);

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
                case SDL_KEYDOWN:
                    handle_key(&app, ev.key.keysym.sym);
                    break;
                case SDL_CONTROLLERDEVICEADDED:
                    if (!pad && SDL_IsGameController(ev.cdevice.which)) {
                        pad = SDL_GameControllerOpen(ev.cdevice.which);
                    }
                    break;
                case SDL_CONTROLLERBUTTONDOWN:
                    if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
                        app.pointer_down = true;
                        if (app.screen == SCREEN_HEALTH) handle_key(&app, SDLK_RETURN);
                        else ui_handle_click(&app, (int)app.pointer_x, (int)app.pointer_y);
                    } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                        handle_key(&app, SDLK_ESCAPE);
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

        /* Analog stick virtual pointer movement */
        Uint32 now = SDL_GetTicks();
        float dt = (float)(now - last_ticks) / 1000.0f;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.001f) dt = 0.001f;
        last_ticks = now;

        if (pad) {
            Sint16 ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
            Sint16 ay = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
            if (abs(ax) > 6000 || abs(ay) > 6000) {
                app.pointer_x += ((float)ax / 32768.0f) * 620.0f * dt;
                app.pointer_y += ((float)ay / 32768.0f) * 620.0f * dt;
                if (app.pointer_x < 0) app.pointer_x = 0;
                if (app.pointer_x > LOGICAL_W - 1) app.pointer_x = LOGICAL_W - 1;
                if (app.pointer_y < 0) app.pointer_y = 0;
                if (app.pointer_y > LOGICAL_H - 1) app.pointer_y = LOGICAL_H - 1;
                app.using_keyboard_focus = false;
                pointer_moved = true;
            }
        }

        if (pointer_moved) {
            ui_handle_hover(&app, (int)app.pointer_x, (int)app.pointer_y);
        }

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
    if (pad) SDL_GameControllerClose(pad);
    audio_shutdown();
    ui_shutdown(ui);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
