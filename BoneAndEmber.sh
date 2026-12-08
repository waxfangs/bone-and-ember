#!/bin/bash
# Bone and Ember - a dungeon crawler for the TrimUI Brick
GAMEDIR="$(cd "$(dirname "$0")/boneandember" && pwd)"
cd "$GAMEDIR" || exit 1
chmod +x ./boneandember
./boneandember > "$GAMEDIR/log.txt" 2>&1
