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
# A script whose name ends in `.drive` holds ac_drive.exe's arguments on its
# first line instead (tools/ac_drive: the driver that follows the AI line).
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
# Two loggers at once, merged at the end (shm_log_merge): one logger drops a
# packet when all its copies were torn (06-driven-case.md); two rarely drop
# the same. A driven case needs every step's inputs.
$C/wine --bottle assettocorsa build/windows/ac_shm_log.exe "$(win $out)" $seconds > "${out%.oacshm}.logger.txt" 2>&1 &
logger=$!
$C/wine --bottle assettocorsa build/windows/ac_shm_log.exe "$(win ${out%.oacshm}.b.oacshm)" $seconds > "${out%.oacshm}.logger.b.txt" 2>&1 &
loggerB=$!
sleep 2
# The datagram is sometimes not acted on (orig_case2, orig_case3: no respawn
# in the log): check the log for the respawn's all-zero wheel loads and send
# again, up to three times.
info=build/macos-arm64-debug/tools/shm_tools/shm_log_info
for try in 1 2 3; do
  python3 tools/ac_command.py pit
  sleep 1.5
  first=$($info $out 2>/dev/null | head -1 | awk '{print $5}')
  respawn=$($info $out --stats wheelLoad --packet $first --dump 100000 2>/dev/null |
            awk '$1 ~ /^[0-9]+$/ && $2+0==0 && $3+0==0 && $4+0==0 && $5+0==0 {print $1; exit}')
  [[ -n $respawn ]] && { echo "respawn at packet $respawn"; break; }
  echo "no respawn yet (try $try)"
done
sleep $rest
if [[ $script == *.drive ]]; then
  args=("${(@Q)${(z)$(head -1 $script)}}")
  $C/wine --bottle assettocorsa build/windows/ac_drive.exe "${args[@]}" | tee "${out%.oacshm}.input.txt"
else
  $C/wine --bottle assettocorsa build/windows/ac_input.exe "$(win $script)" | tee "${out%.oacshm}.input.txt"
fi
wait $logger $loggerB
mv $out ${out%.oacshm}.a.oacshm
build/macos-arm64-debug/tools/shm_tools/shm_log_merge ${out%.oacshm}.a.oacshm ${out%.oacshm}.b.oacshm $out
echo "wrote $out"
