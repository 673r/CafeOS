#include "state.h"
#include <SDL.h>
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
    app->selected_slot = 0;
    app->hover_id = -1;
    app->preview_channel = 0;
    app->settings_page = 0;
    app->settings_tab = -1;
    app->data_tab = 0;
    app->setup_step = 0;
    app->ambient_sound = true;
    app->sfx_sound = true;
    app->bt_passthrough = false;
    app->widescreen_16_9 = true;
    app->setup_done = true;
    app->active_profile = 0;
    app->language_idx = 0;
    snprintf(app->console_name, sizeof(app->console_name), "Wii");

    app->pointer_x = 640.0f;
    app->pointer_y = 360.0f;
    app->prev_pointer_x = 640.0f;
    for (int i = 0; i < 6; i++) {
        app->pointer_trail_x[i] = 640.0f;
        app->pointer_trail_y[i] = 360.0f;
    }
    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        app->tile_scale[i] = 1.0f;
    }
    app->btn_wii_scale = 1.0f;
    app->btn_mail_scale = 1.0f;
    app->arrow_l_scale = 1.0f;
    app->arrow_r_scale = 1.0f;
    app->pointer_visible = true;
    app->transition_alpha = 0.0f;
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
    fprintf(f, "setup_done=%d\n", app->setup_done ? 1 : 0);
    fprintf(f, "active_profile=%d\n", app->active_profile);
    fprintf(f, "language_idx=%d\n", app->language_idx);
    fprintf(f, "console_name=%s\n", app->console_name);
    fprintf(f, "nand_path=%s\n", app->nand_path);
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
    if (app->game_count > 0) {
        snprintf(app->channels[0].subtitle, sizeof(app->channels[0].subtitle), "%s", app->games[0].title);
        app->channels[0].game_index = 0;
    } else {
        snprintf(app->channels[0].subtitle, sizeof(app->channels[0].subtitle), "Wii / GameCube Disc");
    }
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

    /* Slot 3: Game Library */
    app->channels[3].type = CHAN_LIBRARY;
    snprintf(app->channels[3].title, sizeof(app->channels[3].title), "Game Library");
    snprintf(app->channels[3].subtitle, sizeof(app->channels[3].subtitle), "%d titles installed", app->game_count);
    app->channels[3].accent_r = 45; app->channels[3].accent_g = 192; app->channels[3].accent_b = 148;

    /* Slot 4: Wiimote & Sync */
    app->channels[4].type = CHAN_WIIMOTE;
    snprintf(app->channels[4].title, sizeof(app->channels[4].title), "Wiimote & Sync");
    snprintf(app->channels[4].subtitle, sizeof(app->channels[4].subtitle),
             app->bt_passthrough ? "BT Passthrough: ON" : "Bluetooth / IR Bar");
    app->channels[4].accent_r = 64; app->channels[4].accent_g = 138; app->channels[4].accent_b = 232;

    /* Slot 5: NAND & CafeOS */
    app->channels[5].type = CHAN_NAND;
    snprintf(app->channels[5].title, sizeof(app->channels[5].title), "NAND & CafeOS");
    snprintf(app->channels[5].subtitle, sizeof(app->channels[5].subtitle),
             app->sys.nand_present ? "User NAND Ready" : "BYO-NAND / vWii");
    app->channels[5].accent_r = 128; app->channels[5].accent_g = 112; app->channels[5].accent_b = 232;

    /* Populate remaining slots with discovered games */
    int slot = 6;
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

void state_step_animations(AppState *app, float dt) {
    float k = dt * 14.0f;
    if (k > 1.0f) k = 1.0f;

    /* Pointer velocity-driven tilt + motion trail */
    float dx = app->pointer_x - app->prev_pointer_x;
    app->prev_pointer_x = app->pointer_x;
    float target_tilt = dx * 0.7f;
    if (target_tilt > 16.0f) target_tilt = 16.0f;
    if (target_tilt < -16.0f) target_tilt = -16.0f;
    app->pointer_tilt = lerp_f(app->pointer_tilt, target_tilt, k);

    for (int i = 5; i > 0; i--) {
        app->pointer_trail_x[i] = lerp_f(app->pointer_trail_x[i], app->pointer_trail_x[i - 1], 0.45f);
        app->pointer_trail_y[i] = lerp_f(app->pointer_trail_y[i], app->pointer_trail_y[i - 1], 0.45f);
    }
    app->pointer_trail_x[0] = app->pointer_x;
    app->pointer_trail_y[0] = app->pointer_y;

    for (int i = 0; i < SLOTS_PER_PAGE; i++) {
        float target = (app->screen == SCREEN_GRID && app->hover_id == i) ? 1.05f : 1.0f;
        app->tile_scale[i] = lerp_f(app->tile_scale[i], target, k);
    }
    app->btn_wii_scale = lerp_f(app->btn_wii_scale, (app->hover_id == 100) ? 1.09f : 1.0f, k);
    app->btn_mail_scale = lerp_f(app->btn_mail_scale, (app->hover_id == 101) ? 1.09f : 1.0f, k);
    app->arrow_l_scale = lerp_f(app->arrow_l_scale, (app->hover_id == 103) ? 1.15f : 1.0f, k);
    app->arrow_r_scale = lerp_f(app->arrow_r_scale, (app->hover_id == 104) ? 1.15f : 1.0f, k);

    if (app->transition_alpha > 0.0f) {
        app->transition_alpha -= dt * 4.0f;
        if (app->transition_alpha < 0.0f) app->transition_alpha = 0.0f;
    }
}
