#!/bin/bash
# Builds the 32-bit d3d9.dll proxy for Prototype (prototypef.exe is PE32/i386); first written for Dead Space 2.
# Run from Git Bash. Needs llvm-mingw (i686-w64-mingw32-clang) on PATH.
#
# Recipe copied from staging/alan-wake-vr/proxy-d3d9/build.sh, including its
# hard-won flags — see the comments below.
set -e
cd "$(dirname "$0")"

if command -v i686-w64-mingw32-clang >/dev/null 2>&1; then
    TOOLCHAIN="$(dirname "$(command -v i686-w64-mingw32-clang)")"
else
    # any installed llvm-mingw version, newest last
    TOOLCHAIN="$(ls -d "$(cygpath -u "$LOCALAPPDATA")"/Microsoft/WinGet/Packages/MartinStorsjo.LLVM-MinGW.UCRT_*/llvm-mingw-*-ucrt-x86_64/bin 2>/dev/null | sort | tail -1)"
fi
CC="$TOOLCHAIN/i686-w64-mingw32-clang.exe"

mkdir -p build

#
# -ldxguid -luuid: the IDirect3D9 wrapper needs IID_IDirect3D9 and IID_IUnknown,
# which live in those import libraries and nowhere else.
#
# -Wl,--no-insert-timestamp: without it the PE TimeDateStamp changes on every
# link, so two builds of identical source differ by two bytes and hash
# differently. CONVENTIONS.md tells a session to rebuild and compare the hash to
# decide whether a deployed DLL is current, and without this flag that check
# silently cannot work. Four projects have been found with this defect.
"$CC" -shared -O2 -Wall -Wextra -Wno-missing-field-initializers \
    -o build/d3d9.dll \
    src/proxy.c src/thunks.c src/camhunt.c src/wrap_d3d9.c src/headpose.c src/headpose_markers.c src/headpose_math.c src/headpose_xr.c src/headpose_xr_math.c src/firstperson.c src/fp_anchor.c src/hands.c src/hands_ik.c src/headpose_xr_hands.c src/headpose_xr_buttons.c src/xr_pad.c src/xr_pad_map.c src/view_yaw.c src/proto_bridge.c src/xr_picture.c \
    third_party/mcp-game-bridge/bridge.c third_party/mcp-game-bridge/bridge_d3d9.c \
    third_party/mcp-game-bridge/ooff.c third_party/mcp-game-bridge/ooff_cmd.c src/d3d9.def \
    -Ithird_party/openxr/include -Ithird_party/mcp-game-bridge \
    -Wl,--no-insert-timestamp \
    -luser32 -lkernel32 -ldxguid -luuid -lversion

echo "Built build/d3d9.dll"
"$TOOLCHAIN/i686-w64-mingw32-objdump" -p build/d3d9.dll | sed -n '/Export Table/,/^$/p'
file build/d3d9.dll
sha256sum build/d3d9.dll
