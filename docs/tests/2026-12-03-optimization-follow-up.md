# Vavra optimization follow-up on MPC One Gen 2

The campaign uses the experimental 1.1.1 package with 2,048-frame compact DSP rings and polling refill by default. The exact module loaded into the MPC application has SHA-256 `bde0e9de181143355e1c60e2579a630717029c756901bfb1f8f366f831685965`. The app uses the SDK's VST2 Plugins installation path. The four-bar project copies were created from the same fixture, SHA-256 `cff6134b25b892560d5364f10716e3afc604f17b665961108cb0586871778991`.

## Application graphics

The reference and candidate used the same module and the same two-instance project. Each variant started from a cold boot. Both runs opened the plugin, dragged Resonance, restored it, opened the oscillator SHAPE menu, and repeated the same sequence in all three themes.

| Three-theme skin | TUI SHA-256 | Filmstrips cache before and after exercise | Cache increase | Process PSS after exercise |
| --- | --- | ---: | ---: | ---: |
| Reference | `89c0484fe7c90289816b38b4997f2152810961ca96612abbb62d46f4c6d713fb` | 223,320 → 347,356 KiB | 121.13 MiB | 408.99 MiB |
| Compact knobs | `de561748ee91f8044d3c19a363093b98bdc0ff35f8bcb27b250fd856bc2e01e6` | 223,320 → 342,952 KiB | 116.83 MiB | 408.99 MiB |

The RAM-backed cache saved 4,404 KiB (4.30 MiB). The captured Filter 1 knob group before and after the drag and the SHAPE menu matched pixel for pixel in each theme. The screenshots also showed the same Q-Link group highlight. The four physical Q-Links controlled their assigned parameters on the compact skin. Cutoff changed from 127 to 91, Resonance from 0 to 25, Env Amount from 0 to 15 and Filter Envelope Decay from 0 to 19. The neighboring AMP & MOD values remained 0, 0, 50 and 0 during the test.

On a third cold boot, the microQ-only skin added 40,020 KiB (39.08 MiB) to the graphics cache after its one-theme exercise. Its TUI SHA-256 was `e3218e3301d0054cfe408402b05d3ae0aac0bae6dd345013a19aed6025761bde`.

The generator now enables compact knob artwork by default. All 3,597 generated skin files matched the hardware-tested three-theme candidate by SHA-256. `VAVRA_COMPACT_KNOBS=0` selects the full-frame comparison variant.

## Application audio

The saved projects record MPC OS 3.10.1.12. The track mixer showed stereo activity on both Vavra tracks during live playback. Both Arranger takes used **Bounce to Audio Track**, **Selected Clip**, **Arrangement** and a zero-second tail. Each produced 352,800 stereo 24-bit frames at 44.1 kHz. Both clips began at tick zero with slice 0–352,799 and Warp enabled. Both saved projects muted the two Vavra sources, and the reopened clips produced stereo output in the mixer. Both engines reported zero late events, dropped events and missing frames in each take.

| Take | Attack offsets relative to the MIDI positions at −60 dBFS |
| --- | --- |
| 1 | 1,305, 1,345, 1,289, 1,297 frames |
| 2 | 1,297, 1,289, 1,297, 1,305 frames |

The largest difference between takes was 56 frames (1.27 ms). In the 50–120 ms window after each MIDI position, simultaneous dips below −90 dBFS lasted at most one frame.

## Isolated DSP memory comparison

The on-device VST memory harness used the same ROM, saved name cache, two held three-note chords, 44.1 kHz and 128-frame callbacks, with the polling refill mode in every build. The two-instance interval was about 15 seconds per run. Each run also removed one instance, rendered from the survivor, and exercised two further load-and-remove cycles. The order was standard, depth only, compact only, combined, combined, compact only, depth only, standard. The table reports process PSS from the harness. Skin cache was measured separately in the application.

