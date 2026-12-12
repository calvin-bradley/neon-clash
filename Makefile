# Native build (Raspberry Pi or Linux PC). Point RAYLIB at a raylib 5.5 src folder
# built with PLATFORM=PLATFORM_DESKTOP_SDL (see README).
RAYLIB ?= ../raylib/src
CC ?= cc
CFLAGS ?= -O2
SDL_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null)
SDL_LIBS := $(shell sdl2-config --libs 2>/dev/null || echo -lSDL2)

neonclash: src/*.c src/*.h
	$(CC) $(CFLAGS) -std=gnu99 -D_GNU_SOURCE -Wno-unused-function -I$(RAYLIB) -Isrc $(SDL_CFLAGS) \
		src/main.c $(RAYLIB)/libraylib.a $(SDL_LIBS) -lm -ldl -lpthread -o $@

clean:
	rm -f neonclash

.PHONY: clean
