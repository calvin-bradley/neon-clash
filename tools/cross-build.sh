#!/bin/sh
# Builds x86 test binary and aarch64 Pi 5 binary
# Paths are from the original build machine: edit RL, the SDL include/lib paths and the zig wrapper for yours.
set -e
RL=/home/claude/raylib/src
INC="-I$RL -I/home/claude/sdl-arm/include/SDL2 -Isrc"
mkdir -p out
gcc -O2 -g -Wall -Wno-unused-function -Wno-misleading-indentation -std=gnu99 -D_GNU_SOURCE $INC src/main.c /home/claude/build/x86/libraylib.a /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 -lm -ldl -lpthread -o out/neonclash-x86
/home/claude/tc/zcc-arm -O2 -mcpu=cortex_a76 -std=gnu99 -D_GNU_SOURCE -Wno-unused-function $INC src/main.c /home/claude/build/arm/libraylib.a -L/home/claude/sdl-arm/lib -lSDL2-2.0 -lm -ldl -lpthread -s -o out/neonclash
echo OK
