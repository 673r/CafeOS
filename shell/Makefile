CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L
SDL_CFLAGS := $(shell pkg-config --cflags sdl2 SDL2_ttf 2>/dev/null || echo "-I/usr/include/SDL2")
SDL_LIBS := $(shell pkg-config --libs sdl2 SDL2_ttf 2>/dev/null || echo "-lSDL2 -lSDL2_ttf")

SRCS = src/main.c src/audio.c src/state.c src/sys_backend.c src/ui_render.c src/cafe_ipc.c src/assets.c
OBJS = $(patsubst src/%.c,build/%.o,$(SRCS))
TARGET = build/cafeos-shell

.PHONY: all clean

all: $(TARGET)

build:
	mkdir -p build

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) $(SDL_CFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@ $(SDL_LIBS) -lpng -lm -lX11

clean:
	rm -rf build
