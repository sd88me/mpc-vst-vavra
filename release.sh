#!/usr/bin/env bash
# Build and package the SDK instrument for VST2 Plugins and OpenMPC.
#   ./release.sh [version]    defaults to the version in plugin.json
set -euo pipefail
cd "$(dirname "$0")"
if [ -z "${SKIP_BUILD:-}" ]; then VAVRA_THEMES=microq,alt,phoenix VAVRA_SKIN_ANIMATION=full ./build-sdk.sh all "${1:-}"; fi
exec tools/package_catalog.sh "${1:-}"
