#include "audio.h"
#include "state.h"
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SAMPLE_RATE 44100
#define MAX_VOICES 12
#define MAX_WAV_VOICES 8

typedef struct {
    bool active;
    double freq;
    double freq_end;
    double phase;
    double elapsed;
    double duration;
    double amp;
    int wave_type; /* 0 = sine, 1 = glassy bell */
} Voice;

typedef struct {
    int16_t *samples; /* stereo S16 interleaved @ SAMPLE_RATE */
    size_t frames;
} WavClip;

typedef struct {
    bool active;
    const WavClip *clip;
    size_t pos;
    float gain;
} WavVoice;

enum {
    JINGLE_PHOTO = 0,
    JINGLE_SHOP,
    JINGLE_FORECAST,
    JINGLE_NEWS,
    JINGLE_MII,
    JINGLE_CHECKMII,
    JINGLE_COUNT
};

typedef struct {
    SDL_AudioDeviceID dev;
    bool initialized;
    bool ambient_enabled;
    bool sfx_enabled;
    int music_mode; /* 0 = Wii Menu ambient, 1 = Wii Shop Bossa BGM */
    double ambient_time;
    double shop_time;
    size_t bgm_menu_pos;
    size_t bgm_shop_pos;
    bool jingle_active;
    int jingle_idx;
    size_t jingle_pos;
    Voice voices[MAX_VOICES];
    WavVoice wav_voices[MAX_WAV_VOICES];
    WavClip sfx_clips[8]; /* indexed by SfxId */
    WavClip bgm_menu;
    WavClip bgm_shop;
    WavClip jingles[JINGLE_COUNT];
} AudioState;

static AudioState g_audio = {0};

static bool load_wav_clip(const char *filename, WavClip *out) {
    memset(out, 0, sizeof(*out));
    const char *dirs[2] = {"/usr/share/cafeos/sfx", "assets/sfx"};
    char path[512];
    SDL_AudioSpec spec;
    Uint8 *raw_buf = NULL;
    Uint32 raw_len = 0;

    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%s/%s", dirs[i], filename);
        if (SDL_LoadWAV(path, &spec, &raw_buf, &raw_len) != NULL) {
            break;
        }
        raw_buf = NULL;
    }
    if (!raw_buf || raw_len == 0) {
        return false;
    }

    SDL_AudioCVT cvt;
    int build_rc = SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                                     AUDIO_S16SYS, 2, SAMPLE_RATE);
    if (build_rc < 0) {
        SDL_FreeWAV(raw_buf);
        return false;
    }

    if (build_rc == 0) {
        int16_t *pcm = (int16_t *)malloc(raw_len);
        if (!pcm) {
            SDL_FreeWAV(raw_buf);
            return false;
        }
        memcpy(pcm, raw_buf, raw_len);
        out->samples = pcm;
        out->frames = raw_len / (2 * sizeof(int16_t));
        SDL_FreeWAV(raw_buf);
        return true;
    }

    size_t alloc_len = (size_t)raw_len * (size_t)(cvt.len_mult > 0 ? cvt.len_mult : 1);
    cvt.buf = (Uint8 *)malloc(alloc_len);
    if (!cvt.buf) {
        SDL_FreeWAV(raw_buf);
        return false;
    }
    cvt.len = (int)raw_len;
    memcpy(cvt.buf, raw_buf, raw_len);
    SDL_FreeWAV(raw_buf);

    if (SDL_ConvertAudio(&cvt) != 0) {
        free(cvt.buf);
        return false;
    }

    out->samples = (int16_t *)cvt.buf;
    out->frames = (size_t)cvt.len_cvt / (2 * sizeof(int16_t));
    return out->frames > 0;
}

static void free_wav_clip(WavClip *c) {
    if (c->samples) {
        free(c->samples);
        c->samples = NULL;
    }
    c->frames = 0;
}

static double synth_wave(int type, double phase) {
    double s = sin(2.0 * M_PI * phase);
    if (type == 1) {
        double h2 = 0.25 * sin(4.0 * M_PI * phase);
        double tri = 2.0 * fabs(2.0 * (phase - floor(phase + 0.5))) - 1.0;
        return 0.58 * s + 0.24 * tri + h2;
    }
    return s;
}

