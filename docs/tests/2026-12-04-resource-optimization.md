# Vavra graphics and emulation resource optimization

The campaign uses MPC Plugin SDK 1.1 and Gearmulator 2.2.28. The ARM64 build targets Cortex-A76 with standard 4,096-frame DSP rings. The DSP change reduces the generated instructions for checking the active interrupt handler before a peripheral access. The MC68331 change inlines the receive-ready and transmit-pending checks in the per-instruction HDI exchange.

## Graphics asset accounting

The three variants were generated from the same worktree. The sizes are the decoded dimensions of the unique PNG paths declared in each `TUI.json`, using four bytes per pixel.

| Skin | Knob frames | Preset dial frames | Referenced PNGs | Calculated surface data |
| --- | ---: | ---: | ---: | ---: |
| Three themes, full animations | 101 | 64 | 3,601 | 142.16 MiB |
| Three themes, reduced animations | 51 | 22 | 3,601 | 104.32 MiB |
| microQ only, full animations | 101 | 64 | 1,203 | 47.49 MiB |

The reduced animations use every second knob frame and every third preset dial frame. Both endpoints are included. The package keeps all three themes and uses the same parameter assignments as the full-animation skin. The image counts describe build artifacts. See the [earlier application comparison](2026-12-03-optimization-follow-up.md#application-graphics) for cold-start graphics cache measurements with the previously tested full and microQ-only skins.

**UI-01 · Pass for the local comparison.** The 21 animations matched the full-animation artwork pixel for pixel at retained frames. The remaining image data, tabs, touch bindings and Q-Link definitions matched. The reduced variant cuts calculated surface data by 37.84 MiB, or 26.6%.

## ARM64 build

Zig Clang 22.1.8 built the Release module and the RAM, engine, bounce and performance harnesses from the working tree based on `17c6644`. `readelf` confirmed AArch64, the `VSTPluginMain` export and dependencies on `libc.so.6` and `libm.so.6`. The module SHA-256 is `c55a7f82bb52951af170f1bc9b4132230e85776d098f2e0165578bc8d51362a7`. Build and package logs are under `build/optimization-2026-12-04/`.

| VST2 Plugins test package | SHA-256 |
| --- | --- |
| Three themes, full animations | `d983e597763febd3d0b42d750049f380a89158d302825cc3a5ec18246fa8eb5f` |
| Three themes, reduced animations | `3004f921bf79093f5b973fbe354905eeda012373512ff31dccf043788c4bdfdf` |
| microQ only, full animations | `7eded913af532e9200c88df4689f03cad8e41c4f67713a699f49489f440da3e8` |

The three ZIPs passed archive integrity and content checks. Each contains the same verified ELF and the corresponding generated skin. The SDK validator reported zero errors and 50 Q-Link geometry warnings for each three-theme package, and zero errors and 48 warnings for microQ alone.

## Shared MPC One Gen 2 queue

Ticket 8 registers the reduced-animation package and the four-bar, two-track project fixture. The queue's `CPU-01` and `CPU-02` labels correspond to `PERF-01` and `PERF-02` in the test plan. The ticket also covers graphics memory, touch controls and Arranger bounce after reopening.

## On-device ARM64 harnesses

The queued ZIP was staged on the MPC and all 3,611 package files passed their SHA-256 checks. The module, skin and four-bar project matched their local hashes. The Vavra instances ran in isolated processes while the MPC application had an empty project.

| Case | Result |
| --- | --- |
| LIF-01 / LIF-02 | Pass in the RAM harness for DSP mapping, partial initialization cleanup and RX/TX wraparound at 4,096 frames. |
| STA-01 / PAR-01 | Pass in the engine harness for playing audio and restoring state into a second instance. |
| AUD-03 / AUD-04 | Pass in the dedicated bounce harness at 44.1 and 48 kHz, including cancellation and return to live audio. |
| PERF-01 smoke test | Two instances held notes for ten seconds at 44.1 kHz and 128 host frames. The process used 104.693% of one core. Two render calls took 6.12 µs at p99 and 37.33 µs at the maximum. Both instances reported zero underruns and the test reported zero late callbacks. |

## On-device CPU comparison

The VST harness compared the 1.1.1 Release module (`cdd7e1a9d2bbea2092676d08ab591902aeffbeb553f898b93643b4c82c7ecc73`) and the candidate on the same ROM, name cache and 128-frame callbacks. Each timed run used two instances for 12 seconds. Held notes and preset changes had two runs per build in reference, candidate, candidate, reference order. Idle callbacks and paused processing had one run per build. CPU figures use one core as 100%. The candidate includes the local preset work present in the working tree, so this comparison measures the combined build.

| Workload | Median process CPU, reference → candidate | Worst p99 / maximum for two render calls, reference → candidate | Underruns, reference → candidate |
| --- | ---: | ---: | ---: |
| Held notes, 44.1 kHz | 111.596% → 107.547% | 32.67 / 55.42 µs → 6.13 / 54.25 µs | 0 → 0 |
| Held notes, 48 kHz | 112.793% → 108.609% | 14.29 / 136.79 µs → 14.58 / 51.04 µs | 5 → 0 |
| Preset changes, 48 kHz | 111.276% → 106.117% | 34.71 / 97.71 µs → 14.29 / 99.46 µs | 0 → 0 |
| Idle callbacks, 44.1 kHz | 98.089% → 92.893% | 6.13 / 35.29 µs → 6.12 / 21.29 µs | 0 → 0 |
| Paused, no callbacks | 0.527% → 0.533% | N/A | N/A |

**PERF-01 / PERF-02 · Pass for this harness comparison.** All 16 runs completed and both builds recorded zero late callbacks. The callback periods were 2.90 ms at 44.1 kHz and 2.67 ms at 48 kHz. During preset changes, the median CPU of the two MC68331 threads fell from 48.54% to 44.80%, and DSP A from 53.79% to 52.29%. The candidate emitted audible stereo output in every note workload. The raw report is `reduced/bench.log` in the shared hardware session `2026-12-04-vavra-optimization`.

## MPC application graphics

Both three-theme runs started with a cold boot and the same four-bar project, two Vavra instances and candidate ELF. The host's RAM-backed filmstrip cache rose from 210,404 KiB to 342,952 KiB with full animations and to 304,204 KiB with reduced animations. The measured saving is 38,748 KiB (37.84 MiB). Host PSS was 418,602 KiB after project load in both runs. Opening the reduced skin and exercising all three themes left its cache at 304,204 KiB.

**UI-02 · Pass for the controls exercised.** Touching Resonance changed the value, the oscillator SHAPE menu opened and closed in all three reduced-animation themes, and the Q-Link group highlights were visible. Dragging the preset dial moved from A001 to A013. The comparison covers the retained artwork and exercised controls. The reduced variant intentionally uses fewer intermediate animation frames.

## Device connection interruption

The microQ-only skin matched its expected `TUI.json` hash before the next cold reboot. SSH and ping then timed out. Once SSH returned, the same queue reservation was still active and the original installation was restored from the device backup. All 3,617 original files matched their saved SHA-256 checksums. The original Release module and skin hashes matched the preflight, and the MPC application service was active after restoration. See `reduced/restore.log` in the shared hardware session. The microQ-only cache reading and the Arranger bounce after reopening were blocked by the interruption. The two three-theme cache measurements and the ARM64 bounce harness completed before it.
