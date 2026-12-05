#!/usr/bin/env bash
# Build or test the ARM64 Vavra instrument with the bundled MPC Plugin SDK.
set -euo pipefail
cd "$(dirname "$0")"
SDK="$(cd -- "${MPC_SDK:-$PWD/vendor/mpc-plugin-builder-sdk}" && pwd)"
export MPC_VST="$(cd -- "${MPC_VST:-$HOME/mpc-vst-plugins}" && pwd)"
export MPC_SDK="$SDK"
IMAGE=xenia-a64-builder
NAME=Vavra; UID_=VavQ; SLUG=vavra; BETA=OFF; BUILD=build/a64-sdk
case "${1:-all}" in
  all|test) ;;
  beta) NAME="Vavra 2 Beta"; UID_=VavB; SLUG=vavra2beta; BETA=ON; BUILD=build/a64-sdk-beta ;;
  *) echo "usage: $0 [all|test|beta]" >&2; exit 1 ;;
esac
VERSION="${2:-$(python3 -c 'import json; print(json.load(open("plugin.json"))["version"])')}"
SMALL_DSP_RINGS="${VAVRA_SMALL_DSP_RINGS:-ON}"
DSP_RING_FRAMES="${VAVRA_DSP_RING_FRAMES:-}"
COMPACT_DSP_FRAMES="${VAVRA_COMPACT_DSP_FRAMES:-OFF}"
VERSION_CODE=$(python3 - "$VERSION" <<'PY'
import re, sys
version = sys.argv[1]
if not re.fullmatch(r"(?:0|[1-9][0-9]{0,2})\.(?:0|[1-9][0-9]?)\.(?:0|[1-9][0-9]?)", version):
    sys.exit("Expected a version in major.minor.patch format")
major, minor, patch = map(int, version.split("."))
print(major * 10000 + minor * 100 + patch)
PY
)
echo "MPC Plugin SDK $(cat "$SDK/VERSION") ($SDK)"
python3 tools/gen_sdk_params.py

if [ "${1:-}" = test ]; then
  VAVRA_VERSION_CODE="$VERSION_CODE" tests/run.sh
  NATIVE=build/sdk-native
  cmake -S . -B "$NATIVE" -G Ninja -DCMAKE_BUILD_TYPE=Release -DMPC_VST="$MPC_VST" -DMPC_SDK="$SDK" \
    -DVAVRA_BETA=OFF -DVAVRA_VERSION="$VERSION_CODE" \
    -DVAVRA_SMALL_DSP_RINGS="$SMALL_DSP_RINGS" -DVAVRA_DSP_RING_FRAMES="$DSP_RING_FRAMES" \
    -DVAVRA_COMPACT_DSP_FRAMES="$COMPACT_DSP_FRAMES"
  cmake --build "$NATIVE" --target vavra_plugin -j"$(nproc)"
  scratch="$(mktemp -d)"; trap 'rm -rf "$scratch"' EXIT
  mkdir -p "$scratch/vavra"; cp -r "${VAVRA_ROMS:-data/roms}" "$scratch/vavra/roms"
  python3 - "$VERSION" "$scratch/plugin.json" <<'PY'
import json, sys
from pathlib import Path
manifest = json.loads(Path('plugin.json').read_text(encoding='utf-8'))
manifest['version'] = sys.argv[1]
Path(sys.argv[2]).write_text(json.dumps(manifest), encoding='utf-8')
PY
  if [ -f data/sounds.dat ]; then cp data/sounds.dat "$scratch/vavra/"; fi
  if [ -d "${VAVRA_BANKS:-data/banks}" ]; then cp -r "${VAVRA_BANKS:-data/banks}" "$scratch/vavra/banks"; fi
  HS="$NATIVE/host_sim"
  g++ -std=c++17 -O2 -I"$SDK/framework" -o "$HS" "$SDK/tools/host-sim/host_sim.cpp" -ldl -lpthread -lm
  export MPC_PLUGIN_FOLDER="$scratch" VAVRA_LOG=/dev/null
  "$HS" "$NATIVE/vavra.so" dump | python3 -c '
import json, sys
t = sys.stdin.read()
for i, c in enumerate(t):
    if c == "{":
        try: obj, _ = json.JSONDecoder().raw_decode(t[i:])
        except ValueError: continue
        if isinstance(obj, dict) and "params" in obj: break
else: sys.exit("host_sim dump: no parameter JSON in its output")
json.dump(obj, sys.stdout, indent=2)' > "$NATIVE/params.json"
  "$HS" "$NATIVE/vavra.so" test --notes 60,64,67 --wav "$NATIVE/test.wav"
  exit
fi

