#include <SDL.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    int info_mode = (argc > 1 && strcmp(argv[1], "--info") == 0);

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint("SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD", "0");
    if (SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        if (info_mode) {
            fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        }
        return 0;
    }

    SDL_JoystickUpdate();
    SDL_GameControllerUpdate();

    int n = SDL_NumJoysticks();
    int picked = -1;
    for (int i = 0; i < n; i++) {
        if (SDL_IsGameController(i)) {
            picked = i;
            break;
        }
    }
    if (picked < 0 && n > 0) {
        picked = 0;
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
            printf("SDL/0/%s\n", jname);
        }
    } else if (info_mode) {
        printf("count=0\n");
    }

    SDL_Quit();
    return 0;
}
