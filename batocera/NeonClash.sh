#!/bin/bash
# NEON CLASH - Batocera Ports launcher (Raspberry Pi 5)
GAMEDIR="/userdata/roms/ports/NeonClash"
cd "$GAMEDIR" || exit 1
chmod +x ./neonclash
./neonclash > "$GAMEDIR/log.txt" 2>&1
