# ORION Studio — Operating manual
Version 1.0 preview | Windows x64

This manual describes the native preview architecture and controls. It is not a certification of GUI, device or commercial plugin compatibility. Save disposable test projects before using valuable recordings. See WINDOWS-QUICKSTART.md for graphical setup, package verification and updates. Save and close the studio before installing an update. Session → Check updates opens the published release page only after explicit confirmation.

## 1. Studio philosophy and navigation

ORION separates composition, performance, recording, takes, mixing, mastering and equipment. The default 1970s analogue multitrack profile emphasizes listening and committing performances. Studio workflow profiles change terminology and navigation; production-method profiles are independent and do not automatically impose processing. Use Studio navigator and the workspace tabs. The era desk and production method assistant link to existing tools. The integrated application hosts the composition editor; the standalone build is the native fallback, not a full replacement for integrated project workflows.

## 2. First session

1. Verify the extracted package, launch Integrated/ORION.exe, and create a disposable arrangement in the composition editor. If the embedded editor cannot initialize, check WebView2 and launch diagnostics.
2. In Audio device, select the real interface and stereo output. Start at 44.1 or 48 kHz and 256–512 samples if supported; lower monitoring gain before starting. Current Windows builds do not include native ASIO.
3. Create a short arrangement with a lead and percussion track, then send the arrangement to native. Stop before changing routing or devices.
4. Play with the internal instruments first. F5 rehearsal, F6 play and F7 stop are recording-workspace shortcuts. Monitor-only click is not part of the committed recording.
5. Save a complete project to a new filename, and a directory session in a dedicated project folder. Reopen the saved test and verify its track identities, notes and audio before working on important material.

## 3. Sources and equipment

Select the mixer track and target slot before opening Plugin library. Browse only trusted VST3 bundles. Instrument layers can host several instruments on one source track; use Layer settings and Mic outputs to configure gain, transpose, polarity, mute and supported instrument output routes. Verify the actual drum microphone outputs rather than assuming a plugin exposes a particular layout. Native limits include 16 tracks, four instrument layers per track, and 128 audio clips. Check available insert positions in the patchbay.

Place tracking effects (e.g. microphone modeling, compressor and tape coloration) in the recording chain; place subsequent balance and corrective processing in mix inserts. T-RackS Mic Room is an example of an external commercial VST3, not a bundled or certified effect. ORION tape transport can add shared speed modulation, optional noise and crosstalk independently of saturation. Avoid accidentally applying two equivalent stages.

Use the studio patchbay to inspect routes, recording setup snapshots and chain presets to store repeatable configurations, and soundcheck to review gain, peaks and reference levels. Room and bleed send sound between sources; linked recording destinations must be armed together. Sidechain routes may require an additional plugin input bus. Do not enable unsupported plugin layouts.

## 4. Recording and commitment

Recommended sequence: composition → rehearse → soundcheck → recording preflight → arm linked tracks → print dry and wet → review takes → commit → mix.

Print selected source tracks through the recording chain. Choose a new output WAV path or dedicated take folder as requested. The dry stream represents the aligned source boundary; the wet stream represents the recording chain. Both are distinct files and the wet take retains a dry association when requested. Neither is replaced by a later print. Recording preflight checks configuration, available sources and other blockers. If a recording reports a dropout or clipping fault, retain the partial output for diagnosis but do not treat it as a completed take.

Review takes before activating them. Committing switches a channel to its chosen recorded performance, preserving composition and source configuration. Return to source when another interpretation is needed. Take comping and punch operations create new material from existing takes rather than rewriting the underlying WAV. Verify boundaries, channel selection and timing; changing arrangement tempo with archived takes is restricted.

Use Record WAV for the available input or mix recording tap; select the intended tap before starting. Hardware inputs must be wired and correctly gain-staged. Do not enable duplicate monitoring paths.

## 5. Tape reduction and historical workflows

The virtual tape track sheet is a logical allocation system. Assign tracks to slots and use Tape reduction to prepare a reduction/bounce. Select source tracks, a valid destination and reduction settings; preview and check overload before accepting the result. Reduction is a new generation, not deletion of source tapes. Original/reduced states and branch history can preserve alternative production decisions. Generation snapshots may capture mixer and equipment separately; recall only the elements intended. Save a new project generation after important changes. Test reduction with a disposable project first, especially when using third-party inserts.

## 6. Mixing and mastering

Use channel gain, pan, automation, inserts, group buses, sends and master gain after commitment. Sidechains use their configured source routing; muted channels may still feed internal paths, so verify the actual effect rather than assuming silence means no processing. Use the level-matched effect audition and plugin A/B tools to compare changes. Clear temporary audition settings before printing. Named mix snapshots and mix history support alternate decisions.

Set mastering input and output trims conservatively. Monitor volume, mono, dim and mute are listening controls and must not be mistaken for export gain. Compare peaks and RMS, listen at comparable volume, and avoid clipping. Native RMS matching is not integrated LUFS or true-peak analysis. Export to a fresh WAV and listen to the result outside ORION.

## 7. Project formats and backups

