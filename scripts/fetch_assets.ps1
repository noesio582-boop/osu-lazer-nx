$ErrorActionPreference = "Stop"
$base = "https://raw.githubusercontent.com/ppy/osu-resources/master/osu.Game.Resources"
$dirs = @(
  "romfs\textures\icons", "romfs\textures\gameplay",
  "romfs\samples\menu", "romfs\samples\songselect", "romfs\samples\ui",
  "romfs\samples\gameplay", "romfs\samples\results",
  "romfs\tracks", "romfs\fonts"
)
foreach ($d in $dirs) { New-Item -ItemType Directory -Force -Path $d | Out-Null }

$dl = {
  param($url, $dst)
  Invoke-WebRequest -Uri $url -OutFile $dst -UseBasicParsing -Headers @{"User-Agent"="osu-lazer-nx"} -TimeoutSec 30
}

& $dl "$base/Textures/Menu/logo.png" "romfs\textures\logo.png"
& $dl "$base/Textures/Menu/menu-background-1.jpg" "romfs\textures\menu-background-1.jpg"
& $dl "$base/Textures/Menu/menu-background-2.jpg" "romfs\textures\menu-background-2.jpg"
& $dl "$base/Textures/Cursor/menu-cursor.png" "romfs\textures\menu-cursor.png"
& $dl "$base/Textures/Cursor/cursortrail.png" "romfs\textures\cursortrail.png"
foreach ($f in @("RulesetOsu","RulesetMania","audio","beatmap","clock","arrow-cycle","LeftCircle","RightCircle","add","check-circle","cross-circle")) {
  & $dl "$base/Textures/Icons/$f.png" "romfs\textures\icons\$f.png"
}
foreach ($f in @("disc","approachcircle","ring-glow","repeat-edge-piece","spinner-glow")) {
  & $dl "$base/Textures/Gameplay/osu/$f.png" "romfs\textures\gameplay\$f.png"
}
foreach ($f in @("osu-logo-select","osu-logo-heartbeat","button-hover","button-play-select","button-default-select","back-to-logo")) {
  & $dl "$base/Samples/Menu/$f.wav" "romfs\samples\menu\$f.wav"
}
foreach ($f in @("select-difficulty","confirm-selection","options-pop-in","options-pop-out")) {
  & $dl "$base/Samples/SongSelect/$f.wav" "romfs\samples\songselect\$f.wav"
}
foreach ($f in @("check-on","check-off","default-hover","default-select","generic-error")) {
  & $dl "$base/Samples/UI/$f.wav" "romfs\samples\ui\$f.wav"
}
foreach ($f in @("normal-hitnormal","normal-hitclap","normal-hitwhistle","normal-hitfinish","failsound","restart")) {
  & $dl "$base/Samples/Gameplay/$f.wav" "romfs\samples\gameplay\$f.wav"
}
& $dl "$base/Samples/Gameplay/combobreak.mp3" "romfs\samples\gameplay\combobreak.mp3"
foreach ($f in @("applause-s","applause-a","applause-b","rank-impact-pass","rank-impact-fail")) {
  & $dl "$base/Samples/Results/$f.wav" "romfs\samples\results\$f.wav"
}
& $dl "$base/Tracks/circles.osz" "romfs\tracks\circles.osz"
& $dl "https://raw.githubusercontent.com/google/fonts/main/ofl/exo2/Exo2%5Bwght%5D.ttf" "romfs\fonts\Exo2.ttf"
Write-Output "Assets downloaded successfully."
