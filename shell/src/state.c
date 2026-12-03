#include "state.h"
#include "audio.h"
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static void ensure_dir_recursive(const char *path) {
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    if (len == 0) return;
    if (tmp[len - 1] == '/') tmp[len - 1] = '\0';
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

static bool dir_writable(const char *path) {
    ensure_dir_recursive(path);
    char test_file[300];
    snprintf(test_file, sizeof(test_file), "%s/.write_test", path);
    FILE *f = fopen(test_file, "w");
    if (!f) return false;
    fclose(f);
    remove(test_file);
    return true;
}

void state_init(AppState *app) {
    memset(app, 0, sizeof(*app));
    app->screen = SCREEN_HEALTH;
    app->prev_screen = SCREEN_GRID;
    app->current_page = 0;
    app->prev_page = 0;
    app->selected_slot = -1;
    app->using_keyboard_focus = false;
    app->hover_id = -1;
    app->tooltip_slot = -1;
    app->preview_channel = 0;
    app->settings_page = 0;
    app->settings_tab = -1;
    app->data_tab = 0;
    app->setup_step = 0;
    app->ambient_sound = true;
    app->sfx_sound = true;
    app->bt_passthrough = false;
    app->widescreen_16_9 = true;
    app->upscaler_mode = 1;
    app->setup_done = false;
    app->sensor_bar_above = true;
    app->country_idx = 0;
    app->parental_enabled = false;
    {
        time_t now = time(NULL);
        struct tm tm_now;
        localtime_r(&now, &tm_now);
        app->setup_year = tm_now.tm_year + 1900;
        if (app->setup_year < 2006) app->setup_year = 2026;
        app->setup_month = tm_now.tm_mon + 1;
        app->setup_day = tm_now.tm_mday;
        app->setup_hour = tm_now.tm_hour;
        app->setup_minute = tm_now.tm_min;
    }
    app->active_profile = 0;
    app->language_idx = 0;
    snprintf(app->console_name, sizeof(app->console_name), "Wii");
    app->wii_points = 2000;
    app->shop_installed_mask = 0;
    app->shop_view = 0;
    app->shop_selected_item = 0;
    app->shop_download_anim = 0.0f;
    app->shop_downloading_id = -1;
    app->shop_app_id = 0;
    app->vote_choice[0] = -1;
    app->vote_choice[1] = -1;
    app->vote_choice[2] = -1;
    app->boot_clock_fade = 0.0f;
    app->clock_change_t = 0.0f;
    app->pad_connected = false;
    app->page_slide_x = 0.0f;
    app->page_slide_t = 1.0f;
    app->page_slide_dir = 0;
    app->settings_slide_x = 0.0f;
    app->settings_slide_t = 1.0f;
    app->settings_slide_dir = 0;
    app->prev_settings_page = 0;
    app->click_flash_timer = 0.0f;
    app->click_flash_id = -1;
    app->health_start_tick = SDL_GetTicks();

    app->pointer_x = 640.0f;
    app->pointer_y = 360.0f;
    app->prev_pointer_x = 640.0f;
    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        app->tile_scale[i] = 1.0f;
    }
    app->btn_wii_scale = 1.0f;
    app->btn_mail_scale = 1.0f;
    app->btn_sd_scale = 1.0f;
    app->arrow_l_scale = 1.0f;
    app->arrow_r_scale = 1.0f;
    app->preview_back_scale = 1.0f;
    app->preview_start_scale = 1.0f;
    app->opt_data_scale = 1.0f;
    app->opt_set_scale = 1.0f;
    app->dm_scale[0] = 1.0f;
    app->dm_scale[1] = 1.0f;
    app->dm_scale[2] = 1.0f;
    for (int i = 0; i < 4; i++) {
        app->home_btn_scale[i] = 1.0f;
    }
    app->home_bar_top_hover = 0.0f;
    app->home_bar_bot_hover = 0.0f;
    app->pointer_visible = true;
    app->pointer_down = false;
    app->transition_alpha = 0.0f;
    app->toast_anim = 0.0f;
    app->sys.volume_pct = 75;
    snprintf(app->nand_path, sizeof(app->nand_path), "/var/lib/cafeos/nand");

    if (dir_writable("/var/lib/cafeos")) {
        snprintf(app->data_dir, sizeof(app->data_dir), "/var/lib/cafeos");
    } else {
        const char *home = getenv("HOME");
        if (!home) home = "/tmp";
        snprintf(app->data_dir, sizeof(app->data_dir), "%s/.local/share/cafeos", home);
        ensure_dir_recursive(app->data_dir);
    }

    char games_dir[300];
    snprintf(games_dir, sizeof(games_dir), "%s/games", app->data_dir);
    ensure_dir_recursive(games_dir);

    state_load(app);
    const char *skip = getenv("CAFEOS_SKIP_SETUP");
    if (!app->setup_done && !(skip && strcmp(skip, "1") == 0)) {
        app->screen = SCREEN_SETUP;
        app->setup_step = 0;
    }
    state_rebuild_channels(app);
}

