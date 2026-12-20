#!/usr/bin/env bash
set -euo pipefail

BASE="https://raw.githubusercontent.com/ppy/osu-resources/master/osu.Game.Resources"
mkdir -p romfs/textures/icons romfs/textures/gameplay romfs/samples/menu romfs/samples/songselect romfs/samples/ui romfs/samples/gameplay romfs/samples/results romfs/tracks romfs/fonts

dl() {
  curl -fsSL "$1" -o "$2"
}

dl "$BASE/Textures/Menu/logo.png" romfs/textures/logo.png
dl "$BASE/Textures/Menu/menu-background-1.jpg" romfs/textures/menu-background-1.jpg
dl "$BASE/Textures/Menu/menu-background-2.jpg" romfs/textures/menu-background-2.jpg
dl "$BASE/Textures/Cursor/menu-cursor.png" romfs/textures/menu-cursor.png
dl "$BASE/Textures/Cursor/cursortrail.png" romfs/textures/cursortrail.png
for f in RulesetOsu RulesetMania audio beatmap clock arrow-cycle LeftCircle RightCircle add check-circle cross-circle; do
  dl "$BASE/Textures/Icons/${f}.png" "romfs/textures/icons/${f}.png"
done
for f in disc approachcircle ring-glow repeat-edge-piece spinner-glow; do
  dl "$BASE/Textures/Gameplay/osu/${f}.png" "romfs/textures/gameplay/${f}.png"
done
for f in osu-logo-select osu-logo-heartbeat button-hover button-play-select button-default-select back-to-logo; do
  dl "$BASE/Samples/Menu/${f}.wav" "romfs/samples/menu/${f}.wav"
done
for f in select-difficulty confirm-selection options-pop-in options-pop-out; do
  dl "$BASE/Samples/SongSelect/${f}.wav" "romfs/samples/songselect/${f}.wav"
done
for f in check-on check-off default-hover default-select generic-error; do
  dl "$BASE/Samples/UI/${f}.wav" "romfs/samples/ui/${f}.wav"
done
for f in normal-hitnormal normal-hitclap normal-hitwhistle normal-hitfinish failsound restart; do
  dl "$BASE/Samples/Gameplay/${f}.wav" "romfs/samples/gameplay/${f}.wav"
done
dl "$BASE/Samples/Gameplay/combobreak.mp3" romfs/samples/gameplay/combobreak.mp3
for f in applause-s applause-a applause-b rank-impact-pass rank-impact-fail; do
  dl "$BASE/Samples/Results/${f}.wav" "romfs/samples/results/${f}.wav"
done
dl "$BASE/Tracks/circles.osz" romfs/tracks/circles.osz
dl "https://raw.githubusercontent.com/google/fonts/main/ofl/exo2/Exo2%5Bwght%5D.ttf" romfs/fonts/Exo2.ttf

echo "Assets downloaded successfully."
