#!/bin/zsh
# The original's loading screen, for comparison with ours: acs.exe is started
# in the bottle with the user's race.ini, the screen is captured every 0.4 s
# while it loads (macOS `screencapture`; the original runs windowed at the
# desktop resolution), then the game is closed and its log.txt kept beside
# the frames.
#
#   tools/ac_input/splash_capture.sh <out dir> [seconds]
#
# `screencapture` needs the Screen Recording permission for the process that
# runs this script (System Settings → Privacy & Security). A capture from
# inside the bottle (GDI BitBlt of the screen DC) gives black frames: Wine's
# GDI does not see the D3D11 swap chain on macOS
# (docs/research/01-running-the-original.md). Steam for Windows must already
# run in the bottle.
root=${0:A:h:h:h}
out=${1:?out dir}
seconds=${2:-14}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
log=~/Documents/"Assetto Corsa"/logs/log.txt
mkdir -p "$out"
cd "$root"
if ! screencapture -x "$out/permission_check.png" 2>/dev/null; then
  print "screencapture failed: Screen Recording permission is missing" >&2
  exit 1
fi
rm -f "$out/permission_check.png"
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe" > /dev/null 2>&1 &
game=$!
start=$EPOCHREALTIME
n=0
while (( EPOCHREALTIME - start < seconds )); do
  screencapture -x "$out/frame_$(printf %03d $n).png"
  n=$((n + 1))
  sleep 0.4
done
cp "$log" "$out/log.txt"
$C/wine --bottle assettocorsa taskkill /im acs.exe /f > /dev/null 2>&1 || true
wait $game 2>/dev/null || true
print "$n frames in $out"
