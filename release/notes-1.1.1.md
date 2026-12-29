# Vavra 1.1.1

- Gearmulator 2.2.28 improves accelerated Bounce to Audio Track timing. Vavra bounds how far the DSP can run while the emulated 68k waits and lets the firmware finish pending commands before the bounce timeline starts.
- The Release build uses **4,096-frame DSP audio rings with standard storage** and interval-based live refill. In the pre-release VST harness on MPC One Gen 2, two playing instances used about **50 MiB PSS** with this ring size, down from about **120 MiB** with 32,768 frames. Smaller rings, compact DSP frames and demand-driven live refill are available for experiments.
- The interface worker wakes on control changes and polls less often at idle. The MC68331 checks for changed host flags inline, reducing CPU use during the measured preset-change workload. [CPU measurements](../docs/tests/2026-12-03-compact4096-hdi.md#on-device-vst-cpu-comparison)
- Dropdown borders and option buttons match the original skin. Menu labels retain their original selected and unselected colors. The standard package includes all three themes and restores the original 101 knob frames and 64 data-dial frames.
- The skin shares backgrounds, reuses option button artwork, and separates the static artwork from the motion layers of the preset dial and regular knobs.

## Audio validation

The final VST2 Plugins ZIP passed on MPC One Gen 2 with MPC OS 3.10.1.12. Vavra loaded in a new project, and both instances produced stereo output in an earlier saved project. The Arranger bounce produced an eight-second stereo 24-bit WAV at 44.1 kHz with all four attacks and zero reported late events, dropped events and missing frames. The clip started at tick zero and played on both channels after reopening with the two sources muted. [Final package validation](../docs/tests/2026-12-04-release-1.1.1.md)

In an earlier timing comparison on the same model, five pre-release bounces at 44.1 kHz varied by a maximum of **1.09 ms** between takes and against the 32,768-frame reference. [Bounce timing comparison](../docs/tests/2026-12-02-bounce-timing.md)

## Pre-release graphics measurements

On MPC One Gen 2, splitting the dial and menu textures reduced the measured RAM-backed graphics cache attributable to Vavra from **144.60 to 121.13 MiB** in a cold-boot comparison with the same 1.1.0 binary. A separate cold-boot comparison with a pre-release binary measured **116.83 MiB** with the additional cropped knob layers, a further **4.30 MiB** saving. The measured screen regions matched pixel for pixel in all three themes. [Graphics test record](../docs/tests/2026-12-03-optimization-follow-up.md#application-graphics)

On the final package, the Resonance knob and oscillator SHAPE menu responded to touch in all three themes. Earlier skin checks also covered center and edge taps, the preset dial in both directions, and all four physical Q-Links in MAIN's Filter 1 group. [Hardware test record](../tested.json)

## Installation

- `Vavra-1.1.1-mpc-sdk.zip` contains the plugin folder. `Vavra-1.1.1-VST2-Plugins.zip` includes its parent folder. These packages require External Plugin Support on MPC OS 3.10.1 or later.
- `Vavra-1.1.1-mpc-aarch64.zip` is the OpenMPC package for the older `MPC.settings` installation path. This archive passed local checks. The hardware installation used VST2 Plugins.
- `Vavra-1.1.1-source.zip` contains the release sources. `Vavra-1.1.1-SHA256SUMS.txt` lists the checksums for all four ZIPs.

Vavra requires a 64-bit MPC and your own microQ ROM in `vavra/roms/`.
