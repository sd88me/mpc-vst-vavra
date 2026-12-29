#!/usr/bin/env python3
"""Verify an optimized Plugin Skins directory against the original three-theme build."""

import argparse
import hashlib
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw


THEMES = ("microq", "alt", "phoenix")
ASSET_FIELDS = ("image", "filmStrip", "onImage", "offImage")


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def widget_data(component, kind):
    return [entry for entry in component["componentsData"] if entry["componentData"]["type"] == kind]


def definitions(page_data):
    return {entry["key"]: entry["value"] for entry in page_data["componentDefinitions"]["localComponentDefinitions"]}


def bounds(entry):
    return tuple(map(int, entry["bounds"]["bounds"].split()))


def paint_background(folder, component):
    rendered = Image.new("RGB", (1280, 628))
    for layer in widget_data(component, "Image"):
        x, y, w, h = bounds(layer)
        with Image.open(folder / layer["componentData"]["data"]["image"]) as part:
            assert part.size == (w, h)
            rendered.paste(part, (x, y))
    return rendered


def verify_menu_frame(reference, optimized, reference_folder, folder):
    asset = widget_data(reference, "Image")[0]["componentData"]["data"]["image"]
    with Image.open(reference_folder / asset) as panel:
        expected = panel.convert("RGBA")
    rendered = Image.new("RGBA", expected.size)
    for layer in widget_data(optimized, "Image"):
        data = layer["componentData"]["data"]
        x, y, w, h = bounds(layer)
        if data["image"]:
            with Image.open(folder / data["image"]) as part:
                assert part.size == (w, h)
                rendered.alpha_composite(part.convert("RGBA"), (x, y))
        else:
            # Model the rounded ends of the MPC's solid fills seen in screen captures.
            alpha, red, green, blue = bytes.fromhex(data["colour"])
            fill = Image.new("RGBA", (w, h))
            ImageDraw.Draw(fill).rounded_rectangle((0, 0, w - 1, h - 1), radius=5, fill=(red, green, blue, alpha))
            rendered.alpha_composite(fill, (x, y))
    assert expected.tobytes() == rendered.tobytes(), f"Menu frame differs from reference: {asset}"


def verify_menu_buttons(reference, optimized, definitions, reference_folder, folder):
    old, new = (widget_data(component, "Button") for component in (reference, optimized))
    assert old and len(old) == len(new)
    overlay = next(e for e in optimized["componentsData"] if e["componentData"]["name"] == "captions")
    captions = definitions[overlay["componentData"]["type"]]
    assert captions["ignoreMousePresses"]
    assert overlay["componentData"]["data"]["handleName"] == "Data"
    assert bounds(overlay)[:2] == (0, 0)
    assert optimized["componentsData"].index(overlay) > optimized["componentsData"].index(new[-2])
    layers = widget_data(captions, "Button")
    assert len(layers) == len(captions["componentsData"])
    assert all(e["bounds"]["acceptsHWFocus"] == "No" for e in layers)
    remaining = list(layers)
    for before, after in zip(old, new):
        source, target = (item["componentData"]["data"] for item in (before, after))
        x, y, w, h = bounds(after)
        assert bounds(before) == (x, y, w, h)
        assert before["handle remapping"] == after["handle remapping"]
        assert {k: v for k, v in source.items() if k not in ASSET_FIELDS} == {
            k: v for k, v in target.items() if k not in ASSET_FIELDS
        }
        patch = None
        if after["componentData"]["name"] != "close":
            patch = next((e for e in layers if e["componentData"]["data"]["buttonId"] == target["buttonId"]), None)
        if patch:
            remaining.remove(patch)
            left, top, width, height = bounds(patch)
            assert x <= left and y <= top and left + width <= x + w and top + height <= y + h
            data = patch["componentData"]["data"]
            assert {k: v for k, v in data.items() if k not in ASSET_FIELDS} == {
                k: v for k, v in target.items() if k not in ASSET_FIELDS
            }
        for field in ("onImage", "offImage"):
            with Image.open(folder / target[field]) as base:
                rendered = base.convert("RGBA")
            assert rendered.size == (w, h)
            if patch:
                with Image.open(folder / data[field]) as part:
                    assert part.size == (width, height)
                    assert part.getchannel("A").getextrema() == (255, 255)
                    rendered.alpha_composite(part, (left - x, top - y))
            with Image.open(reference_folder / source[field]) as expected:
                assert rendered.tobytes() == expected.tobytes(), f"Menu button differs from reference: {source[field]}"
    assert not remaining, "Unmatched menu captions"


