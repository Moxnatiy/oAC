#!/bin/zsh
# The original's own screenshots of a session after loading: acs.exe is
# started in the bottle with the user's race.ini; once log.txt says TIME TO
# INIT, F8 (Sim::onKeyDown → ScreenCapturer::takeScreen, tools/ac_key) is
# pressed at each of the given delays; the shots from Documents/Assetto
# Corsa/screens and the log are copied out, and the game is closed. The
# shot is the game's back buffer: no screen permission needed, and it does
# not matter which window is in front.
#
#   tools/ac_input/session_shot.sh <out dir> <seconds after load>...
#
# Steam for Windows must already run in the bottle.
zmodload zsh/datetime
root=${0:A:h:h:h}
out=${1:?out dir}
shift
delays=(${@:-3})
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
docs=~/Documents/"Assetto Corsa"
mkdir -p "$out"
cd "$root"
marker=$(mktemp)
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe" > /dev/null 2>&1 &
game=$!
# log.txt is rewritten by the new run: wait for its TIME TO INIT.
start=$EPOCHREALTIME
until [[ "$docs/logs/log.txt" -nt $marker ]] && grep -q "TIME TO INIT" "$docs/logs/log.txt"; do
  sleep 0.5
  (( EPOCHREALTIME - start > 120 )) && { print "no TIME TO INIT in 120 s" >&2; break; }
done
loaded=$EPOCHREALTIME
for d in $delays; do
  while (( EPOCHREALTIME - loaded < d )); do sleep 0.1; done
  $C/wine --bottle assettocorsa build/windows/ac_key.exe 0x77 > /dev/null 2>&1
done
sleep 2
for f in "$docs/screens"/*(N.); do
  [[ "$f" -nt $marker ]] && cp "$f" "$out/"
done
cp "$docs/logs/log.txt" "$out/log.txt"
$C/wine --bottle assettocorsa build/windows/ac_key.exe close > /dev/null 2>&1
sleep 3
$C/wine --bottle assettocorsa taskkill /im acs.exe /f > /dev/null 2>&1 || true
wait $game 2>/dev/null || true
rm -f $marker
ls "$out"
