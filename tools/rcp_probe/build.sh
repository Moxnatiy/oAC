#!/bin/zsh
# Builds rcp_probe.exe (x86-64 Windows) with mingw-w64 into build/windows/.
#   brew install mingw-w64
set -e
root=${0:A:h:h:h}
mkdir -p "$root/build/windows"
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -static \
  "$root/tools/rcp_probe/main.cpp" -o "$root/build/windows/rcp_probe.exe"
echo "$root/build/windows/rcp_probe.exe"
