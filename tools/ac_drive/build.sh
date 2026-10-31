#!/bin/zsh
# Builds ac_drive.exe (x86-64 Windows) with mingw-w64 into build/windows/.
#   brew install mingw-w64
set -e
root=${0:A:h:h:h}
mkdir -p "$root/build/windows"
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -static \
  -I"$root/src/telemetry/include" \
  "$root/tools/ac_drive/main.cpp" -o "$root/build/windows/ac_drive.exe"
echo "$root/build/windows/ac_drive.exe"