- .orion-project: portable package embedding referenced audio and equipment, subject to a 256 MiB asset budget. Third-party binaries and licenses are not embedded.
- .orion-session: versioned directory manifest with ORION Assets; use for larger projects. Move the entire directory including every referenced asset. Existing snapshots remain available.
- .orion-recovery: local checkpoint referencing existing files; not a portable backup. Integrated automatic checkpoints require a synchronized arrangement and eligible idle native session. Twelve slots, nominal five-minute interval, unchanged-state suppression. Damaged slots are protected.
- Rack and chain presets describe equipment and settings. They are not substitutes for a complete project backup.

Use Save session folder for major milestones, keep the project and archive outside the application installation, and copy complete folders to a separate backup. Do not delete unused-looking managed files without checking historical snapshots. Existing complete project files are not overwritten by the normal save path.

## 8. Archive & Restoration

Open Archive & Restoration from the Session tools. Choose a dedicated preservation root, separate from the listening library.

### CD
Use the Windows CD extraction desk with a compatible optical drive. Import audio tracks and review two-pass comparison results. This is not an AccurateRip certification or a full secure-ripping implementation; drive caching, offset correction, pregaps and mixed-mode handling remain limitations. Test a known disc before extracting a collection.

### Vinyl
Connect a turntable's line output or a phono preamp to the audio interface line inputs with appropriate cables. A turntable set to PHONO requires a phono stage. Do not feed line-level signals into unsuitable high-gain mic inputs. Set stereo channel mapping, keep peaks safely below clipping and monitor at low volume. Wired capture is preferred over Bluetooth for preservation. Select a supported sample rate and record a disposable excerpt first. Capture limits depend on rate and the 1 GiB managed-file limit. Mark sides and track locations; confirm the entire capture before accepting the archived original.

### Restore
Import an integer PCM WAV as an original. Verify the original, inspect waveform statistics and frequency probes, then open Restore. Use conservative de-click, de-crackle, hum and rumble removal settings. The difference audition helps detect musical content accidentally removed. Spectral reduction uses a selected noise-profile interval and a separate processing pass; avoid combining incompatible controls. Each rendered version is separate. The original is unchanged by ORION operations, but it is not protected from other filesystem applications.

### External processing
Export a new working copy for RX, Ozone or T-RackS. Preserve original sample rate, channel count and exact frame count. Select the actual parent in Editions, specify restoration or remaster, enter software and processing notes and import the finished integer PCM WAV. The provenance is user-declared. Equal lengths alone do not guarantee temporal alignment. Compare parent and edition with optional RMS matching. No direct archive plugin hosting is implied.

### Listening library
Album splits one continuous source into ordered frame ranges. The first boundary is frame zero. Adjust precise boundaries, track titles, artist and album details. Assemble / audit combines ranges from multiple entries, including two vinyl sides or individual CD tracks. Use a separate listening library directory. WAV preserves the source integer PCM resolution; FLAC supports 16/24-bit sources. Export verifies decoded PCM; no automatic gain, fades or resampling. FLAC tags and optional front cover up to 8 MiB are embedded; WAV uses sidecars. Mixed-format albums preserve each track independently, and player gapless behaviour is not guaranteed. Verify metadata and artwork in the actual listening player.

### Integrity
Verify archive checks originals and supported derivatives. Duplicate originals are reported, not deleted. Compare backup inventories two locally available separate trees; cloud placeholders must be downloaded first. Reports identify missing, additional and changed files using size and FNV-1a fingerprints. They are not cryptographic authentication or automatic repair. Save reports outside the archive, and keep an independent copy.

## 9. Recovery and troubleshooting

| Symptom | Action |
|---|---|
| No sound | Check output device, monitor mute/dim, stereo routing, gain and transport. Try the native instrument first. |
| Dropouts | Stop; inspect Diagnostics, increase the supported buffer, reduce load and test local storage. Do not continue a faulty recording. |
| USB disconnected | Stop, retain partial output, reconnect, verify actual sample rate and channels, restart manually. |
| Missing VST3 | Open without plugins; preserve deferred states and relink only to trusted matching software. |
| Plugin crash | Restart, inspect Diagnostics recovery gate; candidates are not proven causes. Acknowledge after review; interrupted individual loads need explicit retry. |
| Missing project assets | Use the alternate asset folder and verify matching fingerprints. Never overwrite the damaged copy automatically. |
| Damaged checkpoint | Select another checkpoint, verify assets and Open safely; save to a new project. |
| Interrupted print | Audio asset catalogue → Recover WAVs; select the applicable recording journal and preserve the surviving source. Recovery is limited to supported interrupted WAV layouts. |
| Embedded editor unavailable | Check WebView2 and the launch log. Standalone provides a native fallback with fewer integrated workflows. |
| FLAC export rejected | Check source bit depth, supported format, disk space and artwork size; use WAV if required. |

Diagnostics includes callback timing, lock misses, watchdog stalls, plugin faults, stream-reader counts, decoded memory and sampled per-stage timing. These are not system-wide CPU or total plugin memory. Do not share local paths or personal recording details unnecessarily when reporting issues.

## 10. Known release limitations

No signed installer, native ASIO, macOS package, process-isolated VST3 host, secure-ripping certification or automatic cloud repair. Current automation covers native core tests, synthetic PCM production and project recovery plus Windows compilation/package verification. Real GUI, physical interfaces, third-party plugins, actual optical drives, vinyl transfers and listening-player tests are release acceptance work. Consult RELEASE-GATES.md and ACCEPTANCE-TESTS.md before moving important sessions to ORION.
