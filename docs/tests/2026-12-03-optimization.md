# Vavra CPU, DSP ring and skin optimization

The candidate uses Gearmulator 2.2.28 and MPC Plugin SDK 1.1 at repository base `17c6644` with local changes. The default engine build uses 4,096 DSP audio frames and polls while host audio is running. The 2,048-frame and compact frame layouts and demand-driven live refill are available for A/B.

## Graphics

| Case | Environment | Status | Observation |
| --- | --- | --- | --- |
| UI-01 / UI-02 | Windows, Pillow 9.5 | Pass | The three-theme output matched the original artwork for all 45 backgrounds, 75 menus and 21 filmstrips. Tabs and Q-Link data matched. The microQ-only run matched 15 backgrounds, 25 menus and seven filmstrips. |
| LIF-02 | Local calculation | Pass | The three-theme skin uses 142.16 MiB at four bytes per decoded pixel, down from 146.48 MiB for the previous full-frame knob layout. The compact single-theme microQ skin uses 47.48 MiB. |
| BLD-02 | Windows, SDK validator | Pass with warnings | Both VST2 Plugins layouts passed public validation with zero errors. The three-theme layout had 50 Q-Link geometry warnings and the microQ-only layout had 48. |
| UI-01 / UI-02 / LIF-02 | MPC application | Not run | Touch, physical Q-Links and tmpfs cache for the candidate skin require an application-level test. |

The split applies to the two regular knob sizes in each theme. The generator keeps the other filmstrips intact because the static body and cropped layers would occupy at least as many pixels.

## Engine

The compact storage preserves all 32 slot positions and keeps the first two slots together. The additional slots use separately reserved storage. The RAM test exercises empty, two-slot and full-width frames through concurrent push, batched pop and two wraparounds of both DSP audio rings.

The ARM64 Release module used for the hardware A/B had 2,048 frames and compact storage. Module SHA-256 `1f4a3e092ec3fdb2e08e4e64391d992ba0a8a40cffea697a07d414ae711ea710`. In that build the test selected polling with `VAVRA_POLL_REFILL=1`. The final source makes polling the default and selects demand-driven refill with `VAVRA_DEMAND_REFILL=1`.

The isolated RX/TX wraparound test passed under Windows/MinGW for both the 2,048-frame compact and 4,096-frame standard layouts. The full Windows MinGW harness build was blocked by the vendored Windows MMU and thread code, which needs Win32 placeholder APIs and structured exception handling absent from that toolchain. The Linux ARM64 Release builds use the Linux implementations of those paths.

The archived [engine A/B](2026-12-02-engine-ab.md) supplies the reference workload and historical figures. Do not compare real-time results across different CPU masks, rates, block sizes or render boundaries.

| Case | Environment | Status | Observation |
| --- | --- | --- | --- |
| LIF-01 / LIF-02 | MPC One Gen 2, ARM64 RAM harness | Pass | DSP mappings, demand paging, partial mapping cleanup and RX/TX wraparound passed. The engine diagnostics observed two RX and two TX slots per frame at boot and through the exercised preset and state changes. |
| Engine regression | MPC One Gen 2, ARM64 engine harness | Pass on retest | The first fixture disabled harvesting and lacked `sounds.dat`, so the ROM-name assertion failed. With the cache copied into the isolated fixture, the engine test passed, including a second instance and state round trip. |
| Bounce regression | MPC One Gen 2, ARM64 VST harness | Pass | All six 44.1 and 48 kHz takes passed, including explicit offline mode and automatic detection after a 150 ms pause. After cancellation the output was silent, and a fresh note played. |
| AUD-05 | MPC application | Not run | The candidate was tested in an isolated harness. The Arranger clip and playback after reopening need application-level verification. |

Two-instance memory runs on MPC One Gen 2 used 44.1 kHz and 128-frame callbacks. The archived 4,096-frame module with standard frames was built at the previous engine baseline and had SHA-256 `752bb2355d10668bf78a3e40e42534a9c049497eae0e734d008c0747fac4834b`. The runs alternated reference, candidate, candidate and reference. The candidate combined ring depth, storage and refill changes.

| Metric | Reference | 2,048-frame compact candidate |
| --- | ---: | ---: |
| Process PSS, two instances playing | 49.89–50.64 MiB | 40.54–40.58 MiB |
| Two render calls, p99 | 8–25 µs | 25–29 µs |
| Two render calls, maximum | 37–57 µs | 664–1,404 µs |
| Two-instance audio underruns | 0 in both runs | 0 in both runs |

Both candidate runs played the surviving instance after track removal and ended with no DSP or VST mappings. One reference run crashed on the final `effClose` after the playback sample. The pre-teardown PSS is included above. The combined comparison does not isolate the RAM saved by frame depth and frame layout.

The CPU A/B used the same candidate module and two repetitions per mode with two instances holding a six-note chord at 44.1 kHz and 128 frames. CPU uses one core as 100%. The block period was 2.90 ms.

| Metric | 500 µs interval | Demand-driven |
| --- | ---: | ---: |
| Whole harness process CPU | 128.35–131.51% | 131.47–139.14% |
| Voluntary context switches per second | 13,058–13,355 | 9,425–10,253 |
| Two render calls, p99 | 5.83–9.63 µs | 22.46–28.00 µs |
| Audio underruns summed across both instances, per trial | 1 and 0 | 7 and 4 |

The process used more CPU and delivered more underruns in demand-driven mode despite fewer context switches. The CPU profile attributes the largest shares to the MC68331 and DSP threads. The device did not expose a `perf` executable, so symbol-level JIT sampling was not run.

The final ARM64 rebuild passed for both DSP layouts. The experimental module in the validated skin packages has SHA-256 `bde0e9de181143355e1c60e2579a630717029c756901bfb1f8f366f831685965`. The standard module has SHA-256 `40d1f648a3df56299e073b08b6f5051339b8837fb168d0f96d79d0cffaee7562`. Hardware runs used the earlier hash above, with both refill modes selected explicitly during the timing comparison.

## Reproduction

Compare Release builds with `VAVRA_DSP_RING_FRAMES` and `VAVRA_COMPACT_DSP_FRAMES` varied independently. Use `vavra_ram_test`, `vavra_engine_test`, `vavra_bounce_test` and `vavra_perf_test`. See [the build options](../../README.md#engine-performance-comparisons) for the polling control and optional slot and JIT instrumentation.

See the [hardware follow-up](2026-12-03-optimization-follow-up.md) for the application checks, isolated memory comparison and CPU symbol profile.
