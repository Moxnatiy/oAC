#!/bin/zsh
# Builds ode_oracle.exe (x86-64 Windows) with mingw-w64 into build/windows/.
#   brew install mingw-w64
# Linked at 0x10000000, not mingw's default 0x140000000, so acs.exe maps at
# its own base and the addresses in docs/ are the addresses called.
set -e
root=${0:A:h:h:h}
mkdir -p "$root/build/windows"
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -static \
  -Wl,--image-base,0x10000000 -Wl,--disable-dynamicbase \
  "$root/tools/ode_oracle/main.cpp" -o "$root/build/windows/ode_oracle.exe"
echo "$root/build/windows/ode_oracle.exe"
