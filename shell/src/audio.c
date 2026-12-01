#include "audio.h"
#include <SDL.h>
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SAMPLE_RATE 44100
#define MAX_VOICES 12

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
    SDL_AudioDeviceID dev;
    bool initialized;
    bool ambient_enabled;
    bool sfx_enabled;
    double ambient_time;
    Voice voices[MAX_VOICES];
} AudioState;

static AudioState g_audio = {0};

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

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int frames = len / (2 * (int)sizeof(int16_t));
    double dt = 1.0 / (double)SAMPLE_RATE;

    for (int f = 0; f < frames; f++) {
        double sample = 0.0;

        /* Warm breathing Wii-inspired ambient glass pad */
        if (g_audio.ambient_enabled) {
            double t = g_audio.ambient_time;
            double lfo1 = 0.5 + 0.5 * sin(2.0 * M_PI * 0.07 * t);
            double lfo2 = 0.5 + 0.5 * sin(2.0 * M_PI * 0.045 * t + 1.2);
            double pad1 = sin(2.0 * M_PI * 174.61 * t); /* F3 */
            double pad2 = sin(2.0 * M_PI * 261.63 * t); /* C4 */
            double pad3 = sin(2.0 * M_PI * 329.63 * t) * lfo1; /* E4 */
            double pad4 = sin(2.0 * M_PI * 392.00 * t) * lfo2; /* G4 */
            sample += (0.28 * pad1 + 0.24 * pad2 + 0.18 * pad3 + 0.14 * pad4) * 0.05;
            g_audio.ambient_time += dt;
            if (g_audio.ambient_time > 1000.0) g_audio.ambient_time -= 1000.0;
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
            sample += synth_wave(v->wave_type, v->phase) * env * v->amp;
        }

        if (sample > 0.95) sample = 0.95;
        if (sample < -0.95) sample = -0.95;
        int16_t pcm = (int16_t)(sample * 32000.0);
        out[f * 2] = pcm;
        out[f * 2 + 1] = pcm;
    }
}

bool audio_init(void) {
    memset(&g_audio, 0, sizeof(g_audio));
    g_audio.ambient_enabled = true;
    g_audio.sfx_enabled = true;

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
}

void audio_play_sfx(SfxId id) {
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

void audio_pause(bool paused) {
    if (g_audio.initialized) {
        SDL_PauseAudioDevice(g_audio.dev, paused ? 1 : 0);
    }
}
