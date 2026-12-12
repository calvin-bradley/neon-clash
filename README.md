# NEON CLASH

A neon arcade for two, built for the **Raspberry Pi 5 running Batocera**, and it also runs on **Windows**. Four games in one: a twin-stick versus shooter, an endless co-op survival shooter, air hockey and breakout. Grab a mate and two pads.

Written in C with raylib. It runs natively on the Pi 5's GPU (OpenGL ES 2), at 60 fps with bloom, screen shake, a warping background grid and synth music made in code. Nothing to install apart from the game itself.

![Game picker](docs/games.jpg)

## The games

**Shooter Versus.** A 1v1 twin-stick duel. Drain their health bar to take the round. Shots bounce off walls, and after 45 seconds the zone starts closing in. There are 7 arenas, some with moving walls. No second player? Play the CPU on easy, normal or hard.

**Shooter Co-op.** Endless waves, side by side.
- You each have 5 health, and a healing tether links your ships when you stay close.
- When one of you goes down, the other has a few seconds to revive them.
- Spare ships bring you back. If your partner is out for good and you earn a ship, they come straight back in.
- There's a new map every wave, with walls that slide, orbit and sweep.
- Pick from 4 difficulty levels, from Casual up to Insane.
- Every 10th wave brings a boss, and mini bosses turn up in between.

![Co-op](docs/coop.jpg)

| | |
|---|---|
| ![Warden boss](docs/warden.jpg) | ![Hydra boss](docs/hydra.jpg) |

Bosses rotate every 10 waves and get tougher each time round:
- **Overmind.** A spinning shield with three gaps. Shoot through the gaps.
- **Warden.** Sweeping laser beams, aimed bursts, and it teleports.
- **Hydra.** Armoured while its pods live. Kill the pods to expose the core before they grow back.

Mini bosses:
- **Brute.** Armoured front. Hit it from the side or from behind.
- **Twins.** A laser runs between them. Kill one and the other goes berserk.
- **Hive.** Keeps pumping out swarmers.

**Air Hockey.** First to 5, 7 or 11. You can turn on multi-puck, a gravity vortex in the middle, and power-ups: big striker, wide goal, ghost puck and multi puck. Play against a friend or the CPU.

![Air hockey](docs/hockey.jpg)

**Breakout.** Play solo, co-op, or with a CPU partner. Levels are generated without end, with tough, explosive and steel bricks, sliding rows, 8 power-up capsules and combo chains.

![Breakout](docs/breakout.jpg)

The other bits:
- Each player has their own score as well as the team total.
- There are separate solo and co-op high score tables, and co-op entries take both players' initials.
- 8 music tracks are built in, with a jukebox. You can also play your own music.

## Install on Batocera (Raspberry Pi 5)

1. Download `NeonClash-v1.3-Batocera-Pi5.zip` from the [Releases](../../releases) page and unzip it.
2. Copy the contents of the `ports` folder (`NeonClash.sh`, `NeonClash.sh.keys` and the `NeonClash` folder) into `/userdata/roms/ports/` on your Batocera box.
   - **Windows:** open `\\BATOCERA\share\roms\ports` in File Explorer.
   - **Mac:** in Finder press Cmd+K, enter `smb://batocera.local/share`, then open `roms/ports`.
   - **SSH:** `scp -r NeonClash.sh NeonClash.sh.keys NeonClash root@batocera.local:/userdata/roms/ports/` (the password is `linux`).
3. On the Pi, go to Start > Game Settings > Update Gamelists.
4. NEON CLASH is now under **Ports**.

To update, copy the new files over the old ones. Your settings and high scores live in `NeonClash/neonclash.cfg`, which isn't in the zip, so they're kept.

It was built and tested for the Pi 5. It uses the SDL2 that ships with Batocera, so there's nothing else to install. It might run on a Pi 4 too, but that hasn't been tested. If it's slow, set Render Scale or Bloom lower in Settings.

## Play on Windows

1. Download `NeonClash-v1.3-Windows.zip` from [Releases](../../releases).
2. Unzip it somewhere you can write to, such as the Desktop or Documents. Don't use Program Files, because the game saves settings in its own folder.
3. Double-click `NeonClash.exe`. Keep `SDL2.dll` next to it.

The game isn't code-signed, so Windows may show "Windows protected your PC" the first time. Click **More info**, then **Run anyway**.

It runs fullscreen. Press **F11** to switch to a window, or start it with `NeonClash.exe --windowed`. Gamepads and the keyboard both work. Players take pads first, then the keyboard, so with one pad plugged in the pad is player 1 and the keyboard is player 2.

## Controls

| | Gamepad | Keyboard (player 1) |
|---|---|---|
| Move | Left stick | W A S D |
| Aim and fire | Right stick | Arrow keys |
| Dash | A | Space |
| Menus | D-pad / stick, A select, B back | Arrows, Enter, Backspace |
| Pause | Start | P / Esc |
| Quit | Hold Select + Start for 1 second, or Hotkey + Start | EXIT on the title menu |
| Fullscreen / window (PC) | | F11 |

Xbox, PlayStation and 8BitDo pads work out of the box. Pads that SDL doesn't know can be mapped by dropping a `gamecontrollerdb.txt` into the `NeonClash` folder.

## Troubleshooting

- **It doesn't show up under Ports.** Make sure `NeonClash.sh` sits directly in `roms/ports` and not in `roms/ports/ports`, then Update Gamelists again.
- **Black screen, then straight back to the menu.** Over SSH, run `chmod +x /userdata/roms/ports/NeonClash.sh /userdata/roms/ports/NeonClash/neonclash`.
- **Anything else.** Every run writes `NeonClash/log.txt`. Open an issue and attach it, along with your Batocera version.

## Building from source

The code is a unity build of plain C99 (`src/main.c` includes the rest). The fonts are embedded as headers. It needs [raylib 5.5](https://github.com/raysan5/raylib) built for the SDL2 platform with OpenGL ES 2, plus SDL2.

On a Pi or any Linux box:

```sh
# raylib, built once
git clone --branch 5.5 --depth 1 https://github.com/raysan5/raylib
make -C raylib/src PLATFORM=PLATFORM_DESKTOP_SDL GRAPHICS=GRAPHICS_API_OPENGL_ES2 \
     CUSTOM_CFLAGS="-DRL_DEFAULT_BATCH_BUFFERS=3 -DRL_DEFAULT_BATCH_BUFFER_ELEMENTS=8192"

# the game
make RAYLIB=raylib/src
./neonclash
```

On a desktop PC you can build raylib with `GRAPHICS=GRAPHICS_API_OPENGL_33` instead.

The release binary is cross-compiled for aarch64 with `zig cc` against glibc 2.28, so it runs on Batocera's older glibc. `tools/cross-build.sh` shows how. It has paths from the original build machine, so edit those first.

The Windows build is cross-compiled with `zig cc` too. See `tools/build-windows.sh`. It uses desktop OpenGL 3.3 (`-DNC_GL33` switches the shaders to GLSL 330) and links SDL2 as a DLL.

Headless test modes (`--test <frames> <scenario>`) take screenshots, run balance sims and record video. See `src/main.c`.

## Credits

Made by Calvin Bradley with Claude (Anthropic).

Fonts: [Orbitron](https://fonts.google.com/specimen/Orbitron) and [Rajdhani](https://fonts.google.com/specimen/Rajdhani), under the SIL Open Font License (`assets/OFL.txt`). Built with [raylib](https://www.raylib.com/) and [SDL2](https://www.libsdl.org/).

Code licensed under the MIT License. See `LICENSE`.