def verify_layered_animation(reference, optimized, reference_folder, folder):
    old_knob, = widget_data(reference, "Knob")
    new_knob, = widget_data(optimized, "Knob")
    layers = widget_data(optimized, "Image")
    assert 1 <= len(layers) <= 2
    motion = layers[-1]
    assert reference["actions"] == optimized["actions"]
    assert widget_data(reference, "Focus") == widget_data(optimized, "Focus")
    assert bounds(old_knob) == bounds(new_knob)
    old = old_knob["componentData"]["data"]
    new = new_knob["componentData"]["data"]
    assert new["knobType"] == "ValueSlider" and new["textStyle"]["colour"] == "00000000"
    assert new["dragOrientation"] == old["dragOrientation"] and new["handleName"] == old["handleName"]
    assert optimized["componentsData"][-1] == new_knob
    data = motion["componentData"]["data"]
    assert data["imageType"] == "FilmStrip" and data["handleName"] == old["handleName"]
    count = data["numFrames"]
    x, y, w, h = bounds(motion)
    _, _, full_w, full_h = bounds(old_knob)
    blank = Image.new("RGBA", (full_w, full_h))
    static = blank
    if len(layers) == 2:
        body = layers[0]
        assert bounds(body) == bounds(old_knob)
        with Image.open(folder / body["componentData"]["data"]["image"]) as art:
            assert art.size == blank.size
            static = Image.alpha_composite(blank, art.convert("RGBA"))
        assert 0 <= x and 0 <= y and x + w <= full_w and y + h <= full_h
    else:
        assert bounds(motion) == bounds(old_knob)
    if count != old["numFrames"]:
        return False
    with Image.open(folder / data["image"]) as animated, Image.open(reference_folder / old["filmStrip"]) as original:
        for i in range(count):
            rendered = static.copy()
            rendered.alpha_composite(animated.crop((0, i * h, w, (i + 1) * h)), (x, y))
            expected = original.crop((0, i * full_h, full_w, (i + 1) * full_h))
            assert rendered.tobytes() == Image.alpha_composite(blank, expected).tobytes(), f"Frame {i} differs: {old['filmStrip']}"
    return True


def assets(folder):
    files = {}
    for file in folder.glob("*.png"):
        with Image.open(file) as im:
            digest = hashlib.sha256(im.tobytes()).digest()
            files[file.name] = (im.size, im.mode, digest)
    return files


def verify_assets(folder, files, definitions, tabs, knob_frames, dial_frames):
    assert len(set(files.values())) == len(files), "Duplicate decoded images"
    refs = set()
    components = list(definitions.values()) + [tab["componentDefinition"] for tab in tabs]
    for component in components:
        for entry in component["componentsData"]:
            data = entry["componentData"]["data"]
            refs.update(data[field] for field in ASSET_FIELDS if data.get(field))
            if data.get("knobType") == "FilmStrip":
                _, _, w, h = bounds(entry)
                assert data["numFrames"] == knob_frames
                assert files[data["filmStrip"]][0] == (w, h * knob_frames)
            if data.get("imageType") == "FilmStrip":
                _, _, w, h = bounds(entry)
                frames = knob_frames if entry["componentData"]["name"] == "knob motion" else dial_frames
                assert data["numFrames"] == frames
                assert files[data["image"]][0] == (w, h * frames)
    assert refs == files.keys(), f"Missing or unused assets in {folder}: {refs ^ files.keys()}"


