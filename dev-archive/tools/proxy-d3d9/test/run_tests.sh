#!/bin/bash
# Builds and runs every self-test of the Prototype proxy, 32-bit like the game (2026-10-12: one place for all of
# them, since headpose.c now also needs the headset files). No game, no headset needed. Exit 0 = all passed.
# 2026-12-23: each shared source is compiled once, and the tests run side by side; every test still runs, and one that
# fails, or a planted mistake that passes, is named and fails the whole run.
set -eo pipefail
cd "$(dirname "$0")/.."
if command -v i686-w64-mingw32-clang >/dev/null 2>&1; then
    CC="$(command -v i686-w64-mingw32-clang)"
else
    CC="$(ls -d "$(cygpath -u "$LOCALAPPDATA")"/Microsoft/WinGet/Packages/MartinStorsjo.LLVM-MinGW.UCRT_*/llvm-mingw-*-ucrt-x86_64/bin/i686-w64-mingw32-clang.exe 2>/dev/null | sort | tail -1)"
fi
T=build/tests
rm -rf "$T"                             # a test that no longer builds must not run from its last build
mkdir -p "$T/o"

# ---- jobs side by side --------------------------------------------------------------------------------------------
JOBS=6
pids=()
built() { local p; for p in "${pids[@]}"; do wait "$p"; done; pids=(); }       # a failed one stops the script here
cc() { "$CC" -O2 -Ithird_party/openxr/include "$@" & pids+=($!); if [ ${#pids[@]} -ge $JOBS ]; then built; fi; }
objs() { local n; for n in "$@"; do printf '%s/o/%s.o ' "$T" "$n"; done; }

# ---- the shared sources, once each --------------------------------------------------------------------------------
for s in headpose headpose_math headpose_markers firstperson fp_anchor hands hands_ik headpose_xr headpose_xr_hands \
         headpose_xr_buttons headpose_xr_math xr_pad xr_pad_map view_yaw xr_picture; do
    cc -c -o "$T/o/$s.o" "src/$s.c"
done
# the pad test imports xinput1_3 by number, as the engine does
printf 'LIBRARY xinput1_3.dll\nEXPORTS\nXInputGetState@8 @2 NONAME\nXInputGetCapabilities@12 @4 NONAME\n' > "$T/xi3.def"
"$(dirname "$CC")/llvm-dlltool.exe" -m i386 -k -d "$T/xi3.def" -l "$T/libxi3.a"
built
XR="$(objs headpose_xr headpose_xr_hands headpose_xr_buttons headpose_xr_math xr_pad xr_pad_map view_yaw xr_picture) -ldxguid -lversion"
LV="$(objs firstperson fp_anchor hands hands_ik headpose_math headpose_markers) $XR"

# ---- the tests; *_planted carries a mistake on purpose and must FAIL ------------------------------------------------
cc -o $T/hp.exe test/headpose_selftest.c $(objs headpose_math)
cc -o $T/hx.exe test/headpose_xr_selftest.c $(objs headpose_xr_math headpose_math)
cc -DPLANT_NO_MIRROR=1 -o $T/hx_planted.exe test/headpose_xr_selftest.c src/headpose_xr_math.c src/headpose_math.c
cc -o $T/hook.exe test/headpose_hook_selftest.c $(objs headpose) $LV
cc -o $T/lv.exe test/headpose_level_selftest.c $LV
cc -DPLANT_NO_LEVEL_MOVE=1 -o $T/lv_planted.exe test/headpose_level_selftest.c $LV
cc -o $T/tw.exe test/hands_twist_selftest.c
cc -DPLANT_MIRROR=1 -o $T/tw_planted.exe test/hands_twist_selftest.c
cc -DHANDS_SLIDE_MAX_M=0.0f -o $T/tw_short_planted.exe test/hands_twist_selftest.c
cc -o $T/mk.exe test/headpose_markers_selftest.c $(objs headpose_markers headpose_math)
cc -o $T/vy.exe test/view_yaw_selftest.c $LV
cc -DPLANT_NO_HOLD=1 -o $T/vy_planted.exe test/view_yaw_selftest.c $LV
cc -Wall -o $T/pad.exe test/xr_pad_selftest.c $(objs xr_pad xr_pad_map) $T/libxi3.a
cc -DPLANT_SWAP=1 -o $T/pad_planted.exe test/xr_pad_selftest.c $(objs xr_pad xr_pad_map) $T/libxi3.a
cc -Wall -o $T/btn.exe test/xr_buttons_selftest.c $(objs headpose_xr_hands headpose_xr_buttons headpose_xr_math)
# the whole chain against a stand-in runtime; its own folder, because it writes an ini and a switch file beside itself
for v in chain chain_planted chain_jump_planted; do mkdir -p $T/$v; done
cc -shared -Wno-dll-attribute-on-redeclaration -Wl,--kill-at -o $T/chain/fake_xr_loader.dll test/fake_xr_loader.c
cc -DXR_RETRY_MS=100u -c -o $T/o/headpose_xr_fast.o src/headpose_xr.c
cc -DXR_RETRY_MS=100u -DXR_JUMP_M=1000.0f -c -o $T/o/headpose_xr_nojump.o src/headpose_xr.c
built
cp $T/chain/fake_xr_loader.dll $T/chain_planted/
cp $T/chain/fake_xr_loader.dll $T/chain_jump_planted/
CH="$(objs headpose) ${LV/headpose_xr.o/headpose_xr_fast.o} $T/libxi3.a"
cc -Wall -o $T/chain/chain.exe test/xr_chain_selftest.c $CH
cc -o $T/chain_jump_planted/chain_jump_planted.exe test/xr_chain_selftest.c ${CH/headpose_xr_fast.o/headpose_xr_nojump.o}
cc -DPLANT_NEVER_THERE=1 -o $T/chain_planted/chain_planted.exe test/xr_chain_selftest.c $CH
built

TESTS="hp hx hx_planted hook lv lv_planted tw tw_planted tw_short_planted mk vy vy_planted pad pad_planted btn chain chain_planted chain_jump_planted"
for t in $TESTS; do ( code=0; exe="./$T/$t.exe"; [ -f "$exe" ] || exe="./$T/$t/$t.exe"; "$exe" > "$T/$t.txt" 2>&1 || code=$?; echo $code > "$T/$t.code" ) & done
wait
bad=0
for t in $TESTS; do
    code="$(cat "$T/$t.code")"
    case $t in
        *_planted) if [ "$code" = 1 ]; then echo "ok    $t: the planted mistake fails, as it must"
                   else echo "FAIL  $t: the planted mistake ended with $code, not 1"; bad=1; fi ;;
        *) if [ "$code" = 0 ]; then echo "ok    $t: $(tail -2 "$T/$t.txt" | tr -d '\r' | tr '\n' ' ')"
           else echo "FAIL  $t (exit $code)"; tail -12 "$T/$t.txt"; bad=1; fi ;;
    esac
done
if [ $bad = 0 ]; then echo "ALL $(echo $TESTS | wc -w) TESTS PASSED"; else echo "SOME TESTS FAILED"; fi
exit $bad
