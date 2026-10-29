#!/bin/zsh
# A driven case of the original (docs/research/06-driven-case.md): with
# acs.exe already running in the bottle and its controls unlocked (the ESC
# menu's Drive pressed once), log the physics page, put car 0 back on its
# pit spot (tools/ac_command.py pit — a bit-reproducible start), wait, then
# play an ac_input script into the game.
#
#   tools/ac_input/drive_case.sh <out.oacshm> <input script> [seconds to log] [rest seconds] [--restart]
#
# Both paths are relative to the repository (the bottle sees it as Y:\…).
set -e
root=${0:A:h:h:h}
out=$1
script=$2
seconds=${3:-60}
rest=${4:-10}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
# print -r: zsh's echo would read "\c" in "\captures" as an escape.
win() { print -r -- "Y:\\Documents\\project\\OpenAsetto\\${1//\//\\}"; }
cd "$root"
# --restart: first `restart` the session (RaceManager::setCurrentSession locks
# the controls: brake 1, as in the measured rest runs) and let it settle 45 s,
# so the respawn starts from the state ours reproduces bit for bit; the
# script then unlocks with the ESC menu's Drive (a click).
if [[ $5 == --restart ]]; then
  python3 tools/ac_command.py restart
  sleep 45
elif [[ $5 == --wait ]]; then
  # --wait n: a fresh session (locked) left n seconds before the respawn.
  sleep $6
fi
$C/wine --bottle assettocorsa build/windows/ac_shm_log.exe "$(win $out)" $seconds > "${out%.oacshm}.logger.txt" 2>&1 &
logger=$!
sleep 2
python3 tools/ac_command.py pit
sleep $rest
$C/wine --bottle assettocorsa build/windows/ac_input.exe "$(win $script)" | tee "${out%.oacshm}.input.txt"
wait $logger
echo "wrote $out"
