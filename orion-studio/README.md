# ORION Studio / MK I

New integrated browser workstation, independent of the legacy Music Sketch, ORION GEN-SYS and Heliocentric deployments. Existing apps are preserved unchanged.

## Launch
[ORION Studio](https://butterfish1918-stack.github.io/butterfish1918.github.io/orion-studio/)

## 0.6 scope
- One versioned JSON project model; all workspaces edit the same MIDI-style notes and track parameters.
- Responsive desktop/mobile interface; 16 tracks, 1–128 arrangement bars, individual 1–128-step cycles, polyphonic notes, velocity and duration, undo/redo.
- Each track has up to 16 named, independent patterns with explicit arrangement placements and phase offsets. The arrangement can span 128 bars; all composition workspaces edit the selected pattern. Existing v1/v2/v3 projects migrate to v4 without changing their original bar masks or cycle phase.
- Pattern creation, duplication, renaming and deletion; range placement/clearing, arrangement duplication, start-bar selection and optional whole-song looping.
- Phrase copying, transposition, seeded variation and deletion. Copying can extend the pattern to 128 steps; coincident destination notes are replaced.
- Music Sketch: piano roll and tracker editing, editable, paged treble/bass staff, natural-note entry and existing-note deletion, note-duration symbols and cents annotations (not full engraving).
- MusicXML score-partwise import/export: uncompressed XML, concert pitch, 4/4, 1–16 parts, 1–128 measures; preserves written pitch including fractional alterations, note durations, multiple voices and barline ties within the grid's limits. Imports are quantized and use default velocity. Score layout, repeat semantics, tempo maps, transposing notation, grace notes, articulations and original synthesizer patches are not preserved. Export percussion is pitched rather than proper unpitched engraving.
- Orchestration workspace: 18 instrument profiles with approximate practical concert-pitch ranges, General MIDI program metadata and simple synthesized previews (not acoustic sample libraries). Reports notes outside profile ranges across arranged patterns.
- Harmony assistant: scale-degree triads, sevenths, fifths, inversions, audition and insertion into the selected pattern.
- Microtonal composition: per-note cents and 19/24/31/53-EDO scales, plus simplified Arabic, Persian, Ottoman and Byzantine scale sketches; internal synthesis, generation, JSON and MusicXML preserve cents. Ordinary MIDI output and export round to semitones. The current model permits one note per integer pitch per step, so very closely spaced simultaneous microtones can collide. These scale sketches are not comprehensive representations of musical traditions.
- MIDI import: standard MIDI formats 0/1, quantized to sixteenth notes, up to 16 track/channel groups and 128 bars. Import warnings describe unsupported tempo changes, MIDI controllers and other conversions.
- GEN-SYS project import: Western-tuned saved JSON, including written notes, chords, percussion, velocity and basic sound settings; live stochastic state is not imported.
- Factory presets and reusable local sound library, with JSON sound-bank import/export; choir, vowel formants and simple percussion synthesis.
- GEN-SYS: seeded stochastic generation, Euclidean and pulse patterns, chords and mutation.
- Heliocentric: orbital editor, independent cycles, probability and pattern rotation.
- Instrument laboratory, internal audio playback, volume/pan mixer, Web MIDI output and optional clock, standard MIDI export, local autosave and JSON transfer.
- C++ oscillator/filter proof of concept, compiled to WebAssembly and used for the FM wavetable. Other voices currently use native Web Audio primitives.
- Offline cache after successful initial online load. Browser/device restrictions apply, especially to Web MIDI and background audio.

## Architecture and limitations
This is an initial shared-engine implementation inspired by the three existing apps, not a feature-complete migration. Professional score engraving, direct Music Sketch/Heliocentric project migration, the original scale and synthesis catalogues, audio recording/editing, VST3 hosting, latency compensation, native desktop packaging, mastering and FM-1 integration are not implemented. The pitch staff supports note entry and removal but is not a full rhythmic notation editor. MIDI export is a deterministic rendering of active written notes; probability is not baked into export. Do not rely on browser storage as the only copy of a project.

The source code of the existing applications remains in ../music-sketch, ../orion-gen-sys and ../heliocentric. The new project lives in its own directory to use the established Pages deployment. A future native repository can contain this shared model, portable DSP and JUCE host.

## Compile the portable C++ prototype
```sh
clang++ --target=wasm32 -O3 -nostdlib -Wl,--no-entry -Wl,--export=render -Wl,--export=audio_buffer -Wl,--export-memory -Wl,--strip-all core.cpp -o core.wasm
```
The WASM binary is embedded as base64 in index.html for the self-contained runtime. Rebuild and replace that string when changing core.cpp. This small DSP prototype is not a real-time FM-1 firmware build.

## Next milestones
1. Browser and mobile usability regression tests; preserve scroll position and expand musical editing.
2. Audit and integrate the remaining custom synthesizers; improve legacy format migration, composition feature parity and audio architecture.
3. Move synthesis/sequencing into a tested shared native core; introduce native JUCE host and VST3 support.
4. Implement multitrack audio recording, mixing, automation, mastering and a documented cross-platform project format.
5. FM-1 target benchmarking and transfer protocol after the shared engine stabilises.

## 0.3 validation
JavaScript syntax and mocked DOM workspace rendering passed. Model tests cover independent copies, explicit arrangement phase, v1 migration, phrase copying/transposition, JSON restoration, undo/redo and 128-bar MIDI export/import (16 patterns per track). Live audio, physical MIDI, and real mobile/browser interaction still require device testing. MIDI import splits longer pieces into eight-bar blocks, quantizes timing and caps each note at 128 steps. Start-bar MIDI clock uses Song Position Pointer/Continue, which may not be supported by all devices. Transport loops the entire arrangement; this is not yet a full DAW audio timeline.

## 0.4 validation
JavaScript syntax, workspace generation with mocked DOM, microtonal generation, v2 migration, JSON cents persistence, chord inversion, range detection, and semitone MIDI rounding passed. MusicXML export/import passed a fixture-parser round trip covering a chord, fractional pitch alterations, a tie across a measure boundary, and XML escaping. This was not a standards-schema validation, external notation application test, real DOMParser test, or live audio/browser test. Real desktop/mobile and MIDI hardware testing remain outstanding.

## 0.5 instrument collection
23 selectable engines, 27 factory presets, grouped by source project. All seven identified sound-generation applications are represented by playable, adapted Web Audio voices: GEN-SYS subtractive/choir/formants/percussion; Heliocentric FM with independent modulation decay and ratio; Hyper-Liminoid shadow oscillator and damped feedback delay; Manifold coloured-noise drone, breath formants and clicks; Alchemist vowel sequencing and metallic coupled oscillators; ORION-TRANCE stereo beating, pulse and cyclic Shepard approximation; Clinical reference-pitch oscillator with frequency-linked filtering. No medical or therapeutic effects are asserted. The Alchemist source gzip bundles were decoded and inspected; the synthetic vowel voice is an adaptation, not a complete port of its speech DSP interface. System speech is a separate preview, not routed through the sequencer/mixer.

Other reusable functions: Rusty Needle-inspired saturation, echo, tape flutter and probabilistic muting; plucked-string voice and a local user-supplied sample player; original-project links for all identified music and auxiliary apps. Samples are session-only (15 MB / 30 seconds), project JSON saves only sample name and parameters. Reopen/reload the sample manually. No sample libraries copied. Saved sound banks retain the expanded parameters. Effects are per-note, not persistent channel inserts. Native C++ engine, plugin hosting, full legacy synth feature parity, clinical measurement and the original specialised graphical interfaces remain outside this release.

Validation: JavaScript syntax, mock DOM workspaces, mocked Web Audio graph construction and cleanup for every engine (FM fallback path), all 27 preset UI renders, sound parameter JSON round-trip, v3 migration and an effects graph passed. These tests do not establish audible fidelity, real audio scheduling, CPU use or mobile performance. Live device tests are outstanding. 48 simultaneous voice cap with oldest-voice stealing; feedback capped for stability.

## 0.6 native audio preview
The browser and mobile application retains its full v0.5 composition workflow. Use **Native session** to export a one-way, flattened `.orion-render` snapshot of the arranged internal-instrument notes and sound settings. Save the editable project separately as `.orion.json`. Muted/external-only tracks are omitted; sample audio, echo/flutter and Alchemist text sequences are not rendered natively. Probability is evaluated per note in native playback, not per step as in the browser. The C++ modes are approximations, not bit-identical to the browser. Resonance metadata is retained but not yet used by the native filter. The native engine has a 48-voice cap, fixed voice memory, stereo synthesis and scheduling, with no dynamic allocation inside the audio callback. The offline renderer produces 48 kHz stereo 16-bit PCM WAV. The experimental JUCE desktop player opens render snapshots, plays them via the audio device and exposes device settings; this is not yet a full editable desktop DAW. Native sample playback, ASIO, external MIDI, plugin hosting, recording, full desktop UI and native mobile builds are not implemented. Browser mobile remains supported.

Build the independent core:
```
cmake -S orion-studio/native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
Windows: `build/Release/orion-render.exe input.orion-render output.wav`. Linux: `build/orion-render input.orion-render output.wav`. The GUI build uses `-DORION_DESKTOP=ON` and fetches the pinned JUCE security release; review JUCE licensing before distribution. The build workflow publishes downloadable artifacts on successful runs. The first core CI build passed on Windows and Linux: all 22 modes generated finite non-silent output; stop, scheduling and invalid-input tests passed. 48 FM voices rendered two seconds in 0.239 s and 0.254 s respectively on the runners. Actual device audio latency and sonic fidelity have not been established.

## 0.7 desktop plugin and recording preview
The browser application remains v0.6. In the native player, **Load VST3** opens a trusted `.vst3` file/bundle. One component and one plugin slot are supported. A stereo effect is inserted on the master; a stereo-output instrument replaces the selected numbered snapshot track and receives channel-1 MIDI from a sample-offset scheduler. Original snapshot tracks are numbered after omitted tracks are removed. Overlapping same-pitch notes are retriggered; pitch offsets are rounded for VST MIDI. Native per-note probability/dropout does not apply to the replacement plugin track. Plugin output is mixed at master gain, not the original channel volume/pan. The plugin editor can be opened in its own window. There is no full plugin scan, crash isolation, plugin-state persistence, automation, latency compensation, plugin transport/playhead integration, multi-bus or multi-slot support. Do not load untrusted plugin binaries. ASIO remains disabled; use an available device backend.

**Audio device** permits up to two audio inputs; no input monitoring is enabled. **Record WAV** saves either dry input or final stereo output as 24-bit PCM at the device rate using JUCE's background threaded writer. Mono input is duplicated to stereo. Choose a new filename; a take is an independent WAV file, not yet an editable timeline clip. Stop recording separately from transport. Device changes, buffer overflow or missed callback lock interrupt recording and finalize a partial file with a warning. A full multitrack recorder and import of recorded clips into the shared project are still outstanding.

Validation: the standalone native MIDI timeline tests passed in CI on Windows and Linux (sample offsets, overlapping retriggers, selected track filtering, rounded pitches and reset). Earlier desktop configure/build errors have been corrected in source; the latest full JUCE compile and live VST3/audio-device/recording tests remain unverified. A source commit is not a successful GUI release. See the latest ORION Native Build in Actions for status and artifacts.

## Integrated Windows desktop preview (experimental)
The optional `ORION_EMBEDDED=ON` build packages the same browser composition interface as local resources in a JUCE WebView2 component, above the native audio/plugin/recording controls. Only local resource-provider navigation is permitted; third-party pages are not loaded inside the native bridge. Native play and Send to native transfer a validated, flattened render snapshot directly to C++; Native stop stops playback. Browser Play still auditions the Web Audio version, and its click stops the native transport. Native playback starts from the beginning and must be resent after editing. This is snapshot integration, not real-time bidirectional editing, native automation or plugin-state project persistence. The mobile/browser app continues to run independently, with bridge buttons hidden outside JUCE. The embedded Windows build requires WebView2 SDK at build time and runtime on the target PC. Build and live interface/audio tests are pending; the plain native player build remains available separately when compiled.

## 0.8 native mixer (first implementation)
Independent stereo stems from the existing 48-voice core; up to 16 channel instruments, two stereo effect slots per channel, two stereo master slots. Channel fader/pan with smoothing, mute/solo, peak readings and a fixed quarter-second stereo delay return with adjustable sends. Selected channel and slot determine the plugin editor/load/unload target. Plugin slots are in-process and only simple stereo buses are supported. Channel plugin assignments are protected by stable ordered track IDs supplied by the embedded composer; changed or unavailable track identities are rejected while channel slots are occupied, rather than silently reassign plugins. Existing standalone render files are still supported, but lack track identity metadata. Resending a matching embedded session refreshes gain/pan from the browser while retaining native mute/solo/send and loaded plugins. Browser project files do not yet save native plugin state or mixer-only controls. Automation, clip audio tracks, latency compensation, plugin sandboxing, multi-bus plugins and mastering are not implemented. Master output uses soft saturation; not a calibrated limiter. Multiple plugin operation and audio recording need real-device testing. CI tests cover stem isolation, fader/pan, mute/solo, sends and delay timing; see build logs for actual results. The earlier integrated v0.7 package remains available as a fallback.
