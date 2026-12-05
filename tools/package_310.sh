#!/usr/bin/env bash
# Wrap the SDK build in a VST2 Plugins directory for manual installation.
#   tools/package_310.sh <version>    after ./build-sdk.sh all <version>
set -euo pipefail
cd "$(dirname "$0")/.."
VER="${1:?usage: tools/package_310.sh <version>}"
NAME="sd88me - VST - Vavra"
case "${VAVRA_THEMES:-microq,alt,phoenix}" in
  microq,alt,phoenix) SRC="build/sdk/$NAME"; STAGE="dist"; SUFFIX="" ;;
  microq|alt|phoenix) SRC="build/sdk-$VAVRA_THEMES/$NAME"; STAGE="build/package-$VAVRA_THEMES"; SUFFIX="-$VAVRA_THEMES" ;;
  *) echo "VAVRA_THEMES must name one of microq, alt, phoenix, or all three in that order" >&2; exit 1 ;;
esac
case "${VAVRA_SKIN_ANIMATION:-full}" in
  full) ;;
  reduced) SRC="${SRC%/*}-reduced-animation/$NAME"; STAGE="build/package$SUFFIX-reduced-animation"; SUFFIX="$SUFFIX-reduced-animation" ;;
  *) echo "VAVRA_SKIN_ANIMATION must be full or reduced" >&2; exit 1 ;;
esac
OUT="$STAGE/VST2 Plugins/$NAME"
ZIP="$PWD/dist/Vavra-$VER-VST2-Plugins$SUFFIX.zip"
python3 tools/validate_sdk.py --public "$SRC"
python3 - "$SRC/plugin.json" "$VER" <<'PY'
import json, sys
with open(sys.argv[1], encoding='utf-8') as f:
    manifest = json.load(f)
if manifest['version'] != sys.argv[2] or manifest['uid'] != 'VavQ':
    sys.exit('Build the requested release version before packaging')
PY
rm -rf "$OUT"
mkdir -p "$(dirname "$OUT")" dist
cp -r "$SRC" "$OUT"
(cd "$STAGE" && python3 - "$ZIP" "VST2 Plugins/$NAME" <<'PY'
from pathlib import Path
import sys
from zipfile import ZIP_DEFLATED, ZipFile

folder = Path(sys.argv[2])
with ZipFile(sys.argv[1], 'w', ZIP_DEFLATED) as archive:
    for path in sorted(folder.rglob('*')):
        if path.is_file():
            archive.write(path, path.as_posix())
PY
)
echo "built: $ZIP"
