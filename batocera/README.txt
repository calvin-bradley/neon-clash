NEON CLASH v1.3 - a neon arcade for two on Raspberry Pi 5 + Batocera

GAMES
  Shooter Versus    1v1 twin-stick duel, 7 arenas (2 with moving walls), CPU opponent if there's no second pad
  Shooter Co-op     endless waves, 5 health each, healing tether, revives, a new map every wave,
                    4 difficulty levels, 3 bosses and 3 mini bosses
  Air Hockey        1v1 or vs CPU, multi-puck, gravity vortex and power-up options
  Breakout          solo or co-op, generated levels, chain explosions, 8 capsule types

  In both co-op games each player has their own score as well as the team total, and
  solo and co-op runs have separate high score tables (co-op entries take both initials).

INSTALL / UPDATE
  Copy NeonClash.sh, NeonClash.sh.keys and the NeonClash folder into /userdata/roms/ports/
  (network share: \\BATOCERA\share\roms\ports). Updating from an older version: just overwrite.
  Your settings, high scores and records in neonclash.cfg are kept.
  Then in EmulationStation: Start > Game Settings > Update Gamelists.

WHAT'S NEW IN 1.3
  Co-op: if your partner is out of the game and you earn an extra ship, they come straight back.
  Every boss kill now gives the team an extra ship.
  Three bosses that rotate every 10 waves, getting tougher each time round:
    OVERMIND (shoot through the shield gaps), WARDEN (sweeping laser beams, teleports),
    HYDRA (kill its pods to expose the core before they grow back).
  Mini bosses turn up mid-wave on waves 7, 13, 17, 23 ...:
    BRUTE (armoured front, hit it from the side or behind), TWINS (laser between them,
    kill one and the other goes berserk), HIVE (keeps spawning swarmers).
  Air hockey: fixed the puck sometimes not coming back after a goal.

WHAT'S NEW IN 1.2
  Co-op difficulty: CASUAL (the old 1.1 balance), NORMAL (new default), HARD, INSANE.
    Tougher enemies, slower heals and revives, fewer spare ships as you go up.
    Higher levels score more, and the high score table shows the level each run was on.
  Elite enemies with a gold ring: more health, faster, worth 3x.
  New enemies: Chargers (wave 5+, flash then dash) and Snipers (wave 8+, red laser then a fast shot).
  The OVERMIND boss every 10th wave. Its shield has three gaps; shoot through them.
  More moving walls: 4 new co-op maps (Pistons, Orbit, Sweeper, Sliders) that come up more often,
    and 2 new versus arenas (Pistons, Orbit).
  Every music track now has its own melody and lead sound.

QUIT
  Hold SELECT + START for one second (or HOTKEY + START), or Exit Game in the menu.

PERFORMANCE
  Settings > Show FPS shows FPS, CPU time per frame and the current render resolution.
  Render Scale AUTO (the default) drops resolution a notch if the game can't hold 60.

MUSIC
  Settings > Music: AUTO picks a track per game/map, or pick one of 8 tracks, SHUFFLE,
  or MY MUSIC (your own OGG/MP3/WAV files in NeonClash/music). Try them in the Jukebox.

FILES
  neonclash.cfg   settings, high scores and records (created on first run)
  log.txt         output from the last run - send this if anything goes wrong

Fonts: Orbitron and Rajdhani, SIL Open Font License (see FONTS-OFL.txt).
