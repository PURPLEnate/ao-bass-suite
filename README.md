# AO Bass Suite (personal plug-in)

An Audio Unit for Logic Pro modelled on the traced Alpha Omega schematic, with the Alpha·Omicron's controls:
Blend, Level, Drive, Mod (Alpha to Omega), Growl, Bite and the footswitch.

## What's in it
Signal chain: Input Trim > Transpose > Noise Gate > Pedal (optional X-Over: lows skip the distortion
and get a one-knob compressor) > Cab IR > Post-cab EQ > Output Trim.

* Tabs at the top: pedal, cabinet (IR loader) and EQ. Cab and EQ each have a power button that removes them
  from the processing entirely.
* Transpose: -12 to +12 semitones, a low-latency waveform-aligned shifter (about 26 ms when tuning down).
* Presets: user presets are saved in ~/Library/Audio/Presets/Personal/AO Bass Drive (kept from the old name so existing presets stay). To make one a factory
  preset, copy its .aopreset file into presets/ and rebuild. The padlock next to INPUT keeps your input level
  when you change presets.
* Stock IRs: every .wav in irs/ is compiled in. Each IR is level-matched when loaded.

## Install
Double-click `dist/AO Bass Suite Installer.pkg` (if macOS blocks it, right-click it and choose Open).
Then in Logic: insert it on a track from Audio FX > Audio Units > Nert's Plugins > AO Bass Suite.

To rebuild from source: run `./build_and_install_mac.sh` in Terminal.

## How it's modelled
* Every filter stage comes from a nodal analysis of the traced component values (`tools/circuit.py`,
  `tools/gen_header.py` -> `Source/CircuitResponses.h`).
* The op-amp stages that clip in the pedal (U2B, U3A, U3B) clip at their supply rails, at 4x oversampling.
* Mod, Level and Blend are solved as the real resistive pot network, with their B/A/B tapers, including the way
  they load each other. Drive is the 100k C-taper pot in U3B's gain leg.
* Plug-in full scale (0 dBFS) is treated as 2 V peak at the pedal's input. Use Input Trim to drive it harder or softer.

## Known differences from the real pedal
* The schematic is the Alpha Omega; the Omicron drops its EQ, so the EQ section is left out.
* Jumper choices on the trace (R51 open, R37 closed, R58 open) were inferred, not measured.
* Op-amp clipping is a smooth rail-limit model, not a transistor-level simulation.