| DSP layout | Tested ARM64 module SHA-256 |
| --- | --- |
| 4,096, standard | `15fb4f04c2e843a1418a0d4ef868c6c8154a78c6c2ff6fc6a70217dc08c67f91` |
| 2,048, standard | `de6be046025bf907f394254b94570aa4d57323626e9181319503a6d518feaaeb` |
| 4,096, compact | `6b97adf57974ac96dce4030a5d8bf085762a804d66fbe7fc6c894e5ba07bad62` |
| 2,048, compact | `bfcf0e02f09ddd1133ba3f7ecc2b1863cbe17965a404a548dce7d827c68d465a` |

These are equivalent Release modules with debug sections removed for transfer. Their loader-visible segments were verified against the unstripped modules.

| DSP layout | PSS, one instance playing | PSS, two instances playing | Sampled peak while loading the second instance | PSS after final removal and two reload cycles | Render p99 / maximum for two calls |
| --- | ---: | ---: | ---: | ---: | ---: |
| 4,096, standard | 27.19–27.20 MiB | 49.93 MiB | 47.45 MiB | 13.17–13.38 MiB | 7–8 / 63–141 µs |
| 2,048, standard | 24.67–24.69 MiB | 44.86–44.90 MiB | 42.41–42.43 MiB | 10.01–10.04 MiB | 7 / 54–67 µs |
| 4,096, compact | 22.51–22.52 MiB | 40.54 MiB | 38.08–38.09 MiB | 13.73 MiB | 7 / 35–56 µs |
| 2,048, compact | 22.41–22.79 MiB | 40.19–40.59 MiB | 37.73–38.11 MiB | 9.35–9.37 MiB | 7 / 49–57 µs |

All eight runs passed, with zero underruns in the two-instance interval and no DSP or VST mappings after teardown. Private huge pages were zero in the standalone process. At 4,096 frames, compact storage reduced two-instance PSS by 9.39 MiB. Halving depth with standard storage saved 5.03–5.07 MiB. Halving depth with compact storage produced overlapping steady-state figures and lowered the residual PSS of this harness by about 4.4 MiB. The 4,096-frame compact layout therefore retains ring capacity while delivering nearly all of the measured steady-state savings. The application validation above used the exact 2,048-frame compact package. A [follow-up application test](2026-12-03-compact4096-hdi.md#standalone-mpc-application) covered the 4,096-frame compact package before its adoption as the build default.

## CPU sample profile

The standard 4,096-frame module was profiled with one instance holding a six-note chord, at 44.1 kHz and 128 host frames. The existing Osirus sampler attached to the Vavra harness's DSP and MC68331 threads. It recorded user-space instruction pointers at 500 samples per CPU second for eight seconds. Native addresses were resolved with the ELF load segments and symbol table. Generated addresses were resolved with `DSP56K_PERF_JIT=1`. The loader-visible segments had been checked against the Release module before transfer. The stripped test module's SHA-256 was `15fb4f04c2e843a1418a0d4ef868c6c8154a78c6c2ff6fc6a70217dc08c67f91`.

| Thread | Samples | Highest observed costs |
| --- | ---: | --- |
| DSP A | 1,060 | 807 samples (76.1%) were in generated code, including 101 in `trampolineExecLoop`. Three unambiguous JIT blocks polling `M_TCSR2` and `M_DSR0` accounted for 243 samples (22.9%). A further 98 samples mapped to overlapping JIT ranges and were kept separate. |
| MC68331 | 935 | `m68k_execute` 168 (18.0%), `mqLib::Hardware::processUcCycle` 100 (10.7%), `m68k_read_immediate_16` 76 (8.1%) and `mqLib::MqDsp::transferHostFlagsUc2Dsdp` 71 (7.6%). |

The disassembly for blocks `0001db`, `0001e4` and `000118` shows conditional branches on timer 2 status and bit 5 of the DMA channel 0 source address. For this workload, the DSP's polling loops and the MCU cycle and host-interface paths are the first optimization targets. The profile covers one workload with diagnostic instrumentation enabled.

## Evidence

The device logs, screenshots, saved project copies and WAV analyses are archived locally under `build/optimization-next/follow-up/`. The original module and skin were restored and checked against their pre-test SHA-256 manifest. The MPC service then restarted. See the [earlier optimization report](2026-12-03-optimization.md) for the initial harness runs.