static void add_voice(double freq, double freq_end, double delay_sec, double dur_sec, double amp, int wave) {
    if (!g_audio.initialized || !g_audio.sfx_enabled) return;
    SDL_LockAudioDevice(g_audio.dev);
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_audio.voices[i].active) {
            g_audio.voices[i].active = true;
            g_audio.voices[i].freq = freq;
            g_audio.voices[i].freq_end = freq_end;
            g_audio.voices[i].phase = 0.0;
            g_audio.voices[i].elapsed = -delay_sec;
            g_audio.voices[i].duration = dur_sec;
            g_audio.voices[i].amp = amp;
            g_audio.voices[i].wave_type = wave;
            break;
        }
    }
    SDL_UnlockAudioDevice(g_audio.dev);
}

static bool trigger_wav_sfx(const WavClip *clip, float gain) {
    if (!g_audio.initialized || !g_audio.sfx_enabled || !clip || !clip->samples || clip->frames == 0) {
        return false;
    }
    SDL_LockAudioDevice(g_audio.dev);
    int slot = -1;
    for (int i = 0; i < MAX_WAV_VOICES; i++) {
        if (!g_audio.wav_voices[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) slot = 0;
    g_audio.wav_voices[slot].active = true;
    g_audio.wav_voices[slot].clip = clip;
    g_audio.wav_voices[slot].pos = 0;
    g_audio.wav_voices[slot].gain = gain;
    SDL_UnlockAudioDevice(g_audio.dev);
    return true;
}

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int frames = len / (2 * (int)sizeof(int16_t));
    double dt = 1.0 / (double)SAMPLE_RATE;

    for (int f = 0; f < frames; f++) {
        double sample_l = 0.0;
        double sample_r = 0.0;

        if (g_audio.jingle_active && g_audio.ambient_enabled &&
            g_audio.jingle_idx >= 0 && g_audio.jingle_idx < JINGLE_COUNT) {
            const WavClip *jc = &g_audio.jingles[g_audio.jingle_idx];
            if (jc->samples && jc->frames > 0 && g_audio.jingle_pos < jc->frames) {
                size_t p = g_audio.jingle_pos++;
                sample_l += ((double)jc->samples[p * 2] / 32768.0) * 0.72;
                sample_r += ((double)jc->samples[p * 2 + 1] / 32768.0) * 0.72;
            } else {
                g_audio.jingle_active = false;
            }
        } else if (g_audio.ambient_enabled) {
            const WavClip *bgm = (g_audio.music_mode == 1) ? &g_audio.bgm_shop : &g_audio.bgm_menu;
            if (bgm->samples && bgm->frames > 0) {
                size_t *ppos = (g_audio.music_mode == 1) ? &g_audio.bgm_shop_pos : &g_audio.bgm_menu_pos;
                size_t p = *ppos;
                double bgm_gain = (g_audio.music_mode == 1) ? 0.55 : 0.75;
                sample_l += ((double)bgm->samples[p * 2] / 32768.0) * bgm_gain;
                sample_r += ((double)bgm->samples[p * 2 + 1] / 32768.0) * bgm_gain;
                *ppos = (p + 1) % bgm->frames;
            } else if (g_audio.music_mode == 1) {
                static const double lead_hz[16] = {
                    587.33, 0.0, 659.25, 739.99,  880.00, 0.0, 739.99, 659.25,
                    554.37, 0.0, 659.25, 739.99,  659.25, 587.33, 493.88, 0.0
                };
                static const double chord_hz[4][3] = {
                    {293.66, 369.99, 440.00},
                    {277.18, 329.63, 415.30},
                    {246.94, 293.66, 369.99},
                    {329.63, 415.30, 493.88}
                };
                double step_len = 0.24;
                int total_steps = (int)floor(g_audio.shop_time / step_len);
                int step = total_steps % 16;
                int bar = (total_steps / 4) % 4;
                double frac = fmod(g_audio.shop_time, step_len) / step_len;
                double env = (frac < 0.06) ? (frac / 0.06) : exp(-3.4 * frac);
                double shop_s = 0.0;
                if (lead_hz[step] > 0.0) {
                    shop_s += 0.36 * synth_wave(1, fmod(g_audio.shop_time * lead_hz[step], 1.0)) * env;
                }
                double c_env = 0.45 + 0.55 * exp(-1.8 * fmod(g_audio.shop_time, step_len * 2.0));
                for (int k = 0; k < 3; k++) {
                    shop_s += 0.14 * sin(2.0 * M_PI * chord_hz[bar][k] * g_audio.shop_time) * c_env;
                }
                sample_l += shop_s * 0.11;
                sample_r += shop_s * 0.11;
                g_audio.shop_time += dt;
                if (g_audio.shop_time > 307.2) g_audio.shop_time -= 307.2;
            } else {
                double t = g_audio.ambient_time;
                double lfo1 = 0.5 + 0.5 * sin(2.0 * M_PI * 0.07 * t);
                double lfo2 = 0.5 + 0.5 * sin(2.0 * M_PI * 0.045 * t + 1.2);
                double pad = (0.28 * sin(2.0 * M_PI * 174.61 * t) +
                              0.24 * sin(2.0 * M_PI * 261.63 * t) +
                              0.18 * sin(2.0 * M_PI * 329.63 * t) * lfo1 +
                              0.14 * sin(2.0 * M_PI * 392.00 * t) * lfo2) * 0.05;
                sample_l += pad;
                sample_r += pad;
                g_audio.ambient_time += dt;
                if (g_audio.ambient_time > 1000.0) g_audio.ambient_time -= 1000.0;
            }
        }

        for (int i = 0; i < MAX_WAV_VOICES; i++) {
            WavVoice *wv = &g_audio.wav_voices[i];
            if (!wv->active || !wv->clip || !wv->clip->samples) continue;
            if (wv->pos >= wv->clip->frames) {
                wv->active = false;
                continue;
            }
            size_t p = wv->pos++;
            sample_l += ((double)wv->clip->samples[p * 2] / 32768.0) * (double)wv->gain;
            sample_r += ((double)wv->clip->samples[p * 2 + 1] / 32768.0) * (double)wv->gain;
        }

        for (int i = 0; i < MAX_VOICES; i++) {
            Voice *v = &g_audio.voices[i];
            if (!v->active) continue;
            v->elapsed += dt;
            if (v->elapsed < 0.0) continue;
            if (v->elapsed >= v->duration) {
                v->active = false;
                continue;
            }
            double u = v->elapsed / v->duration;
            double env = (u < 0.05) ? (u / 0.05) : pow(1.0 - (u - 0.05) / 0.95, 2.3);
            double cur_freq = v->freq + (v->freq_end - v->freq) * u;
            v->phase += cur_freq * dt;
            if (v->phase >= 1.0) v->phase -= floor(v->phase);
            double sv = synth_wave(v->wave_type, v->phase) * env * v->amp;
            sample_l += sv;
            sample_r += sv;
        }

        if (sample_l > 0.96) sample_l = 0.96;
        if (sample_l < -0.96) sample_l = -0.96;
        if (sample_r > 0.96) sample_r = 0.96;
        if (sample_r < -0.96) sample_r = -0.96;
        out[f * 2] = (int16_t)(sample_l * 32000.0);
        out[f * 2 + 1] = (int16_t)(sample_r * 32000.0);
    }
}

bool audio_init(void) {
    memset(&g_audio, 0, sizeof(g_audio));
    g_audio.ambient_enabled = true;
    g_audio.sfx_enabled = true;
    g_audio.jingle_idx = -1;

    static const char *sfx_files[8] = {
        "sfx_boot.wav", "sfx_hover.wav", "sfx_select.wav", "sfx_back.wav",
        "sfx_zoom.wav", "sfx_page_flip.wav", "sfx_error.wav", "sfx_key.wav"
    };
    for (int i = 0; i < 8; i++) {
        load_wav_clip(sfx_files[i], &g_audio.sfx_clips[i]);
    }
    load_wav_clip("bgm_wii_menu.wav", &g_audio.bgm_menu);
    load_wav_clip("bgm_wii_shop.wav", &g_audio.bgm_shop);
    static const char *jingle_files[JINGLE_COUNT] = {
        "jingle_photo.wav", "jingle_shop.wav", "jingle_forecast.wav",
        "jingle_news.wav", "jingle_mii.wav", "jingle_checkmii.wav"
    };
    for (int i = 0; i < JINGLE_COUNT; i++) {
        load_wav_clip(jingle_files[i], &g_audio.jingles[i]);
    }

    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = SAMPLE_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = audio_callback;

    g_audio.dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio.dev == 0) {
        return false;
    }
    g_audio.initialized = true;
    SDL_PauseAudioDevice(g_audio.dev, 0);
    return true;
}