case "${VAVRA_THEMES:-microq,alt,phoenix}" in
  microq,alt,phoenix) SDK_OUT=build/sdk ;;
  microq|alt|phoenix) SDK_OUT="build/sdk-$VAVRA_THEMES" ;;
  *) echo "VAVRA_THEMES must name one of microq, alt, phoenix, or all three in that order" >&2; exit 1 ;;
esac
case "${VAVRA_SKIN_ANIMATION:-full}" in
  full) ;;
  reduced) SDK_OUT="$SDK_OUT-reduced-animation" ;;
  *) echo "VAVRA_SKIN_ANIMATION must be full or reduced" >&2; exit 1 ;;
esac
FOLDER="$SDK_OUT/sd88me - VST - $NAME"
if [ -n "${MPC_TOOLCHAIN:-}" ]; then
  BUILD="build/local-$(basename "$BUILD")"
  cmake -S . -B "$BUILD" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$MPC_TOOLCHAIN" \
    -DCMAKE_BUILD_TYPE=Release -DMPC_VST="$MPC_VST" -DMPC_SDK="$SDK" -DVAVRA_BETA="$BETA" -DVAVRA_VERSION="$VERSION_CODE" \
    -DVAVRA_SMALL_DSP_RINGS="$SMALL_DSP_RINGS" -DVAVRA_DSP_RING_FRAMES="$DSP_RING_FRAMES" \
    -DVAVRA_COMPACT_DSP_FRAMES="$COMPACT_DSP_FRAMES"
  cmake --build "$BUILD" --target vavra_plugin --parallel
else
  docker image inspect "$IMAGE" >/dev/null 2>&1 || docker build -q -t "$IMAGE" -f scripts/Dockerfile scripts
  docker run --rm -u "$(id -u):$(id -g)" -v "$PWD":/b -v "$SDK":/sdk:ro -v "$MPC_VST":/mv:ro -w /b "$IMAGE" bash -euc '
    cmake -S . -B "$1" -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-toolchain.cmake \
      -DCMAKE_BUILD_TYPE=Release -DMPC_VST=/mv -DMPC_SDK=/sdk -DVAVRA_BETA="$2" -DVAVRA_VERSION="$3" \
      -DVAVRA_SMALL_DSP_RINGS="$4" -DVAVRA_DSP_RING_FRAMES="$5" -DVAVRA_COMPACT_DSP_FRAMES="$6"
    cmake --build "$1" --target vavra_plugin -j"$(nproc)"' bash "$BUILD" "$BETA" "$VERSION_CODE" \
    "$SMALL_DSP_RINGS" "$DSP_RING_FRAMES" "$COMPACT_DSP_FRAMES"
fi

rm -rf "$FOLDER"
mkdir -p "$FOLDER/VST"
cp "$BUILD/vavra.so" "$FOLDER/VST/$SLUG-arm64.so"
python3 - "$NAME" "$SLUG" "$UID_" "$VERSION" "$FOLDER" <<'PY'
import json, sys
from pathlib import Path
name, slug, uid, version, folder = sys.argv[1:]
folder = Path(folder)
manifest = json.loads(Path('plugin.json').read_text(encoding='utf-8'))
manifest.update(name=name, uid=uid, version=version, file64=f'VST/{slug}-arm64.so')
(folder / 'plugin.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
(folder / 'version.xml').write_text(
    '<?xml version="1.0" encoding="utf-8"?>\n<plugincontent version="1.0">\n'
    f'    <version>{version}.0</version>\n    <uiversion>0.1.0.0</uiversion>\n</plugincontent>\n', encoding='utf-8')
PY
cp -r release/vavra "$FOLDER/"
cp LICENSE CREDITS.md "$FOLDER/"
cp "$SDK/LICENSE" "$FOLDER/MPC-Plugin-SDK-LICENSE.txt"
if [ "$BETA" = ON ]; then
  if [ -d "${VAVRA_ROMS:-data/roms}" ]; then cp -r "${VAVRA_ROMS:-data/roms}/." "$FOLDER/vavra/roms/"; fi
  if [ -d "${VAVRA_BANKS:-data/banks}" ]; then cp -r "${VAVRA_BANKS:-data/banks}/." "$FOLDER/vavra/banks/"; fi
  if [ -f data/sounds.dat ]; then cp data/sounds.dat "$FOLDER/vavra/"; fi
fi
VAVRA_SKIN_OUT="$FOLDER/Plugin Skins" python3 tools/make_tui.py
if [ "$BETA" = ON ]; then
  python3 tools/validate_sdk.py "$FOLDER"
else
  python3 tools/validate_sdk.py --public "$FOLDER"
fi
echo "built: $FOLDER"
