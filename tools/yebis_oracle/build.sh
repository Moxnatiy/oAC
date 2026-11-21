#!/bin/zsh
# Builds yebis_oracle.exe (x86-64 Windows) with mingw-w64 into build/windows/.
#   brew install mingw-w64
# The D3D11 stub classes are generated from mingw's own d3d11.h first.
# Linked at 0x10000000 so acs.exe maps at its own base, 0x140000000, and the
# addresses in docs/ are the addresses called (as ode_oracle).
set -e
root=${0:A:h:h:h}
gen=$root/build/windows/yebis_oracle_gen
mkdir -p "$gen"
inc=$(dirname $(x86_64-w64-mingw32-g++ -print-file-name=include/d3d11.h))
[[ -f $inc/d3d11.h ]] || inc=$(dirname $(find /opt/homebrew -path '*x86_64-w64-mingw32/include/d3d11.h' | head -1))
python3 "$root/tools/yebis_oracle/gen_d3d_stubs.py" "$inc/d3d11.h" "$gen/d3d11_stubs.h"
x86_64-w64-mingw32-g++ -std=c++20 -O1 -Wall -Wextra -Wno-unused-parameter -static \
  -I"$gen" -I"$root/tools/yebis_oracle" -I"$root/src/yebis/include" \
  -Wl,--image-base,0x10000000 -Wl,--disable-dynamicbase \
  "$root/tools/yebis_oracle/main.cpp" "$root/tools/yebis_oracle/fake_d3d11.cpp" "$root/tools/yebis_oracle/call.S" \
  "$root/src/yebis/src/d3d_log.cpp" "$root/src/yebis/src/d3d_views.cpp" \
  -luuid -ld3d11 -o "$root/build/windows/yebis_oracle.exe"
echo "$root/build/windows/yebis_oracle.exe"
