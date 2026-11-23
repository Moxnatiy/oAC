#!/bin/zsh
# A driven lap of the original with its lap timer read live — lap3's
# procedure (docs/research/06-driven-case.md, fourth pass) plus
# ac_transponder_probe: acs.exe started with the user's cfg (race.ini,
# assists.ini, controls.ini — check they equal captures/lap_case/'s), the ESC
# menu's Drive clicked, 30 s, then the probe and drive_case.sh (the bot on
# magione's AI line, two loggers, the respawn), the ODE world dumped for the
# rear toe anchors, log.txt kept, the game closed.
#
#   tools/ac_transponder_probe/lap_case.sh <out dir inside the repository> [drive seconds, default 175]
#
# Steam for Windows must already run in the bottle.
zmodload zsh/datetime
root=${0:A:h:h:h}
out=${1:?out dir}
drive=${2:-175}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
docs=~/Documents/"Assetto Corsa"
win() { print -r -- "Y:\\Documents\\project\\OpenAsetto\\${1//\//\\}"; }
cd "$root"
mkdir -p "$out"
marker=$(mktemp)
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe" > /dev/null 2>&1 &
game=$!
start=$EPOCHREALTIME
until [[ "$docs/logs/log.txt" -nt $marker ]] && grep -q "TIME TO INIT" "$docs/logs/log.txt"; do
  sleep 0.5
  (( EPOCHREALTIME - start > 120 )) && { print "no TIME TO INIT in 120 s" >&2; break; }
done
sleep 3
$C/wine --bottle assettocorsa build/windows/ac_input.exe "$(win captures/lap_case/unlock.txt)"
sleep 30
$C/wine --bottle assettocorsa build/windows/ac_transponder_probe.exe $((drive + 20)) > "$out/transponder.txt" 2>&1 &
probe=$!
tools/ac_input/drive_case.sh "$out/orig.oacshm" captures/lap_case/magione.drive $drive 10
$C/wine --bottle assettocorsa build/windows/ac_world_dump.exe "$(win $out/orig_world.case)"
wait $probe 2>/dev/null || true
cp "$docs/logs/log.txt" "$out/log.txt"
$C/wine --bottle assettocorsa build/windows/ac_key.exe close > /dev/null 2>&1
sleep 3
$C/wine --bottle assettocorsa taskkill /im acs.exe /f > /dev/null 2>&1 || true
wait $game 2>/dev/null || true
rm -f $marker
ls "$out"
