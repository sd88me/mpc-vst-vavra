# Vavra 1.2.0

- **Pad Favourites** on BANKS recalls saved favourites from the pads. Stop the transport, use Chromatic Pad Perform starting at C0, and select a range of 16 favourites. Choose OFF to use the pads for notes. [Pad Favourites setup](../docs/tests/2026-12-04-pad-favourites.md)
- **INIT** loads the initial sound. Vavra scans subfolders after the existing root banks. Renaming a favourite keeps its slot, RELOAD restores the active favourite, and MIDI Bank Select takes effect when followed by a valid Program Change. [Preset compatibility checks](../docs/tests/2026-12-04-preset-compatibility.md)
- The optional reduced-animation package keeps all three themes with 51 knob frames and 22 preset dial frames. The standard package keeps the full animations. [Graphics and CPU comparisons](../docs/tests/2026-12-04-resource-optimization.md)
- The ARM64 DSP and microcontroller changes reduce CPU usage in the measured two-instance preset workload. [Integrated candidate validation](../docs/tests/2026-12-05-integrated-candidate.md)

## Installation

Use the SDK package with External Plugin Support on MPC OS 3.10.1 or later. The standard SDK and VST2 Plugins archives contain the same plugin. The microQ-only and reduced-animation VST2 Plugins archives use the same instrument ID. The OpenMPC archive includes an installer that selects the existing VST2 Plugins folder on current firmware. Vavra requires a 64-bit MPC and your own microQ ROM in `vavra/roms/`. [Installation and upgrade instructions](../README.md#install)

The physical pad recall and OFF mode passed on the microQ package on MPC One Gen 2 with MPC OS 3.10.1.12. [Release candidate validation](../docs/tests/2026-12-05-release-1.2.0.md)

If black rectangles obscure labels on MAIN after updating the plugin, perform a full MPC reboot and reopen the project. This cleared the display issue during the MPC One Gen 2 qualification.
