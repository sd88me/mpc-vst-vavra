#!/usr/bin/env bash
# Real-time check that the plugin does not flood the host with parameter updates (tests/flood_test.cpp). Must print OK.
# Same ROM folders and variables as tests/run.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
SDK="${MPC_SDK:-$PWD/vendor/mpc-plugin-builder-sdk}"
MV="${MPC_VST:-$HOME/mpc-vst-plugins}"
ROMS="${VAVRA_ROMS:-data/roms}"
[ -d "$ROMS" ] || { echo "microQ ROM directory missing: $ROMS (set VAVRA_ROMS)" >&2; exit 1; }
ROMS="$(cd -- "$ROMS" && pwd)"
python3 tools/gen_sdk_params.py >/dev/null
cmake -S . -B build/x86 -G Ninja -DCMAKE_BUILD_TYPE=Release -DMPC_VST="$MV" -DMPC_SDK="$SDK" \
  -DVAVRA_SMALL_DSP_RINGS="${VAVRA_SMALL_DSP_RINGS:-ON}" -DVAVRA_DSP_RING_FRAMES="${VAVRA_DSP_RING_FRAMES:-}" \
  -DVAVRA_COMPACT_DSP_FRAMES="${VAVRA_COMPACT_DSP_FRAMES:-OFF}" >/dev/null
cmake --build build/x86 --target vavra_dsp -j"$(nproc)" > build/engine-x86.log 2>&1 || { grep -E "error" build/engine-x86.log | head -20; exit 1; }
B=build/x86; libs=""
for l in libvavra_dsp.a mqLib/libmqLib.a wLib/libwLib.a hardwareLib/libhardwareLib.a mc68k/lib68kEmu.a synthLib/libsynthLib.a baseLib/libbaseLib.a \
         libresample/libresample.a dsp56kEmu/libdsp56kEmu.a dsp56kBase/libdsp56kBase.a asmjit/libasmjit.a vtuneSdk/libvtuneSdk.a; do libs="$libs $B/$l"; done
T=build/flood; mkdir -p "$T"
S="-O2 -std=c++17 -pthread -w"
N="${VAVRA_NAME:-Vavra}"
version_flag=()
if [ -n "${VAVRA_VERSION_CODE:-}" ]; then version_flag=(-DVAVRA_VERSION="$VAVRA_VERSION_CODE"); fi
g++ $S -Wall -Wextra -DVAVRA_TEST -DVAVRA_NAME="\"$N\"" "${version_flag[@]}" -I"$SDK/framework" -I"$MV/wrapper" -Isrc -Isrc/dsp -c src/VavraPlugin.cpp -o "$T/plugin.o"
g++ $S -DVAVRA_EXPECT_VERSION="${VAVRA_VERSION_CODE:-10000}" -DVAVRA_EXPECT_NAME="\"$N\"" -I"$SDK/framework" -Isrc -c tests/flood_test.cpp -o "$T/host_test.o"
g++ $S -o "$T/vavratest" "$T/plugin.o" "$T/host_test.o" -Wl,--start-group $libs -Wl,--end-group -ldl -lm
pf="$(mktemp -d)"; trap 'rm -rf "$pf"' EXIT
mkdir -p "$pf/vavra"; cp -r "$ROMS" "$pf/vavra/roms"; cp plugin.json "$pf/"
[ -f data/sounds.dat ] && cp data/sounds.dat "$pf/vavra/"             # the ROM's sound cache (made by a first boot): skips the harvest
[ -d "${VAVRA_BANKS:-data/banks}" ] && cp -r "${VAVRA_BANKS:-data/banks}" "$pf/vavra/banks"
MPC_PLUGIN_FOLDER="$pf" timeout 300 "$T/vavratest" warm >/dev/null 2>&1 || echo "warm run failed"
MPC_PLUGIN_FOLDER="$pf" timeout 300 "$T/vavratest" 2>&1 | grep -E "^(==|  |OK|[0-9]+ FAILED)"