void audio_shutdown(void) {
    if (g_audio.initialized) {
        SDL_CloseAudioDevice(g_audio.dev);
        g_audio.initialized = false;
    }
    for (int i = 0; i < 8; i++) {
        free_wav_clip(&g_audio.sfx_clips[i]);
    }
    free_wav_clip(&g_audio.bgm_menu);
    free_wav_clip(&g_audio.bgm_shop);
    for (int i = 0; i < JINGLE_COUNT; i++) {
        free_wav_clip(&g_audio.jingles[i]);
    }
}

void audio_play_sfx(SfxId id) {
    int idx = (int)id;
    if (idx >= 0 && idx < 8) {
        float gain = (id == SFX_HOVER) ? 0.55f : 0.78f;
        if (trigger_wav_sfx(&g_audio.sfx_clips[idx], gain)) {
            return;
        }
    }
    switch (id) {
        case SFX_BOOT:
            add_voice(523.25, 523.25, 0.00, 0.34, 0.22, 1);
            add_voice(659.25, 659.25, 0.08, 0.36, 0.22, 1);
            add_voice(783.99, 783.99, 0.16, 0.44, 0.24, 0);
            add_voice(1046.5, 1046.5, 0.25, 0.65, 0.22, 1);
            break;
        case SFX_HOVER:
            add_voice(1320.0, 1480.0, 0.00, 0.038, 0.09, 0);
            break;
        case SFX_KEY:
            add_voice(1180.0, 1340.0, 0.00, 0.045, 0.12, 0);
            break;
        case SFX_SELECT:
            add_voice(880.00, 880.00, 0.00, 0.12, 0.20, 1);
            add_voice(1174.6, 1174.6, 0.045, 0.24, 0.22, 1);
            break;
        case SFX_BACK:
            add_voice(698.46, 523.25, 0.00, 0.15, 0.18, 1);
            add_voice(440.00, 392.00, 0.05, 0.20, 0.16, 0);
            break;
        case SFX_ZOOM:
            add_voice(440.00, 880.00, 0.00, 0.20, 0.18, 0);
            add_voice(1046.5, 1318.5, 0.06, 0.28, 0.18, 1);
            break;
        case SFX_PAGE_FLIP:
            add_voice(620.0, 960.0, 0.00, 0.11, 0.14, 0);
            break;
        case SFX_ERROR:
            add_voice(260.0, 220.0, 0.00, 0.12, 0.20, 1);
            add_voice(220.0, 180.0, 0.13, 0.16, 0.20, 1);
            break;
    }
}

