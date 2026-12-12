#!/bin/sh
# Cross-compiles NeonClash.exe for 64-bit Windows with zig cc.
# Needs: raylib 5.5 source, the SDL2 mingw dev package (SDL2-devel-2.30.x-mingw.tar.gz from
# github.com/libsdl-org/SDL/releases) and `pip install ziglang`. Edit the three paths below.
set -e
RL=/home/claude/raylib/src
SDLW=/home/claude/dl-sdlwin/SDL2-2.30.9/x86_64-w64-mingw32
OBJ=/home/claude/build/win
CC="python3 -m ziglang cc -target x86_64-windows-gnu"
mkdir -p "$OBJ" out/win
if [ ! -f "$OBJ/libraylib.a" ]; then
  for f in rcore rshapes rtextures rtext rmodels utils raudio; do
    $CC -c -O2 -std=gnu99 -DPLATFORM_DESKTOP_SDL -DGRAPHICS_API_OPENGL_33 \
      -DRL_DEFAULT_BATCH_BUFFERS=3 -DRL_DEFAULT_BATCH_BUFFER_ELEMENTS=8192 \
      -I$RL -I$SDLW/include/SDL2 -I$SDLW/include $RL/$f.c -o "$OBJ/$f.o"
  done
  python3 -m ziglang ar rcs "$OBJ/libraylib.a" "$OBJ"/*.o
fi
# SDL is linked as a DLL: its static lib clashes with raylib's maths (MatrixIdentity/MatrixMultiply)
$CC -O2 -std=gnu99 -DNC_GL33 -Wno-unused-function -I$RL -I$SDLW/include/SDL2 -I$SDLW/include -Isrc \
  src/main.c "$OBJ/libraylib.a" $SDLW/lib/libSDL2main.a $SDLW/lib/libSDL2.dll.a \
  -lwinmm -lgdi32 -luser32 -lshell32 -lopengl32 -Wl,--subsystem,windows -s -o out/win/NeonClash.exe
cp $SDLW/bin/SDL2.dll out/win/
echo OK windows