def mib(files):
    return sum(w * h * 4 for (w, h), _, _ in files.values()) / 1024**2


def animation(component):
    knob, = widget_data(component, "Knob")
    layers = widget_data(component, "Image")
    if not layers:
        return knob, knob, None
    motion = layers[-1]
    assert motion["componentData"]["data"]["imageType"] == "FilmStrip"
    return knob, motion, layers[0] if len(layers) == 2 else None


def animation_assets(motion, body):
    data = motion["componentData"]["data"]
    name = data.get("filmStrip") or data["image"]
    return name, body["componentData"]["data"]["image"] if body else None, data["numFrames"]


def rendered_animation(component, folder, stride=1):
    knob, motion, body = animation(component)
    name, body_name, count = animation_assets(motion, body)
    _, _, full_w, full_h = bounds(knob)
    x, y, w, h = bounds(motion) if motion is not knob else (0, 0, full_w, full_h)
    static = Image.new("RGBA", (full_w, full_h))
    if body_name:
        with Image.open(folder / body_name) as image:
            static.alpha_composite(image.convert("RGBA"))
    with Image.open(folder / name) as strip:
        for i in range(0, count, stride):
            frame = static.copy()
            frame.alpha_composite(strip.crop((0, i * h, w, (i + 1) * h)).convert("RGBA"), (x, y))
            yield frame.tobytes()