void state_load(AppState *app) {
    char path[320];

    /* Load config.ini */
    snprintf(path, sizeof(path), "%s/config.ini", app->data_dir);
    FILE *f = fopen(path, "r");
    if (f) {
        char line[600];
        while (fgets(line, sizeof(line), f)) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = '\0';
            if (strncmp(line, "ambient_sound=", 14) == 0)
                app->ambient_sound = atoi(line + 14) != 0;
            else if (strncmp(line, "sfx_sound=", 10) == 0)
                app->sfx_sound = atoi(line + 10) != 0;
            else if (strncmp(line, "bt_passthrough=", 15) == 0)
                app->bt_passthrough = atoi(line + 15) != 0;
            else if (strncmp(line, "widescreen=", 11) == 0)
                app->widescreen_16_9 = atoi(line + 11) != 0;
            else if (strncmp(line, "upscaler_mode=", 14) == 0) {
                int m = atoi(line + 14);
                app->upscaler_mode = (m >= 0 && m <= 2) ? m : 1;
            }
            else if (strncmp(line, "setup_done=", 11) == 0)
                app->setup_done = atoi(line + 11) != 0;
            else if (strncmp(line, "active_profile=", 15) == 0)
                app->active_profile = atoi(line + 15);
            else if (strncmp(line, "language_idx=", 13) == 0)
                app->language_idx = atoi(line + 13);
            else if (strncmp(line, "console_name=", 13) == 0)
                snprintf(app->console_name, sizeof(app->console_name), "%.31s", line + 13);
            else if (strncmp(line, "nand_path=", 10) == 0)
                snprintf(app->nand_path, sizeof(app->nand_path), "%.511s", line + 10);
            else if (strncmp(line, "wii_points=", 11) == 0)
                app->wii_points = atoi(line + 11);
            else if (strncmp(line, "shop_installed=", 15) == 0)
                app->shop_installed_mask = (uint32_t)strtoul(line + 15, NULL, 10);
            else if (strncmp(line, "sensor_bar_above=", 17) == 0)
                app->sensor_bar_above = atoi(line + 17) != 0;
            else if (strncmp(line, "country_idx=", 12) == 0)
                app->country_idx = atoi(line + 12);
            else if (strncmp(line, "parental_enabled=", 17) == 0)
                app->parental_enabled = atoi(line + 17) != 0;
        }
        fclose(f);
    } else {
        state_save_config(app);
    }

    /* Load profiles.dat */
    app->profile_count = 0;
    snprintf(path, sizeof(path), "%s/profiles.dat", app->data_dir);
    f = fopen(path, "r");
    if (f) {
        char line[128];
        while (fgets(line, sizeof(line), f) && app->profile_count < MAX_PROFILES) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = '\0';
            char *sep1 = strchr(line, '|');
            char *sep2 = sep1 ? strchr(sep1 + 1, '|') : NULL;
            if (sep1 && sep2) {
                *sep1 = '\0';
                *sep2 = '\0';
                MiiProfile *p = &app->profiles[app->profile_count++];
                snprintf(p->name, sizeof(p->name), "%.31s", line);
                p->color_idx = atoi(sep1 + 1);
                p->style_idx = atoi(sep2 + 1);
            }
        }
        fclose(f);
    }
    if (app->profile_count == 0) {
        snprintf(app->profiles[0].name, sizeof(app->profiles[0].name), "Player 1");
        app->profiles[0].color_idx = 0;
        app->profiles[0].style_idx = 0;
        snprintf(app->profiles[1].name, sizeof(app->profiles[1].name), "Guest");
        app->profiles[1].color_idx = 2;
        app->profiles[1].style_idx = 1;
        app->profile_count = 2;
        state_save_profiles(app);
    }
    if (app->active_profile < 0 || app->active_profile >= app->profile_count) {
        app->active_profile = 0;
    }

    /* Load messages.log */
    app->message_count = 0;
    snprintf(path, sizeof(path), "%s/messages.log", app->data_dir);
    f = fopen(path, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f) && app->message_count < MAX_MESSAGES) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = '\0';
            char *sep = strchr(line, '|');
            if (sep) {
                *sep = '\0';
                MessageEntry *m = &app->messages[app->message_count++];
                snprintf(m->date_str, sizeof(m->date_str), "%.31s", line);
                snprintf(m->text, sizeof(m->text), "%.159s", sep + 1);
            }
        }
        fclose(f);
    }
    if (app->message_count == 0) {
        state_add_message(app, "Welcome to CafeOS Wii Edition! Place .rvz/.iso/.wbfs games in /var/lib/cafeos/games or a USB drive.");
    }
}

