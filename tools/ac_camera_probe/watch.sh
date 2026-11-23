#!/bin/zsh
# The scene camera's matrix history from the game's start (ac_camera_probe
# --watch): acs.exe started with the user's race.ini, the watcher alongside
# for <seconds>, its output and log.txt to <out dir>, the game closed.
#
#   tools/ac_camera_probe/watch.sh <out dir> [seconds, default 40]
#
# Steam for Windows must already run in the bottle.
root=${0:A:h:h:h}
out=${1:?out dir}
secs=${2:-40}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
docs=~/Documents/"Assetto Corsa"
mkdir -p "$out"
cd "$root"
$C/wine --bottle assettocorsa build/windows/ac_camera_probe.exe --watch $secs > "$out/watch.txt" 2>&1 &
watcher=$!
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe" > /dev/null 2>&1 &
game=$!
wait $watcher
cp "$docs/logs/log.txt" "$out/log.txt"
$C/wine --bottle assettocorsa build/windows/ac_key.exe close > /dev/null 2>&1
sleep 3
$C/wine --bottle assettocorsa taskkill /im acs.exe /f > /dev/null 2>&1 || true
wait $game 2>/dev/null || true
