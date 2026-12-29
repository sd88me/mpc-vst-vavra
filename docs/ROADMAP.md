# Roadmap

Planned work, newest release first. Delete an item when it ships.

## Next release

- **DSP memory on MPC Gen2.** The MPC One Gen 2 on MPC OS 3.10.1.12 passed the Release `vavra_ram_test`, including demand paging and
  partial mapping cleanup. Two cold starts with the same blank project and skin gave application PSS of 423 → 390 MiB with one Vavra
  instance and 475 → 409 MiB with two. The sampled loading peaks were 563 → 390 MiB and 616 → 409 MiB. DSP and VST mappings returned
  to zero after track removal. The filmstrip cache grew by 256 MiB in both runs and returned to baseline when the last track was removed.
  With the optimized three-theme skin and DSP build together, the filmstrip cache grew by 109.1 MiB on the first instance and
  did not grow on the second. A four-bar project created from a blank project, with two Vavra tracks and 20 MIDI notes, saved
  with the standard rings and reopened after a full reboot with the smaller rings. All three themes and a mapped touchscreen
  control worked after reopening. The 20 Q-Link maps matched the reference in the package checks. The four physical Q-Link encoders
  for MAIN's Filter 1 group passed on the 1.1.0 Release build on MPC One Gen 2. Repeat on other supported Gen 2 models with a representative project.
- **DSP audio rings.** The 4,096-frame Release build (`-DVAVRA_SMALL_DSP_RINGS=ON`) used 49 MiB PSS with two instances in the VST test host
  on the MPC One Gen 2. The 32,768-frame build used 120 MiB. Both builds played a 15-second dual-instance workload without dropouts and
  exited cleanly after repeated unloads. The 4,096-frame build also played the two-track polyphonic arrangement in the MPC
  application with preset changes and zero reported live dropouts. The accelerated Bounce to Audio Track depleted the rings in both
  builds before the fix. The standard build reported 2,726 and 2,684 underruns, and the 4,096-frame build reported 2,714 and 2,762
  on the same saved arrangement. The archived 8-second standard WAV contained only brief signals. With demand-driven rendering,
  both builds produced an 8-second stereo WAV in the Arranger with all four attacks and no missing frames on either instance.
  At 44.1 kHz, the bounce attacks differed from live playback by at most 49 frames with the standard rings and 147 frames with
  the smaller rings. Both audio tracks played in stereo after reopening with the source tracks muted. With Gearmulator 2.2.28,
  tighter 68k/DSP synchronization and a firmware preroll reduced the maximum attack variation across five 4,096-frame bounces
  on MPC One Gen 2 from 288 to 48 frames (1.09 ms at 44.1 kHz). The maximum difference from the 32,768-frame reference was also
  48 frames. The build now defaults to 4,096 frames. `-DVAVRA_SMALL_DSP_RINGS=OFF` selects 32,768 frames.
- **Cutoff on a held note.** On the MPC One Gen 2, Init Sound V1.3 gave the same result with the reference and both optimized builds.
  The parameter value changed during the held note, while the measured audio level remained at the value set on the note attack.
  The engine regression test now checks the audible cutoff change on fresh note attacks.