void state_save_config(const AppState *app) {
    char path[320];
    snprintf(path, sizeof(path), "%s/config.ini", app->data_dir);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "ambient_sound=%d\n", app->ambient_sound ? 1 : 0);
    fprintf(f, "sfx_sound=%d\n", app->sfx_sound ? 1 : 0);
    fprintf(f, "bt_passthrough=%d\n", app->bt_passthrough ? 1 : 0);
    fprintf(f, "widescreen=%d\n", app->widescreen_16_9 ? 1 : 0);
    fprintf(f, "upscaler_mode=%d\n", app->upscaler_mode);
    fprintf(f, "setup_done=%d\n", app->setup_done ? 1 : 0);
    fprintf(f, "active_profile=%d\n", app->active_profile);
    fprintf(f, "language_idx=%d\n", app->language_idx);
    fprintf(f, "console_name=%s\n", app->console_name);
    fprintf(f, "nand_path=%s\n", app->nand_path);
    fprintf(f, "wii_points=%d\n", app->wii_points);
    fprintf(f, "shop_installed=%u\n", app->shop_installed_mask);
    fprintf(f, "sensor_bar_above=%d\n", app->sensor_bar_above ? 1 : 0);
    fprintf(f, "country_idx=%d\n", app->country_idx);
    fprintf(f, "parental_enabled=%d\n", app->parental_enabled ? 1 : 0);
    fclose(f);
}

void state_save_profiles(const AppState *app) {
    char path[320];
    snprintf(path, sizeof(path), "%s/profiles.dat", app->data_dir);
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < app->profile_count; i++) {
        fprintf(f, "%s|%d|%d\n",
                app->profiles[i].name,
                app->profiles[i].color_idx,
                app->profiles[i].style_idx);
    }
    fclose(f);
}

void state_add_message(AppState *app, const char *text) {
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    char date_buf[32];
    strftime(date_buf, sizeof(date_buf), "%Y-%m-%d %H:%M", &tm_now);

    int limit = (app->message_count < MAX_MESSAGES) ? app->message_count : (MAX_MESSAGES - 1);
    for (int i = limit; i > 0; i--) {
        app->messages[i] = app->messages[i - 1];
    }
    snprintf(app->messages[0].date_str, sizeof(app->messages[0].date_str), "%s", date_buf);
    snprintf(app->messages[0].text, sizeof(app->messages[0].text), "%.159s", text);
    if (app->message_count < MAX_MESSAGES) app->message_count++;

    char path[320];
    snprintf(path, sizeof(path), "%s/messages.log", app->data_dir);
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < app->message_count; i++) {
        fprintf(f, "%s|%s\n", app->messages[i].date_str, app->messages[i].text);
    }
    fclose(f);
}

