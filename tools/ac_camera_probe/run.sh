#!/bin/zsh
# One shot of the original with its scene camera: acs.exe is started in the
# bottle with the user's race.ini (as tools/ac_input/session_shot.sh does);
# <seconds> after log.txt's TIME TO INIT, ac_camera_probe.exe presses F8 and
# writes the camera of that frame; the shot, the camera file and log.txt go
# to <out dir>; the game is closed.
#
#   tools/ac_camera_probe/run.sh <out dir> [seconds after load, default 4] [vk…]
#
# Each vk (e.g. 0x70, F1: the cockpit camera) is posted to the game with
# ac_key.exe one second after TIME TO INIT, in order, a second apart.
#
# Then: openasetto --camera <out dir>/camera.txt --screenshot ours.bmp, and
# tools/frame_diff.py against the shot.
#
# Steam for Windows must already run in the bottle.
zmodload zsh/datetime
root=${0:A:h:h:h}
out=${1:?out dir}
delay=${2:-4}
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa"
docs=~/Documents/"Assetto Corsa"
mkdir -p "$out"
out=${out:A}
cd "$root"
# The shot lossless: ScreenCapturer's ctor reads system/cfg/assetto_corsa.ini
# [SCREENSHOT] FORMAT (PNG → imageFormat 1, JPG → 0, BMP → 2; the install
# has JPG), and kglSaveScreenCapture (0x1400187b0) maps 0 → D3DX11's JPG,
# 2 → BMP, 3 → DDS, anything else (1, "PNG" too) → JPG — so BMP is the only
# lossless one. The file is switched to BMP for this run and put back after.
acini="$G/system/cfg/assetto_corsa.ini"
cp "$acini" "$out/.assetto_corsa.ini.orig"
trap 'cp "$out/.assetto_corsa.ini.orig" "$acini" && rm -f "$out/.assetto_corsa.ini.orig"' EXIT
sed 's/^FORMAT=JPG/FORMAT=BMP/' "$out/.assetto_corsa.ini.orig" > "$acini"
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
for vk in "${@:3}"; do
  sleep 1
  $C/wine --bottle assettocorsa build/windows/ac_key.exe "$vk" > /dev/null 2>&1
done
while (( EPOCHREALTIME - loaded < delay )); do sleep 0.1; done
# The probe writes through the bottle's view of the Mac's file system (Z:).
$C/wine --bottle assettocorsa build/windows/ac_camera_probe.exe "Z:${out//\//\\}\\camera.txt" 2>&1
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
