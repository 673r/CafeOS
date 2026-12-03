#include <SDL.h>
#include <stdio.h>
#include <string.h>

static int is_real_wiimote_name(const char *name) {
    if (!name)
        return 0;
    return strstr(name, "Nintendo Wii Remote") != NULL ||
           strstr(name, "Nintendo RVL-CNT") != NULL;
}

int main(int argc, char **argv) {
    int info_mode = (argc > 1 && strcmp(argv[1], "--info") == 0);
    int all_mode = (argc > 1 && strcmp(argv[1], "--all") == 0);

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint("SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD", "0");
    if (SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_SENSOR) != 0) {
        if (info_mode) {
            fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        }
        return 0;
    }

    SDL_JoystickUpdate();
    SDL_GameControllerUpdate();

    int n = SDL_NumJoysticks();

    if (all_mode) {
        int emitted = 0;
        for (int i = 0; i < n && emitted < 4; i++) {
            const char *jname = SDL_JoystickNameForIndex(i);
            if (!jname || !jname[0] || is_real_wiimote_name(jname))
                continue;
            int has_gyro = 0;
            if (SDL_IsGameController(i)) {
                SDL_GameController *gc = SDL_GameControllerOpen(i);
                if (gc) {
#ifdef SDL_SENSOR_GYRO
                    if (SDL_GameControllerHasSensor(gc, SDL_SENSOR_GYRO))
                        has_gyro = 1;
#endif
                    SDL_GameControllerClose(gc);
                }
            }
            printf("%d|%d|SDL/%d/%s\n", emitted, has_gyro, i, jname);
            emitted++;
        }
        SDL_Quit();
        return 0;
    }

    int picked = -1;
    for (int i = 0; i < n; i++) {
        const char *jname = SDL_JoystickNameForIndex(i);
        if (is_real_wiimote_name(jname))
            continue;
        if (SDL_IsGameController(i)) {
            picked = i;
            break;
        }
    }
    if (picked < 0) {
        for (int i = 0; i < n; i++) {
            const char *jname = SDL_JoystickNameForIndex(i);
            if (!is_real_wiimote_name(jname)) {
                picked = i;
                break;
            }
        }
    }

    if (picked >= 0) {
        const char *jname = SDL_JoystickNameForIndex(picked);
        if (info_mode) {
            SDL_GameController *gc = SDL_IsGameController(picked) ? SDL_GameControllerOpen(picked) : NULL;
            char *mapping = gc ? SDL_GameControllerMapping(gc) : NULL;
            printf("count=%d picked=%d is_gc=%d name=\"%s\" mapping=\"%s\"\n",
                   n, picked, SDL_IsGameController(picked) ? 1 : 0,
                   jname ? jname : "", mapping ? mapping : "");
            if (mapping) SDL_free(mapping);
            if (gc) SDL_GameControllerClose(gc);
        } else if (jname && jname[0]) {
            printf("SDL/%d/%s\n", picked, jname);
        }
    } else if (info_mode) {
        printf("count=0\n");
    }

    SDL_Quit();
    return 0;
}
