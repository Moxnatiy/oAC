#!/bin/zsh
# One run of the original's benchmark (docs/research/04-benchmark.md) with the
# shared-memory pages logged: race.ini gets [BENCHMARK] ACTIVE=1 (a backup is
# kept and put back), acs.exe is started in the bottle, ac_shm_log logs from
# the moment the pages exist, and the game is closed after the log ends.
#
#   tools/ac_input/bench_capture.sh <out.oacshm> [seconds to log]
#
# The path is relative to the repository (the bottle sees it as Y:\…). Steam
# for Windows must already run in the bottle.
set -e
root=${0:A:h:h:h}
out=$1
seconds=${2:-90}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
ini=~/Documents/"Assetto Corsa"/cfg/race.ini
log=~/Documents/"Assetto Corsa"/logs/log.txt
win() { print -r -- "Y:\\Documents\\project\\OpenAsetto\\${1//\//\\}"; }
cd "$root"
cp "$ini" "$ini.bench-backup"
trap 'mv "$ini.bench-backup" "$ini"' EXIT
print -r -- $'\n[BENCHMARK]\nACTIVE=1' >> "$ini"
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe" > /dev/null 2>&1 &
game=$!
$C/wine --bottle assettocorsa build/windows/ac_shm_log.exe "$(win $out)" $seconds > "${out%.oacshm}.logger.txt" 2>&1
cp "$log" "${out%.oacshm}.log.txt"
$C/wine --bottle assettocorsa taskkill /im acs.exe /f > /dev/null 2>&1 || true
wait $game 2>/dev/null || true
echo "wrote $out"
