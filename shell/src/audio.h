#ifndef CAFEOS_AUDIO_H
#define CAFEOS_AUDIO_H

#include <stdbool.h>

typedef enum {
    SFX_BOOT = 0,
    SFX_HOVER,
    SFX_SELECT,
    SFX_BACK,
    SFX_ZOOM,
    SFX_PAGE_FLIP,
    SFX_ERROR
} SfxId;

bool audio_init(void);
void audio_shutdown(void);
void audio_play_sfx(SfxId id);
void audio_set_ambient_enabled(bool enabled);
void audio_set_sfx_enabled(bool enabled);
void audio_pause(bool paused);

#endif
