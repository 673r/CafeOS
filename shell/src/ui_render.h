#ifndef CAFEOS_UI_RENDER_H
#define CAFEOS_UI_RENDER_H

#include "state.h"
#include <SDL.h>
#include <stdbool.h>

#define LOGICAL_W 1280
#define LOGICAL_H 720

typedef struct UIContext UIContext;

UIContext *ui_init(SDL_Renderer *renderer);
void ui_shutdown(UIContext *ui);
void ui_render(UIContext *ui, const AppState *app, uint32_t ticks);

/* Hit-testing & interaction */
int ui_hit_test_grid(int x, int y, const AppState *app);
void ui_handle_click(AppState *app, int x, int y);
void ui_handle_hover(AppState *app, int x, int y);

#endif