void audio_play_channel_jingle(int chan_type) {
    int ji = -1;
    switch (chan_type) {
        case CHAN_PHOTO:    ji = JINGLE_PHOTO; break;
        case CHAN_SHOP:     ji = JINGLE_SHOP; break;
        case CHAN_FORECAST: ji = JINGLE_FORECAST; break;
        case CHAN_NEWS:     ji = JINGLE_NEWS; break;
        case CHAN_MII:      ji = JINGLE_MII; break;
        case CHAN_CHECKMII: ji = JINGLE_CHECKMII; break;
        default:            ji = -1; break;
    }
    if (!g_audio.initialized) return;
    SDL_LockAudioDevice(g_audio.dev);
    if (ji >= 0 && ji < JINGLE_COUNT && g_audio.jingles[ji].samples && g_audio.jingles[ji].frames > 0) {
        g_audio.jingle_idx = ji;
        g_audio.jingle_pos = 0;
        g_audio.jingle_active = true;
    } else {
        g_audio.jingle_active = false;
    }
    SDL_UnlockAudioDevice(g_audio.dev);
}

void audio_stop_channel_jingle(void) {
    if (!g_audio.initialized) return;
    SDL_LockAudioDevice(g_audio.dev);
    g_audio.jingle_active = false;
    SDL_UnlockAudioDevice(g_audio.dev);
}

void audio_set_ambient_enabled(bool enabled) {
    if (!g_audio.initialized) {
        g_audio.ambient_enabled = enabled;
        return;
    }
    SDL_LockAudioDevice(g_audio.dev);
    g_audio.ambient_enabled = enabled;
    SDL_UnlockAudioDevice(g_audio.dev);
}

void audio_set_sfx_enabled(bool enabled) {
    if (!g_audio.initialized) {
        g_audio.sfx_enabled = enabled;
        return;
    }
    SDL_LockAudioDevice(g_audio.dev);
    g_audio.sfx_enabled = enabled;
    SDL_UnlockAudioDevice(g_audio.dev);
}

void audio_set_music_mode(int mode) {
    if (g_audio.music_mode == mode) return;
    if (!g_audio.initialized) {
        g_audio.music_mode = mode;
        return;
    }
    SDL_LockAudioDevice(g_audio.dev);
    g_audio.music_mode = mode;
    if (mode == 1) {
        g_audio.shop_time = 0.0;
        g_audio.bgm_shop_pos = 0;
    }
    SDL_UnlockAudioDevice(g_audio.dev);
}

void audio_pause(bool paused) {
    if (g_audio.initialized) {
        SDL_PauseAudioDevice(g_audio.dev, paused ? 1 : 0);
    }
}