int state_shop_price(int id) {
    static const int prices[6] = {0, 0, 0, 500, 0, 0};
    return (id >= 0 && id < 6) ? prices[id] : 0;
}

const char *state_shop_title(int id) {
    static const char *titles[6] = {
        "Forecast Channel",
        "News Channel",
        "Everybody Votes Channel",
        "Internet Channel",
        "Check Mii Out Channel",
        "The Homebrew Channel"
    };
    return (id >= 0 && id < 6) ? titles[id] : "Wii Channel";
}

const char *state_shop_desc(int id) {
    static const char *descs[6] = {
        "Local & global 3D weather globe forecasts powered by WiiConnect24.",
        "Breaking headlines by category across technology, gaming & world news.",
        "Vote on fun worldwide & regional Wii polls and compare predictions.",
        "Full Opera-style Wii web & CafeOS diagnostics portal with connection check.",
        "Submit original Mii characters to themed contests and browse favorites.",
        "Browse & launch .dol/.elf homebrew apps directly from /media/games."
    };
    return (id >= 0 && id < 6) ? descs[id] : "";
}

void state_rebuild_channels(AppState *app) {
    for (int i = 0; i < MAX_CHANNELS; i++) {
        memset(&app->channels[i], 0, sizeof(ChannelSlot));
        app->channels[i].type = CHAN_EMPTY;
        app->channels[i].game_index = -1;
        snprintf(app->channels[i].title, sizeof(app->channels[i].title), "Empty Channel");
    }

    /* Slot 0: Disc Channel */
    app->channels[0].type = CHAN_DISC;
    snprintf(app->channels[0].title, sizeof(app->channels[0].title), "Disc Channel");
    snprintf(app->channels[0].subtitle, sizeof(app->channels[0].subtitle), "Wii / GameCube Disc");
    app->channels[0].accent_r = 42; app->channels[0].accent_g = 175; app->channels[0].accent_b = 245;

    /* Slot 1: Mii Channel */
    app->channels[1].type = CHAN_MII;
    snprintf(app->channels[1].title, sizeof(app->channels[1].title), "Mii Channel");
    snprintf(app->channels[1].subtitle, sizeof(app->channels[1].subtitle), "Active: %s",
             app->profiles[app->active_profile].name);
    app->channels[1].accent_r = 68; app->channels[1].accent_g = 168; app->channels[1].accent_b = 248;

    /* Slot 2: Photo Channel */
    app->channels[2].type = CHAN_PHOTO;
    snprintf(app->channels[2].title, sizeof(app->channels[2].title), "Photo Channel");
    snprintf(app->channels[2].subtitle, sizeof(app->channels[2].subtitle), "Media & Screenshots");
    app->channels[2].accent_r = 242; app->channels[2].accent_g = 178; app->channels[2].accent_b = 48;

    /* Slot 3: Wii Shop Channel */
    app->channels[3].type = CHAN_SHOP;
    snprintf(app->channels[3].title, sizeof(app->channels[3].title), "Wii Shop Channel");
    snprintf(app->channels[3].subtitle, sizeof(app->channels[3].subtitle), "%d Wii Points", app->wii_points);
    app->channels[3].accent_r = 0; app->channels[3].accent_g = 174; app->channels[3].accent_b = 239;

    /* Slot 4: Game Library */
    app->channels[4].type = CHAN_LIBRARY;
    snprintf(app->channels[4].title, sizeof(app->channels[4].title), "Game Library");
    snprintf(app->channels[4].subtitle, sizeof(app->channels[4].subtitle), "%d titles installed", app->game_count);
    app->channels[4].accent_r = 45; app->channels[4].accent_g = 192; app->channels[4].accent_b = 148;

    /* Slot 5: Wiimote & Sync */
    app->channels[5].type = CHAN_WIIMOTE;
    snprintf(app->channels[5].title, sizeof(app->channels[5].title), "Wiimote & Sync");
    snprintf(app->channels[5].subtitle, sizeof(app->channels[5].subtitle),
             app->bt_passthrough ? "BT Passthrough: ON" : "DualShock / BT Sync");
    app->channels[5].accent_r = 64; app->channels[5].accent_g = 138; app->channels[5].accent_b = 232;

    /* Slot 6: NAND & CafeOS */
    app->channels[6].type = CHAN_NAND;
    snprintf(app->channels[6].title, sizeof(app->channels[6].title), "NAND & CafeOS");
    snprintf(app->channels[6].subtitle, sizeof(app->channels[6].subtitle),
             app->sys.nand_present ? "User NAND Ready" : "BYO-NAND / vWii");
    app->channels[6].accent_r = 128; app->channels[6].accent_g = 112; app->channels[6].accent_b = 232;

    /* Slot 7+: Discovered games followed by installed Wii Shop Channels */
    int slot = 7;
    for (int g = 0; g < app->game_count && slot < MAX_CHANNELS; g++, slot++) {
        app->channels[slot].type = CHAN_GAME;
        snprintf(app->channels[slot].title, sizeof(app->channels[slot].title), "%.63s", app->games[g].title);
        snprintf(app->channels[slot].subtitle, sizeof(app->channels[slot].subtitle),
                 "%s (%u MB)", app->games[g].ext, app->games[g].size_mb);
        snprintf(app->channels[slot].path, sizeof(app->channels[slot].path), "%s", app->games[g].path);
        app->channels[slot].game_index = g;
        app->channels[slot].accent_r = 45 + (uint8_t)((g * 53) % 160);
        app->channels[slot].accent_g = 135 + (uint8_t)((g * 37) % 90);
        app->channels[slot].accent_b = 215;
    }

    static const ChannelType shop_types[6] = {
        CHAN_FORECAST, CHAN_NEWS, CHAN_VOTES, CHAN_INTERNET, CHAN_CHECKMII, CHAN_HBC
    };
    for (int i = 0; i < 6 && slot < MAX_CHANNELS; i++) {
        if ((app->shop_installed_mask & (1u << i)) == 0) continue;
        app->channels[slot].type = shop_types[i];
        snprintf(app->channels[slot].title, sizeof(app->channels[slot].title), "%s", state_shop_title(i));
        snprintf(app->channels[slot].subtitle, sizeof(app->channels[slot].subtitle), "Wii Shop Download");
        app->channels[slot].game_index = i;
        app->channels[slot].accent_r = 0;
        app->channels[slot].accent_g = 174;
        app->channels[slot].accent_b = 239;
        slot++;
    }
}