def verify_animation_variant(args, before, after):
    old_defs, new_defs = definitions(before), definitions(after)
    assert before["tabs"] == after["tabs"]
    assert before["replacementStrings"] == after["replacementStrings"]
    assert old_defs.keys() == new_defs.keys()
    old_files, new_files = assets(args.reference), assets(args.optimized)
    old_animation_files, new_animation_files = set(), set()
    compared = 0
    for key, definition in new_defs.items():
        old = old_defs[key]
        if not key.removeprefix("alt_").removeprefix("phoenix_").startswith(("vknob", "vdial")):
            assert old == definition, key
            continue
        old_knob, old_motion, old_body = animation(old)
        new_knob, new_motion, new_body = animation(definition)
        assert old["actions"] == definition["actions"] and bounds(old_knob) == bounds(new_knob), key
        assert widget_data(old, "Focus") == widget_data(definition, "Focus"), key
        assert old_knob["handle remapping"] == new_knob["handle remapping"], key
        for field in ("dragOrientation", "handleName", "invert"):
            assert old_knob["componentData"]["data"].get(field) == new_knob["componentData"]["data"].get(field), key
        old_strip, old_body_name, old_count = animation_assets(old_motion, old_body)
        new_strip, new_body_name, new_count = animation_assets(new_motion, new_body)
        old_animation_files.update(filter(None, (old_strip, old_body_name)))
        new_animation_files.update(filter(None, (new_strip, new_body_name)))
        assert 2 <= new_count <= old_count and (old_count - 1) % (new_count - 1) == 0, key
        stride = (old_count - 1) // (new_count - 1)
        for i, (expected, actual) in enumerate(zip(rendered_animation(old, args.reference, stride),
                                                   rendered_animation(definition, args.optimized))):
            assert expected == actual, f"Frame {i} differs: {key}"
        compared += 1
    assert {k: v for k, v in old_files.items() if k not in old_animation_files} == {
        k: v for k, v in new_files.items() if k not in new_animation_files
    }
    verify_assets(args.optimized, new_files, new_defs, after["tabs"], args.knob_frames, args.dial_frames)
    print(f"Pixel-identical artwork and {compared} filmstrips at retained frames. Tabs and Q-Links match.")
    print(f"PNG: {len(old_files)} -> {len(new_files)}. Decoded at 4 bytes/pixel: {mib(old_files):.2f} -> {mib(new_files):.2f} MiB.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("optimized", type=Path)
    parser.add_argument("--theme", choices=THEMES)
    parser.add_argument("--knob-frames", type=int, default=101)
    parser.add_argument("--dial-frames", type=int, default=64)
    parser.add_argument("--animation-only", action="store_true", help="Compare skins generated from the same source with different frame counts")
    args = parser.parse_args()
    before, after = [read_json(p / "TUI.json")["pageData"] for p in (args.reference, args.optimized)]
    old_defs, new_defs = definitions(before), definitions(after)
    assert read_json(args.reference / "Q-Links.json") == read_json(args.optimized / "Q-Links.json")
    if args.animation_only:
        verify_animation_variant(args, before, after)
        return
    assert before["replacementStrings"] == after["replacementStrings"]
    assert len(before["tabs"]) == len(after["tabs"])
    themes = (args.theme,) if args.theme else THEMES
    checked_art = set()
    for old_tab, new_tab in zip(before["tabs"], after["tabs"]):
        assert {k: v for k, v in old_tab.items() if k != "componentDefinition"} == {
            k: v for k, v in new_tab.items() if k != "componentDefinition"
        }
        old_bg = [entry for entry in old_tab["componentDefinition"]["componentsData"] if entry["componentData"]["name"] == "bg"]
        new_bg = [entry for entry in new_tab["componentDefinition"]["componentsData"] if entry["componentData"]["name"] == "bg"]
        assert len(new_bg) == len(themes)
        for theme, new in zip(themes, new_bg):
            old = old_bg[THEMES.index(theme)]
            asset = old["componentData"]["data"]["image"]
            art_name = new["componentData"]["type"]
            assert bounds(old) == bounds(new)
            assert new_defs[art_name]["ignoreMousePresses"]
            if art_name not in checked_art:
                with Image.open(args.reference / asset) as original:
                    rendered = paint_background(args.optimized, new_defs[art_name])
                    assert ImageChops.difference(original.convert("RGB"), rendered).getbbox() is None, art_name
                checked_art.add(art_name)
    old_files, new_files = assets(args.reference), assets(args.optimized)
    checked_menus = checked_strips = skipped_strips = 0
    for key, definition in new_defs.items():
        reference_key = f"{args.theme}_{key}" if args.theme in ("alt", "phoenix") else key
        if key.startswith(("list_", "alt_list_", "phoenix_list_")):
            verify_menu_frame(old_defs[reference_key], definition, args.reference, args.optimized)
            verify_menu_buttons(old_defs[reference_key], definition, new_defs, args.reference, args.optimized)
            checked_menus += 1
        if key in ("vdial", "alt_vdial", "phoenix_vdial") or any(
            image["componentData"]["name"] == "knob motion" for image in widget_data(definition, "Image")
        ):
            if verify_layered_animation(old_defs[reference_key], definition, args.reference, args.optimized):
                checked_strips += 1
            else:
                skipped_strips += 1
        for knob in widget_data(definition, "Knob"):
            data = knob["componentData"]["data"]
            if data.get("knobType") != "FilmStrip":
                continue
            original = widget_data(old_defs[reference_key], "Knob")[0]["componentData"]["data"]
            if data["numFrames"] == original["numFrames"]:
                assert old_files[original["filmStrip"]] == new_files[data["filmStrip"]], f"Filmstrip differs from reference: {key}"
                checked_strips += 1
            else:
                skipped_strips += 1
    skin_button_count = sum(
        entry["componentData"]["name"] == "skin_next"
        for tab in after["tabs"]
        for entry in tab["componentDefinition"]["componentsData"]
    )
    assert bool(skin_button_count) == (len(themes) > 1)
    verify_assets(args.optimized, new_files, new_defs, after["tabs"], args.knob_frames, args.dial_frames)
    print(f"Pixel-identical to reference: {len(checked_art)} backgrounds, {checked_menus} menus, {checked_strips} filmstrips.")
    if skipped_strips:
        print(f"Pixel comparison skipped for {skipped_strips} filmstrips with different frame counts.")
    print("Tabs and Q-Links match the reference.")
    print(f"PNG: {len(old_files)} -> {len(new_files)}. Decoded at 4 bytes/pixel: {mib(old_files):.2f} -> {mib(new_files):.2f} MiB.")


if __name__ == "__main__":
    main()
