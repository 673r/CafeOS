#ifndef CAFEOS_STATE_H
#define CAFEOS_STATE_H

#include "cafe_ipc.h"
#include <stdbool.h>
#include <stdint.h>

#define MAX_PAGES 3
#define SLOTS_PER_PAGE 12
#define MAX_CHANNELS (MAX_PAGES * SLOTS_PER_PAGE)
#define MAX_GAMES 48
#define MAX_PROFILES 12
#define MAX_MESSAGES 32
#define MAX_WIFI_NETS 16

typedef enum {
    SCREEN_HEALTH = 0,
    SCREEN_GRID,
    SCREEN_CHANNEL_PREVIEW,
    SCREEN_WII_OPTIONS,
    SCREEN_DATA_MGMT,
    SCREEN_LIBRARY,
    SCREEN_MII_PROFILES,
    SCREEN_PHOTO,
    SCREEN_WIIMOTE,
    SCREEN_NAND,
    SCREEN_SETTINGS,
    SCREEN_SETUP,
    SCREEN_MESSAGES,
    SCREEN_SHOP,
    SCREEN_SHOP_APP,
    SCREEN_HOME_MENU,
    SCREEN_ERROR_DISPLAY
} ScreenId;

typedef enum {
    CHAN_EMPTY = 0,
    CHAN_DISC,
    CHAN_MII,
    CHAN_PHOTO,
    CHAN_SHOP,
    CHAN_LIBRARY,
    CHAN_WIIMOTE,
    CHAN_NAND,
    CHAN_SETTINGS,
    CHAN_FORECAST,
    CHAN_NEWS,
    CHAN_VOTES,
    CHAN_INTERNET,
    CHAN_CHECKMII,
    CHAN_HBC,
    CHAN_GAME
} ChannelType;

typedef struct {
    ChannelType type;
    char title[64];
    char subtitle[96];
    char path[512];
    uint8_t accent_r;
    uint8_t accent_g;
    uint8_t accent_b;
    int game_index;
} ChannelSlot;

typedef struct {
    char title[96];
    char path[512];
    char ext[16];
    uint32_t size_mb;
} GameEntry;

typedef struct {
    char name[32];
    int color_idx;
    int style_idx;
} MiiProfile;

typedef struct {
    char date_str[32];
    char text[160];
} MessageEntry;

typedef struct {
    char ssid[64];
    char signal[16];
    char security[32];
} WifiNet;

typedef struct {
    char kernel[64];
    char arch[32];
    char cpu[96];
    char mem_str[64];
    char ip_str[64];
    char wifi_status[96];
    char bt_status[96];
    char storage_str[160];
    int volume_pct;
    bool dolphin_available;
    bool nand_present;
} SystemStatus;