void state_set_toast(AppState *app, const char *msg, uint32_t duration_ms) {
    snprintf(app->toast_msg, sizeof(app->toast_msg), "%s", msg);
    app->toast_until = SDL_GetTicks() + duration_ms;
}

void state_show_error(AppState *app, const char *code, const char *title, const char *body) {
    snprintf(app->error_code, sizeof(app->error_code), "%s", code ? code : "150-0000");
    snprintf(app->error_title, sizeof(app->error_title), "%s", title ? title : "Cafe OS System Error");
    snprintf(app->error_body, sizeof(app->error_body), "%s", body ? body : "An unexpected error occurred.");
    app->prev_screen = (app->screen == SCREEN_ERROR_DISPLAY) ? SCREEN_GRID : app->screen;
    app->screen = SCREEN_ERROR_DISPLAY;
    cafe_ipc_switch_fg(6); /* COS-ERROR / PFID 6 */
}

static float lerp_f(float a, float b, float t) {
    return a + (b - a) * t;
}

static float move_towards(float cur, float target, float max_delta) {
    if (fabsf(target - cur) <= max_delta) return target;
    return (cur < target) ? (cur + max_delta) : (cur - max_delta);
}

static float smoothstep01(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

void state_step_animations(AppState *app, float dt) {
    float k = 1.0f - expf(-16.0f * dt);
    float kt = 1.0f - expf(-12.0f * dt);

    /* Smooth velocity-damped Wii pointer tilt */
    float vx = (app->pointer_x - app->prev_pointer_x) / fmaxf(dt, 0.008f);
    app->prev_pointer_x = app->pointer_x;
    float target_tilt = vx * 0.012f;
    if (target_tilt > 10.0f) target_tilt = 10.0f;
    if (target_tilt < -10.0f) target_tilt = -10.0f;
    app->pointer_tilt = lerp_f(app->pointer_tilt, target_tilt, kt);
    if (fabsf(app->pointer_tilt) < 0.05f && fabsf(target_tilt) < 0.05f) {
        app->pointer_tilt = 0.0f;
    }

    /* Channel tile FocusOn (3f = 0.050s -> 1.05x) / FocusOff (8f = 0.133s -> 1.00x) */
    int active_slot = -1;
    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        bool is_hov = (app->screen == SCREEN_GRID) &&
                      (app->hover_id == i || (app->using_keyboard_focus && app->selected_slot == i));
        if (is_hov) active_slot = i;
        float target = is_hov ? 1.05f : 1.0f;
        float dur = is_hov ? (3.0f / 60.0f) : (8.0f / 60.0f);
        app->tile_scale[i] = move_towards(app->tile_scale[i], target, (0.05f / dur) * dt);
    }

    /* Tooltip BalloonInOut: exact 6 frames (0.100s) */
    int idx = (active_slot >= 0) ? (app->current_page * SLOTS_PER_PAGE + active_slot) : -1;
    bool show_tooltip = (active_slot >= 0 && idx >= 0 && app->channels[idx].type != CHAN_EMPTY &&
                         app->screen == SCREEN_GRID && !app->zoom_opening && !app->zoom_closing);
    if (show_tooltip) {
        app->tooltip_slot = active_slot;
        app->tooltip_alpha = move_towards(app->tooltip_alpha, 1.0f, dt / (6.0f / 60.0f));
    } else {
        app->tooltip_alpha = move_towards(app->tooltip_alpha, 0.0f, dt / (6.0f / 60.0f));
        if (app->tooltip_alpha <= 0.001f) {
            app->tooltip_alpha = 0.0f;
            app->tooltip_slot = -1;
        }
    }

    /* Dock Buttons & Arrows: 5f (0.083s) ON -> 1.10x, 8f (0.133s) OFF -> 1.00x */
    {
        bool h_wii = (app->screen == SCREEN_GRID && app->hover_id == 100);
        bool h_mail = (app->screen == SCREEN_GRID && app->hover_id == 101);
        bool h_sd = (app->screen == SCREEN_GRID && app->hover_id == 102);
        bool h_al = (app->screen == SCREEN_GRID && app->hover_id == 103);
        bool h_ar = (app->screen == SCREEN_GRID && app->hover_id == 104);
        app->btn_wii_scale = move_towards(app->btn_wii_scale, h_wii ? 1.10f : 1.0f, (0.10f / (h_wii ? 0.083f : 0.133f)) * dt);
        app->btn_mail_scale = move_towards(app->btn_mail_scale, h_mail ? 1.10f : 1.0f, (0.10f / (h_mail ? 0.083f : 0.133f)) * dt);
        app->btn_sd_scale = move_towards(app->btn_sd_scale, h_sd ? 1.10f : 1.0f, (0.10f / (h_sd ? 0.083f : 0.133f)) * dt);
        app->arrow_l_scale = move_towards(app->arrow_l_scale, h_al ? 1.10f : 1.0f, (0.10f / (h_al ? 0.083f : 0.133f)) * dt);
        app->arrow_r_scale = move_towards(app->arrow_r_scale, h_ar ? 1.10f : 1.0f, (0.10f / (h_ar ? 0.083f : 0.133f)) * dt);
    }

    /* Channel Preview Buttons (my_ChTop_a_FocusBtn_on/off.brlan): 5f ON -> 1.10x, 8f OFF -> 1.00x */
    {
        bool hb = (app->screen == SCREEN_CHANNEL_PREVIEW && app->hover_id == 200);
        bool hs = (app->screen == SCREEN_CHANNEL_PREVIEW && app->hover_id == 201);
        app->preview_back_scale = move_towards(app->preview_back_scale, hb ? 1.10f : 1.0f, (0.10f / (hb ? 0.083f : 0.133f)) * dt);
        app->preview_start_scale = move_towards(app->preview_start_scale, hs ? 1.10f : 1.0f, (0.10f / (hs ? 0.083f : 0.133f)) * dt);
    }

    /* Wii Options & Data Mgmt Cards (it_ObjSetUp_a_SetUpFoucusIn/Out): 7f (0.117s) <-> 1.07x */
    {
        bool hd = (app->screen == SCREEN_WII_OPTIONS && app->hover_id == 300);
        bool hw = (app->screen == SCREEN_WII_OPTIONS && app->hover_id == 301);
        app->opt_data_scale = move_towards(app->opt_data_scale, hd ? 1.07f : 1.0f, (0.07f / (7.0f / 60.0f)) * dt);
        app->opt_set_scale = move_towards(app->opt_set_scale, hw ? 1.07f : 1.0f, (0.07f / (7.0f / 60.0f)) * dt);
        for (int i = 0; i < 3; i++) {
            bool hdm = (app->screen == SCREEN_DATA_MGMT && app->hover_id == 310 + i);
            app->dm_scale[i] = move_towards(app->dm_scale[i], hdm ? 1.07f : 1.0f, (0.07f / (7.0f / 60.0f)) * dt);
        }
    }

    bool toast_active = (app->toast_msg[0] != '\0' && SDL_GetTicks() < app->toast_until);
    app->toast_anim = lerp_f(app->toast_anim, toast_active ? 1.0f : 0.0f, k);
    if (!toast_active && app->toast_anim < 0.01f) {
        app->toast_anim = 0.0f;
        app->toast_msg[0] = '\0';
    }

    /* Horizontal page slide: exact 20 frames (0.333s) per my_IplTop_a.brlan N_ChAll.tx */
    if (app->page_slide_t < 1.0f) {
        app->page_slide_t += dt / (20.0f / 60.0f);
        if (app->page_slide_t >= 1.0f) {
            app->page_slide_t = 1.0f;
            app->page_slide_x = 0.0f;
            app->prev_page = app->current_page;
        } else {
            float e = smoothstep01(app->page_slide_t);
            app->page_slide_x = (1.0f - e) * (float)app->page_slide_dir * 1280.0f;
        }
    } else {
        app->page_slide_x = 0.0f;
        app->prev_page = app->current_page;
    }

    /* Horizontal Settings page slide: exact 20 frames (0.333s) */
    if (app->settings_slide_t < 1.0f) {
        app->settings_slide_t += dt / (20.0f / 60.0f);
        if (app->settings_slide_t >= 1.0f) {
            app->settings_slide_t = 1.0f;
            app->settings_slide_x = 0.0f;
            app->prev_settings_page = app->settings_page;
        } else {
            float e = smoothstep01(app->settings_slide_t);
            app->settings_slide_x = (1.0f - e) * (float)app->settings_slide_dir * 1280.0f;
        }
    } else {
        app->settings_slide_x = 0.0f;
        app->prev_settings_page = app->settings_page;
    }

    if (app->click_flash_timer > 0.0f) {
        app->click_flash_timer -= dt;
        if (app->click_flash_timer <= 0.0f) {
            app->click_flash_timer = 0.0f;
            app->click_flash_id = -1;
        }
    }

    /* Channel zoom-in / zoom-out: exact 16 frames (0.267s) per my_TVApear_a_Apear.brlan */
    if (app->screen == SCREEN_CHANNEL_PREVIEW) {
        if (app->zoom_opening) {
            app->zoom_progress += dt / (16.0f / 60.0f);
            if (app->zoom_progress >= 1.0f) {
                app->zoom_progress = 1.0f;
                app->zoom_opening = false;
            }
        } else if (app->zoom_closing) {
            app->zoom_progress -= dt / (16.0f / 60.0f);
            if (app->zoom_progress <= 0.0f) {
                app->zoom_progress = 0.0f;
                app->zoom_closing = false;
                app->screen = SCREEN_GRID;
            }
        } else {
            app->zoom_progress = 1.0f;
        }
    } else {
        app->zoom_progress = 0.0f;
        app->zoom_opening = false;
        app->zoom_closing = false;
    }

    /* HOME Menu slide-in/out (exact 20f = 0.333s) + bar/capsule hover animations */
    if (app->screen == SCREEN_HOME_MENU) {
        if (app->home_closing) {
            app->home_anim -= dt / (20.0f / 60.0f);
            if (app->home_anim <= 0.0f) {
                app->home_anim = 0.0f;
                app->home_closing = false;
                if (app->game_running && app->game_paused) {
                    app->game_want_resume = true;
                } else {
                    cafe_ipc_switch_fg(2);
                    app->screen = (app->prev_screen == SCREEN_HOME_MENU) ? SCREEN_GRID : app->prev_screen;
                }
            }
        } else if (app->home_anim < 1.0f) {
            app->home_anim += dt / (20.0f / 60.0f);
            if (app->home_anim > 1.0f) app->home_anim = 1.0f;
        }
        bool h_top = (app->hover_id == 400);
        bool h_bot = (app->hover_id == 404);
        app->home_bar_top_hover = move_towards(app->home_bar_top_hover, h_top ? 1.0f : 0.0f,
                                               dt / (h_top ? (5.0f / 60.0f) : (10.0f / 60.0f)));
        app->home_bar_bot_hover = move_towards(app->home_bar_bot_hover, h_bot ? 1.0f : 0.0f,
                                               dt / (10.0f / 60.0f));
        for (int i = 0; i < 4; i++) {
            bool h_b = (app->hover_id == 400 + i);
            app->home_btn_scale[i] = move_towards(app->home_btn_scale[i], h_b ? 1.07f : 1.0f,
                                                  (0.07f / (5.0f / 60.0f)) * dt);
        }
    } else {
        app->home_anim = 0.0f;
        app->home_closing = false;
        app->home_bar_top_hover = 0.0f;
        app->home_bar_bot_hover = 0.0f;
        for (int i = 0; i < 4; i++) app->home_btn_scale[i] = 1.0f;
    }

    if (app->transition_alpha > 0.0f) {
        app->transition_alpha -= dt * 4.5f;
        if (app->transition_alpha < 0.0f) app->transition_alpha = 0.0f;
    }

    if (app->screen == SCREEN_SETUP && app->setup_step == 1 && app->setup_intro_timer > 0.0f) {
        app->setup_intro_timer -= dt;
        if (app->setup_intro_timer <= 0.0f) {
            app->setup_intro_timer = 0.0f;
            app->setup_step = 2;
        }
    }

    /* Boot Clock Crossfade: hold Wii Menu briefly (1.0s), then 26f (0.433s) my_Clock_a_Change */
    if (app->screen != SCREEN_HEALTH && app->boot_clock_fade < 1.0f) {
        if (app->clock_change_t < 1.0f) {
            app->clock_change_t += dt;
        } else {
            app->boot_clock_fade += dt / (26.0f / 60.0f);
            if (app->boot_clock_fade > 1.0f) app->boot_clock_fade = 1.0f;
        }
    }

    if (app->shop_downloading_id >= 0) {
        app->shop_download_anim += dt / 1.35f;
        if (app->shop_download_anim >= 1.0f) {
            int id = app->shop_downloading_id;
            int price = state_shop_price(id);
            app->shop_download_anim = 1.0f;
            app->shop_downloading_id = -1;
            if (app->wii_points >= price) {
                app->wii_points -= price;
            }
            app->shop_installed_mask |= (1u << id);
            state_save_config(app);
            state_rebuild_channels(app);
            audio_play_sfx(SFX_BOOT);
            char msg[160];
            snprintf(msg, sizeof(msg), "%s downloaded to Wii Menu!", state_shop_title(id));
            state_set_toast(app, msg, 3000);
            state_add_message(app, msg);
        }
    }
}
