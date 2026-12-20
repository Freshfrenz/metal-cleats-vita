#!/bin/bash
# Exports a level from MetalCleats2 and converts its textures.
#   tools/export_all.sh <MetalCleats2 dir> <scene res path> <name>
set -e
SRC=$1; SCENE=$2; NAME=$3
HERE=$(cd "$(dirname "$0")/.." && pwd)
timeout 300 godot --headless --path "$SRC" --script "$HERE/tools/export_level.gd" -- "$SCENE" "$HERE/data/levels/$NAME.mcl" "$HERE/data/levels/$NAME.tex" 2>&1 | grep EXPORT
python3 "$HERE/tools/convert_textures.py" "$SRC" "$HERE/data/levels/$NAME.tex" "$HERE/data/tex" > /dev/null
python3 "$HERE/tools/convert_sprites.py" "$SRC" "$HERE/data/sprites" teen_hoodie_hair_buzzed_n_8c6140 $(cat "$HERE/data/levels/$NAME.looks") > /dev/null
python3 "$HERE/tools/convert_text.py" "$SRC" "${NAME#level}" "$HERE/data/text/$NAME.txt" > /dev/null
