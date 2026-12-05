# Vavra integrated ARM64 candidate

The candidate combines the preset and pad changes with the resource optimizations at commit `7d04c389a422ea49e06768add9b2bf62d01546d9`. The build uses MPC Plugin SDK 1.1 and Gearmulator 2.2.28. It targets Cortex-A76 with standard 4,096-frame DSP rings and version code 10101. Its ELF has SHA-256 `945a42432a6d4f1e6caf3032fa183a9d06da50f7f89bd65fd5f6ef5937216c51`. The ARM64 engine, RAM, performance and bounce harness targets compiled.

## Local results

| Case | Result |
| --- | --- |
| PAR-02 | Pass for isolated Windows MIDI routing. All 64 slots on 16 MIDI channels resolved to the expected indices. The test also covered release messages, ordinary notes, and bypass during playback. |
| UI-01 | Pass for the full and reduced three-theme comparison. All 21 animations matched the retained frames pixel for pixel. Remaining artwork, tabs and Q-Link definitions matched. Calculated surface data fell from 142.39 MiB to 104.55 MiB. |
| BLD-02 | Pass with existing warnings. The ELF is AArch64 and exports `VSTPluginMain`, with `libc.so.6` and `libm.so.6` dependencies. SDK validation returned zero errors and 50 Q-Link geometry warnings for each three-theme build, and zero errors and 48 warnings for microQ alone. |
| BLD-03 | Pass locally. All five ZIPs passed archive integrity, module SHA-256, and private-content checks. The OpenMPC catalog validator passed with its installer-template warning. The executable installer lines match the archived 1.1.1 package. |

Build evidence is under `build/vavra-integrated-qa/`. The five ZIPs and `candidate-SHA256SUMS.txt` are under `build/vavra-integrated-qa/packaging/dist/`. These are local qualification artifacts using the existing 1.1.1 version code.

## Shared MPC queue

- **Ticket 20 · PAR-02.** Physical pads on the existing Pad Favourites QA package. The previous [ticket 14 results](2026-12-04-pad-favourites.md#verification) cover touchscreen recall and legacy project loading.
- **Ticket 23 · AUD-05 / LIF-02 / STA-04 / REL-01 / PAR-02.** The ticket uses the new microQ package (ZIP SHA-256 `b85f86d74a5d7453d9cfa774c8d4f507b26f4032b785a708129754ad9dafe550`) and the four-bar, two-track project fixture. It covers the install and rollback, physical pad routing on the integrated binary, cold-load cache, project save/reopen with playback and Q-Links or automation, and the Arranger bounce after reopening with the source tracks muted.

Ticket 20 confirmed touchscreen recall of the first two slots on the earlier QA package. The physical pad case was blocked by remote-only access. Ticket 23 loaded the integrated ELF identified above on MPC One Gen 2 with MPC OS 3.10.1.12 and recorded these application results:

| Case | Result |
| --- | --- |
| AUD-05 | Pass. Arranger Bounce to Audio Track produced an eight-second, stereo 24-bit / 44.1 kHz WAV with four attacks at the expected positions. The clip started at tick zero and produced signal after reopening with both source tracks muted. |
| LIF-02 | Pass for the tested close cycles. The RAM harness passed. Two cold closes returned to 376,056 KiB PSS and zero Vavra mappings. The application PID changed on project close and the shared filmstrip cache was 1,262,424 KiB after each close. |
| REL-01 | Pass for the VST2 Plugins microQ package. All 1,223 candidate files were checked. After rollback, all 3,617 original file hashes matched and the application was active. |
| STA-04 | Pass. Both instances restored their sampled parameter values. The saved project retained 25 automation events and Cutoff replayed in Read mode. |
| PAR-02 | Blocked for physical pads. Automation replay reached Cutoff values 75 and 115. Remote-only access prevented physical pad presses. |

The ticket evidence is in the shared hardware session `2026-12-05-execution-file`. The earlier [CPU and three-theme cache results](2026-12-04-resource-optimization.md) and [1.1.1 release validation](2026-12-04-release-1.1.1.md) identify their own binaries.

## Integrated module CPU follow-up

Shared queue ticket 27 compared the exact integrated module above with the 1.1.1 Release module (`cdd7e1a9d2bbea2092676d08ab591902aeffbeb553f898b93643b4c82c7ecc73`) on MPC One Gen 2 firmware 3.10.1.12. The isolated VST harness used the same ROM, 44.1 kHz and 128-frame callbacks. CPU is expressed as a percentage of one core.

| Workload | Reference CPU | Integrated CPU | New dropouts |
| --- | ---: | ---: | ---: |
| One instance holding notes, 8 s | 63.32% | 62.51% | 0 / 0 |
| Two instances holding notes, 15 s | 111.80% | 106.92% | 0 / 0 |
| Two instances changing presets, 12 s | 111.62% | 106.00% | 0 / 0 |

Both modules delivered audio in every take. The integrated module's slowest measured render call sequence was 44.04 µs. No callback missed its 2.90 ms deadline. The temporary test directory was removed. The sustained timing comparison and the application's memory lifecycle are tracked independently.

Ticket 31 repeated the dedicated RAM regression and passed the DSP mapping and 4,096-frame RX/TX wraparound checks. Two paused instances measured 46,049 KiB PSS with the reference and 45,952 KiB with the integrated module. The corresponding peak RSS values were 48,440 and 48,328 KiB. These readings were taken with no editor or graphics cache in the harness. The application PID stayed unchanged and the remote temporary files were removed.

## Endurance follow-up

Ticket 41 alternated the reference and integrated module in four 60-second two-instance preset sweeps. Median CPU was 109.64% of one core on the reference and 105.24% on the integrated module, a 4.0% reduction. The worst timed callback on the integrated module was 68.54 µs. Neither build missed a host callback deadline. The reference had zero PCM dropouts in both takes. The integrated module reported one dropout in the first take and zero in the second, so it failed the zero-dropout threshold on this workload.

Ticket 49 opened the integrated module in the MPC application. The two-instrument copy repeated the original notes and automation across 36 bars. The transport reached bar 33 with stereo signal on the track and master meters. The process PSS was 423,716 KiB from the 8-second reading to the 64-second reading. No Vavra dropout entry was found in the app process journal during this run. The module was verified against its process mappings and the installed module was checked again after restoration. Evidence is in `2026-12-05-perf-qualification-01`.

Ticket 55 repeated the two-instance preset sweep twice for 60 seconds with ring telemetry enabled on the exact same module. Both takes had zero dropouts and zero late callbacks. CPU was 104.77% and 104.82%, and the worst callback was 74.08 µs. The isolated event from ticket 41 did not recur. Evidence is in `2026-12-05-perf-qualification-01/vavra-ring-trace.log`.
