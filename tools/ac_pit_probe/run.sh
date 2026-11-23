#!/bin/zsh
# Starts the original with the user's race.ini (as tools/ac_input/
# session_shot.sh does), runs ac_pit_probe.exe <seconds> after log.txt's
# TIME TO INIT, prints its output and closes the game.
#
#   tools/ac_pit_probe/run.sh [seconds after load, default 4]
#
# Steam for Windows must already run in the bottle.
zmodload zsh/datetime
root=${0:A:h:h:h}
delay=${1:-4}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
docs=~/Documents/"Assetto Corsa"
cd "$root"
marker=$(mktemp)
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe" > /dev/null 2>&1 &
game=$!
start=$EPOCHREALTIME
until [[ "$docs/logs/log.txt" -nt $marker ]] && grep -q "TIME TO INIT" "$docs/logs/log.txt"; do
  sleep 0.5
  (( EPOCHREALTIME - start > 120 )) && { print "no TIME TO INIT in 120 s" >&2; break; }
done
loaded=$EPOCHREALTIME
while (( EPOCHREALTIME - loaded < delay )); do sleep 0.1; done
$C/wine --bottle assettocorsa build/windows/ac_pit_probe.exe 2>&1
$C/wine --bottle assettocorsa build/windows/ac_key.exe close > /dev/null 2>&1
sleep 3
$C/wine --bottle assettocorsa taskkill /im acs.exe /f > /dev/null 2>&1 || true
wait $game 2>/dev/null || true
rm -f $marker
