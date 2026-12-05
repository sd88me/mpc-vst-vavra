# Vavra 1.1.0

- **Bounce to Audio Track** now supplies audio on demand during accelerated rendering in the MPC Arranger. A completed or cancelled bounce returns to live playback.
- **Lower memory use** on Gen 2. Vavra maps DSP memory on demand and shares graphics across the three skins. Filmstrip animations use fewer frames. In the MPC One Gen 2 comparison, the three-theme graphics cache grew by 109 MiB with the optimized skin, down from 256 MiB with the reference skin.
- **MPC Plugin SDK 1.1.** The release keeps the Vavra VST ID `VavQ` and the existing parameter order. The standard DSP audio buffers remain at 32,768 frames. A build option enables the 4,096-frame buffers for evaluation.

## Installation

- `Vavra-1.1.0-mpc-sdk.zip` contains the plugin folder to copy into `VST2 Plugins` on a drive visible to the MPC. `Vavra-1.1.0-VST2-Plugins.zip` includes the parent folder. External Plugin Support requires MPC OS 3.10.1 or later.
- `Vavra-1.1.0-mpc-aarch64.zip` is the OpenMPC package and includes the installer for the older `MPC.settings` format.

Choose the package for your installation method. Vavra requires a 64-bit MPC and your own microQ ROM in the plugin's `vavra/roms/` directory. The ZIPs include empty resource locations and instructions.

## Validation

The ARM64 engine and memory tests passed on MPC One Gen 2. Three consecutive on-device host runs passed at 44.1 and 48 kHz, including explicit and automatically detected offline renders and live playback after cancellation.

On MPC OS 3.10.1.12, the Arranger produced a complete eight-second stereo WAV at 44.1 kHz. The clip started at tick zero and played on both channels after reopening with the source tracks muted. The four physical Q-Links for MAIN's Filter 1 group changed their assigned controls. The SDK validator reported zero errors and 50 layout warnings for Q-Link frame geometry. Coverage for 1.1.0 is limited to the MPC One Gen 2 on the SDK installation path. [Hardware test register](../tested.json)