typedef struct {
    ScreenId screen;
    ScreenId prev_screen;
    int current_page;
    int selected_slot;      /* 0..11 on current page or -1 */
    int hover_id;           /* UI hover target id for sfx */
    int preview_channel;    /* 0..MAX_CHANNELS-1 */
    int settings_page;      /* 0..1 for 2x2 Wii Settings tiles */
    int settings_tab;       /* -1 = tile menu, 0..7 = detail panel */
    int data_tab;           /* 0..2 in Data Management */
    int setup_step;         /* 0..10 in authentic Out-of-the-Box Wii Setup */
    int library_scroll;
    int library_selected;
    int messages_scroll;
    int profile_selected;

    /* Persistent settings */
    bool ambient_sound;
    bool sfx_sound;
    bool bt_passthrough;
    bool widescreen_16_9;
    int upscaler_mode;      /* 0=OFF (Max FPS), 1=CAS Sharp, 2=Ultra (AA+CAS) */
    bool setup_done;
    int active_profile;
    int language_idx;
    char console_name[32];
    char nand_path[512];
    int wii_points;
    uint32_t shop_installed_mask;
    bool sensor_bar_above;
    int country_idx;
    bool parental_enabled;

    /* Out-of-the-box Setup runtime state */
    int setup_year;
    int setup_month;
    int setup_day;
    int setup_hour;
    int setup_minute;
    int country_scroll;
    bool setup_kb_open;
    bool setup_kb_shift;
    bool setup_kb_caps;
    bool setup_widescreen_modal;
    float setup_intro_timer;

    /* Wii Shop Channel runtime state */
    int shop_view;          /* 0=Splash, 1=Home, 2=Wii Channels, 3=WiiWare, 4=Detail, 5=Add Points, 6=Account */
    int shop_selected_item; /* 0..5 catalog item index */
    float shop_download_anim;
    int shop_downloading_id;
    int shop_app_id;        /* 0..5 opened downloadable channel */
    int vote_choice[3];     /* Everybody Votes poll answers (-1=unvoted, 0/1) */
    float boot_clock_fade;  /* 0=Wii Menu wordmark, 1=7-segment clock */
    bool pad_connected;

    /* Runtime data */
    ChannelSlot channels[MAX_CHANNELS];
    GameEntry games[MAX_GAMES];
    int game_count;
    MiiProfile profiles[MAX_PROFILES];
    int profile_count;
    MessageEntry messages[MAX_MESSAGES];
    int message_count;
    WifiNet wifi_nets[MAX_WIFI_NETS];
    int wifi_count;
    SystemStatus sys;
    CafeIpcSnapshot cafe_ipc;

    /* Error display (PFID 6 / COS-ERROR) */
    char error_code[32];
    char error_title[96];
    char error_body[256];

    /* Pointer & smooth 60 FPS animations */
    float pointer_x;
    float pointer_y;
    float prev_pointer_x;
    float pointer_tilt;
    bool pointer_visible;
    bool pointer_down;
    bool using_keyboard_focus;
    uint32_t last_input_tick;

    float tile_scale[SLOTS_PER_PAGE];
    float btn_wii_scale;
    float btn_mail_scale;
    float btn_sd_scale;
    float arrow_l_scale;
    float arrow_r_scale;
    float preview_back_scale;
    float preview_start_scale;
    float opt_data_scale;
    float opt_set_scale;
    float dm_scale[3];
    float transition_alpha;
    float toast_anim;

    /* Wii Channel Zoom-In/Out transition */
    float zoom_progress;
    bool zoom_opening;
    bool zoom_closing;
    int zoom_slot;
    float zoom_origin_x;
    float zoom_origin_y;
    float zoom_origin_w;
    float zoom_origin_h;

    /* Wii Menu horizontal page slide & Settings slide (exact 20f BRLAN curve) */
    float page_slide_x;
    float page_slide_t;
    int page_slide_dir;
    int prev_page;
    float settings_slide_x;
    float settings_slide_t;
    int settings_slide_dir;
    int prev_settings_page;
    float click_flash_timer;
    int click_flash_id;
    uint32_t health_start_tick;

    /* Wii HOME Menu slide-in/out overlay + bar/capsule hover curves */
    float home_anim;
    bool home_closing;
    float home_bar_top_hover;
    float home_bar_bot_hover;
    float home_btn_scale[4];

    /* Hover tooltip fade + Clock crossfade hold */
    float tooltip_alpha;
    int tooltip_slot;
    float clock_change_t;

    char toast_msg[160];
    uint32_t toast_until;

    /* Runtime flags */
    bool should_quit;
    bool game_running;
    bool game_paused;
    bool game_want_resume;
    char active_game_mode[16];
    char active_game_target[512];
    char active_game_title[128];
    char data_dir[256];
} AppState;

void state_init(AppState *app);
void state_load(AppState *app);
void state_save_config(const AppState *app);
void state_save_profiles(const AppState *app);
void state_add_message(AppState *app, const char *text);
void state_rebuild_channels(AppState *app);
void state_set_toast(AppState *app, const char *msg, uint32_t duration_ms);
void state_show_error(AppState *app, const char *code, const char *title, const char *body);
void state_step_animations(AppState *app, float dt);
int state_shop_price(int id);
const char *state_shop_title(int id);
const char *state_shop_desc(int id);

#endif
