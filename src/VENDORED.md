# Vendored source

- `gearmulator/` (framework/{baseLib,synthLib,hardwareLib}, 3rdparty/libresample, cpu/mc68k, cpu/dsp56300/{dsp56kBase,dsp56kEmu,asmjit,vtuneSdk},
  waldi/common/{mqLib,wLib}): the microQ subset of [Gearmulator 2.2.28](https://github.com/dsp56300/gearmulator/releases/tag/2.2.28),
  commit `70a8632284e8602c942336a83585394fd23d870e`, with `source/cpu/dsp56300` at `8b731966f9792789adc39fe180a8cf68508f816a`
  (AsmJit at `3577608cab0bc509f856ebf6e41b2f9d9f71acc4`) and `source/cpu/mc68k` at `cc3693a23fde2ea97aec261198f9e6291ead5e5e`.
  GPL-3.0. The MPC port keeps DSP scratch mappings demand-paged on Linux and allocates software DSP RAM only when mapping fails.
  The DSP audio rings default to 4,096 frames. Set `VAVRA_SMALL_DSP_RINGS=OFF` to use 32,768 frames. The offline render drains
  MIDI input before running a short firmware preroll outside the take. During the take, the DSP can advance only a few frames
  beyond the 68k's last peripheral check, including when the 68k is waiting for the DSP.
  The MPC adapter decodes the new Gearmulator front-panel LCD messages for preset readback and display.
- `skin/parameterDescriptions_mq.json`: gearmulator's `source/waldi/microq/mqJucePlugin/parameterDescriptions_mq.json` (the microQ parameter table
  the Vavra editor is built from, with its "singledump" packet that gives the bit fields), from the previous snapshot
  `69981792efa44114aaafda91bed69faa4c96fc64`. `tools/gen_params.py` reads it.
- `skin/mqDefault/`: two images of the "mqDefault" skin of gearmulator's Vavra plugin (theusualsuspects): `mqDefaultBG.png` and
  `encoder_ranged_page0.png`, unmodified (see CREDITS.md). `tools/make_assets.py` cuts the background, logo, knob strip and tile from them.
- `src/dsp/fast_cores.h`: mpc-vst-plugins `wrapper/fast_cores.h`, copied 2026-11-03.
- `src/dsp/vavra_engine.cpp`: ours. It drives `mqLib::Device` through `synthLib::Plugin` on a thread of MPC's own process.
