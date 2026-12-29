#!/usr/bin/env python3
"""Run the SDK checks for Vavra's ARM64 package and locked parameter table."""

import argparse
import os
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
sdk = Path(os.environ.get("MPC_SDK", root / "vendor/mpc-plugin-builder-sdk"))
sys.path.insert(0, str(sdk / "tools"))
import validate

# The microQ JIT ships only as AArch64. Keep every other manifest and ELF check.
validate.REQUIRED_PLUGIN_KEYS = tuple(key for key in validate.REQUIRED_PLUGIN_KEYS if key != "file32")

check_skins = validate.check_skins
check_qlink_rects = validate.check_qlink_rects
parameters = (root / "params.lock").read_text(encoding="utf-8").splitlines()
modal_parameters = {str(parameters.index(key)) for key in ("O1Shape__open", "kb_open")}


def check_locked_skins(report, directory, binary_parameter_count):
    if binary_parameter_count is not None and binary_parameter_count != len(parameters):
        report.error(f"host_sim reports {binary_parameter_count} parameters, expected {len(parameters)} from params.lock")
    check_skins(report, directory, len(parameters))


def check_page_qlink_rects(report, tabs):
    # Menu and keyboard widgets occupy a separate visible layer. The SDK's
    # rectangle check treats every top-level widget as visible at the same time.
    pages = []
    for tab in tabs:
        page = tab.get("componentDefinition") if isinstance(tab, dict) else None
        if not isinstance(page, dict) or not isinstance(page.get("componentsData"), list):
            pages.append(tab)
            continue
        children = [
            widget for widget in page["componentsData"]
            if not is_modal(widget)
        ]
        pages.append(dict(tab, componentDefinition=dict(page, componentsData=children)))
    check_qlink_rects(report, pages)


def is_modal(widget):
    bounds = widget.get("bounds") if isinstance(widget, dict) else None
    handles = bounds.get("additionalInvalidatingHandles") if isinstance(bounds, dict) else None
    return isinstance(handles, list) and any(
        isinstance(handle, str)
        and handle.startswith("IndexedEnabling/")
        and handle.rsplit(" ", 1)[-1] in modal_parameters
        for handle in handles
    )


validate.check_skins = check_locked_skins
validate.check_qlink_rects = check_page_qlink_rects

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("folder", type=Path, help="built Vavra plugin folder")
parser.add_argument("--params", help="parameter metadata dumped by host_sim")
parser.add_argument("--strict", action="store_true", help="treat SDK warnings as errors")
parser.add_argument("--public", action="store_true", help="require the release placeholders and reject user data")
options = parser.parse_args()
if options.public:
    data = options.folder / "vavra"
    templates = root / "release/vavra"
    if not data.is_dir():
        sys.exit(f"Missing package data directory: {data}")
    actual = {path.relative_to(data) for path in data.rglob("*") if path.is_file()}
    expected = {path.relative_to(templates) for path in templates.rglob("*") if path.is_file()}
    if actual != expected:
        sys.exit(f"Unexpected Vavra data inventory (extra: {sorted(actual - expected)}, missing: {sorted(expected - actual)})")
    for path in expected:
        if (data / path).read_bytes() != (templates / path).read_bytes():
            sys.exit(f"Modified release placeholder: {data / path}")
    if (options.folder / "vavra-skin.txt").exists():
        sys.exit("Unexpected user skin selection in the public package")
if not (options.folder / "Plugin Skins").is_dir():
    sys.exit("Missing Plugin Skins directory")
sys.exit(validate.validate(str(options.folder), options.params, options.strict))
