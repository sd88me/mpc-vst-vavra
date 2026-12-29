# Vavra test records

The local upstream checks identify the reconstructed source revision. The release and hardware records identify the binaries and packages tested in each campaign.

| Area | Records |
| --- | --- |
| Upstream branch preparation | [Local verification](2026-12-05-upstream-local.md) |
| SDK 1.1 migration and initial accelerated bounce | [1.1.0 release and hardware validation](../../release/notes-1.1.0.md#validation) |
| Accelerated bounce and 4,096-frame DSP rings | [Engine A/B on MPC One Gen 2](2026-12-02-engine-ab.md), [Arranger timing](2026-12-02-bounce-timing.md), [1.1.1 release validation](2026-12-04-release-1.1.1.md) |
| CPU and memory | [Optimization experiments](2026-12-03-optimization.md), [Follow-up](2026-12-03-optimization-follow-up.md), [Compact frames and reopen retest](2026-12-03-compact4096-hdi.md), [Resource comparison](2026-12-04-resource-optimization.md) |
| Skins, menus and Q-Links | [Skin and package validation](2026-12-02-skin.md), [Reduced-animation comparison](2026-12-04-resource-optimization.md) |
| Presets, project state and Pad Favourites | [Preset compatibility](2026-12-04-preset-compatibility.md), [Pad recall](2026-12-04-pad-favourites.md), [Physical pad follow-up](2026-12-05-release-1.2.0.md#mpc-one-gen-2-follow-up) |
| Integrated behavior and installation | [Integrated candidate](2026-12-05-integrated-candidate.md), [1.2.0 release candidate and OpenMPC installer](2026-12-05-release-1.2.0.md), [Hardware compatibility register](../../tested.json) |

Use the [build instructions](../../README.md#building-from-source) for the Linux host checks, ARM64 build and skin generator. Tests that start the emulator require your own microQ ROM. The reports distinguish desktop checks, ARM64 harnesses and the MPC application.
