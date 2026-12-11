# ORION Studio / MK I

New integrated browser workstation, independent of the legacy Music Sketch, ORION GEN-SYS and Heliocentric deployments. Existing apps are preserved unchanged.

## Launch
[ORION Studio](https://butterfish1918-stack.github.io/butterfish1918.github.io/orion-studio/)

## 0.2 scope
- One versioned JSON project model; all workspaces edit the same MIDI-style notes and track parameters.
- Responsive desktop/mobile interface; 16 tracks, 1–8 arrangement bars, individual 1–128-step cycles, polyphonic notes, velocity and duration, undo/redo.
- Music Sketch: piano roll and tracker editing, editable pitch staff (natural-note entry and existing-note deletion; not full engraving).
- MIDI import: standard MIDI formats 0/1, quantized to sixteenth notes, up to 16 track/channel groups and 8 bars. Import warnings describe unsupported tempo changes, MIDI controllers and other conversions.
- GEN-SYS project import: Western-tuned saved JSON, including written notes, chords, percussion, velocity and basic sound settings; live stochastic state is not imported.
- Factory presets and reusable local sound library, with JSON sound-bank import/export; choir, vowel formants and simple percussion synthesis.
- GEN-SYS: seeded stochastic generation, Euclidean and pulse patterns, chords and mutation.
- Heliocentric: orbital editor, independent cycles, probability and pattern rotation.
- Instrument laboratory, internal audio playback, volume/pan mixer, Web MIDI output and optional clock, standard MIDI export, local autosave and JSON transfer.
- C++ oscillator/filter proof of concept, compiled to WebAssembly and used for the FM wavetable. Other voices currently use native Web Audio primitives.
- Offline cache after successful initial online load. Browser/device restrictions apply, especially to Web MIDI and background audio.

## Architecture and limitations
This is an initial shared-engine implementation inspired by the three existing apps, not a feature-complete migration. Full MusicXML engraving, direct Music Sketch/Heliocentric project migration, the original scale and synthesis catalogues, audio recording/editing, VST3 hosting, latency compensation, native desktop packaging, mastering and FM-1 integration are not implemented. The pitch staff supports note entry and removal but is not a full rhythmic notation editor. MIDI export is a deterministic rendering of active written notes; probability is not baked into export. Do not rely on browser storage as the only copy of a project.

The source code of the existing applications remains in ../music-sketch, ../orion-gen-sys and ../heliocentric. The new project lives in its own directory to use the established Pages deployment. A future native repository can contain this shared model, portable DSP and JUCE host.

## Compile the portable C++ prototype
```sh
clang++ --target=wasm32 -O3 -nostdlib -Wl,--no-entry -Wl,--export=render -Wl,--export=audio_buffer -Wl,--export-memory -Wl,--strip-all core.cpp -o core.wasm
```
The WASM binary is embedded as base64 in index.html for the self-contained runtime. Rebuild and replace that string when changing core.cpp. This small DSP prototype is not a real-time FM-1 firmware build.

## Next milestones
1. Browser and mobile usability regression tests; preserve scroll position and expand musical editing.
2. Expand project length, direct legacy format migration, full notation and generation feature parity.
3. Move synthesis/sequencing into a tested shared native core; introduce native JUCE host and VST3 support.
4. Implement multitrack audio recording, mixing, automation, mastering and a documented cross-platform project format.
5. FM-1 target benchmarking and transfer protocol after the shared engine stabilises.
