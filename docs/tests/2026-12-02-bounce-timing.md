# Vavra bounce timing at 4,096 frames

This December 2, 2026 campaign ran on MPC One Gen 2 with MPC OS 3.10.1.12, Gearmulator 2.2.28 and ARM64 Release. The worktree base was `44e2301`. The tested module SHA-256 is `622b66f7a2e21fc3ff116f77983d673ce6991135055bdbbf9e3a9a77ffc709e2`. Each take used a fresh copy of the two-track, four-bar, 120 BPM fixture with SHA-256 `cff6134b25b892560d5364f10716e3afc604f17b665961108cb0586871778991`. The [earlier A/B report](2026-12-02-engine-ab.md) documents muted-source playback after reopening for its two modules.

MIDI events had the same positions in the shifted takes. The first fix limited DSP advance while the 68k waited, reducing the spread of the later attacks to 56 frames, with up to 200 frames of variation at the start. The final fix caps DSP advance at four frames during accelerated rendering and adds a 2,048-frame preroll after the MIDI queues drain. That preroll lets the firmware finish pending commands before the render clock starts. The 68k wait and audio state publication are synchronized.

## Five Arranger takes

Each attack had to vary by strictly less than 2.90 ms across the takes and against the 32,768-frame reference. Each eight-second, stereo PCM 24-bit / 44.1 kHz WAV had to contain all four attacks with zero missing frames.

| WAV | Attack 1 | Attack 2 | Attack 3 | Attack 4 |
| --- | ---: | ---: | ---: | ---: |
| 32,768-frame reference | 1,289 | 1,297 | 1,305 | 1,297 |
| Take 01 | 1,337 | 1,297 | 1,337 | 1,297 |
| Take 02 | 1,305 | 1,297 | 1,305 | 1,297 |
| Take 03 | 1,313 | 1,337 | 1,297 | 1,289 |
| Take 04 | 1,289 | 1,297 | 1,305 | 1,297 |
| Take 05 | 1,297 | 1,289 | 1,297 | 1,337 |
| Spread across takes, in frames | 48 | 48 | 40 | 48 |

The counts are frames after the nominal MIDI positions at 0, 2, 4 and 6 s. The maximum spread and largest difference from the reference were each **48 frames (1.09 ms)**, down from a maximum spread of 288 frames in the earlier 4,096-frame retest. Attack counts matched at −70, −60 and −50 dBFS. All five saved projects place the clip at tick zero. Both instances reported zero late events, lost events and missing frames. In the sampled sustained regions, the longest simultaneous dip below −90 dBFS on both channels was two frames.

## Harness and build validation

The on-device VST harness passed engine, 4,096-frame RAM, explicit and automatic bounce at 44.1 and 48 kHz, and live recovery after cancellation. Reconfiguring the Release build without setting `VAVRA_SMALL_DSP_RINGS` selected 4,096 frames and reproduced the tested module hash. Setting it to `OFF` selected 32,768 frames. The original installed module was restored and checked by SHA-256.

| Case | Status | Scope |
| --- | --- | --- |
| AUD-03 / AUD-04 | Pass | On-device VST harness plus five Arranger renders at 44.1 kHz within tolerance. |
| AUD-05 | Incomplete | Saved clips start at tick zero. Muted-source playback after reopening remains open for this exact corrected module. |
| AUD-06 | Not run | The campaign compared attack positions. The sample-by-sample null test between live and offline output remains open. |

The local archive under `build/gearmulator-2.2.28/optimization/timing-fix-v2/` contains the WAV measurements (`analyse-wav.txt`), threshold comparison (`comparaison.txt`), on-device harness (`banc.log`), build checks (`default-build.log`) and restore record (`restauration.log`).
