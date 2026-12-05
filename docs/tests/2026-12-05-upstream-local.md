# Upstream branch local verification

The branch was rebuilt from `acd77054`. Its source matched tree `28ff6af6f3f6fc31f78b22bd8fa7e3d5632f8b5b` at commit `c8f807e`, including all eight working-copy changes present before preparation. Subsequent changes update assertions, add the standalone pad routing test and document the results. The plugin and package source files are identical to the captured tree.

Local tests used source commit `be9d8be` for Vavra 1.2.0 with MPC Plugin SDK 1.1 at `c2a720c87dd68cec2d95fe0382099f9b279c3707` and Gearmulator 2.2.28. Desktop checks ran on Windows with Python 3.11, Pillow 9.5.0 and MinGW GCC. The ARM64 build uses CMake, Ninja and Zig with release settings for Cortex-A76.

The local cross-build used Zig 0.17.1 and `-target aarch64-linux-gnu.2.36 -mcpu=cortex_a76`. The Release C flags included `-fno-sanitize=undefined` after the first link exposed implicit UBSan references in the C libraries. This setting applies to the local cross-build. The Linux host test script retains its sanitizer flags.

| Case | Result and scope |
| --- | --- |
| BLD-02 · ARM64 Release | Pass for cross-compilation of the plugin and the engine, RAM, bounce and performance harnesses. All five outputs are ELF64 AArch64. Plugin SHA-256 `c6065999f93712eee3832c2770edf5c5ac267768c0cee2d702c3fd7438295754`. The dynamic symbol check confirmed the `VSTPluginMain` export and found zero unresolved UBSan references. ARM harness execution was outside this desktop cross-build. |
| BLD-03 · Rebuilt SDK staging | Pass. The full three-theme, reduced three-theme and microQ-only staging directories passed `tools/validate_sdk.py --public` with zero errors and 50, 50 and 48 Q-Link geometry warnings, respectively. All three used the rebuilt ELF and the generated skins. |
| PAR-01 · Parameter ABI | Pass. Running `python tools/gen_sdk_params.py` reproduced the tracked header. All 630 parameter names from the fork point remain in order. `init_sound` and `pad_fav_bank` occupy indices 630 and 631. |
| PAR-02 · Pad MIDI routing | Pass. The standalone C++ test exercised all 64 slots on each of 16 MIDI channels, Note Off, zero-velocity Note On, OFF mode and bypass during transport playback. It invoked the same routing class as the plugin. |
| Host regression harness | Pass for C++ syntax compilation with the 1.2.0 version expectation. The Linux ASan/UBSan execution was blocked because no usable Linux environment was available on the workstation. |
| Shell scripts | Pass. `bash -n` accepted `build-sdk.sh` and `tests/run.sh`. |
| UI-01 · Generated skin comparison | Pass. The full and reduced three-theme outputs matched pixel for pixel in the retained artwork and all 21 filmstrips. Tabs and Q-Link definitions matched. Calculated decoded image data went from 142.39 MiB to 104.55 MiB. This check compares generated assets. |
| BLD-03 · Archived packages | Pass. All six existing 1.2.0 ZIPs passed CRC verification and matched their SHA-256 list. The archived SDK package passed `tools/validate_sdk.py --public` with zero errors and 50 Q-Link geometry warnings. The earlier [release candidate report](2026-12-05-release-1.2.0.md) identifies these archives. |
| MPC application · AUD-05, UI and state | Not run in this local session. Previous results and exact package or binary hashes are available in the [1.1.1 qualification](2026-12-04-release-1.1.1.md), [integrated candidate record](2026-12-05-integrated-candidate.md) and [1.2.0 release candidate record](2026-12-05-release-1.2.0.md). |

## Reproduce the local checks

```sh
python tools/gen_sdk_params.py
git diff --exit-code -- src/params_gen.h
g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/pad_favourites_test.cpp -o vavra-pad-routing-test
./vavra-pad-routing-test
g++ -std=c++17 -fsyntax-only '-DVAVRA_EXPECT_NAME="Vavra"' -DVAVRA_EXPECT_VERSION=10200 \
    -Isrc -Ivendor/mpc-plugin-builder-sdk/framework tests/host_test.cpp
```

See the [build instructions](../../README.md#building-from-source) for the full Linux host suite, ARM64 build and packaging commands.
Generate the two skin outputs with `tools/make_tui.py` using distinct `VAVRA_SKIN_OUT` directories and `VAVRA_SKIN_ANIMATION=full` or `reduced`. Compare them with `python tests/skin_graphics_test.py <full> <reduced> --animation-only --knob-frames 51 --dial-frames 22`.
