# ORION Studio RC7 — private test candidate

Not a published update. Use independent copies of projects and WAVs. The installer uses a separate Windows application identity, directory and ORION profile; embedded composition uses separate WebView2 storage. Published updates are disabled. Plugin vendor data and user-selected project paths are not isolated by ORION.

## Scope
- Audio timeline: step zoom, waveform display, drag/trim, atomic crossfades, curve editing and local history.
- Take comp: audition-first selection, synchronized direct review, level matching, replace and render inactive.
- Composer: note blocks, multi-selection, clipboard, velocity gestures, deterministic accents and variations.
- Hardware: clock diagnostics, panic, physical WAV capture with local arrangement launch and source-offset alignment.

## Limits
Sixteenth-note positions, direct WAV comp review (not live processed comp), synchronous RMS scan, no external tempo follower or automatic round-trip calibration. Alignment is manually confirmed and does not rewrite WAVs. Nonlinear fades require rack v31. The private installer excludes ASIO; ASIO remains a separate compile-only experiment. No hardware certification.

## Suggested first pass
Install and launch; use a disposable project; run E01–E41 from ACCEPTANCE-TESTS.md. Record commit, checksum, interface, sample rate, buffer and defects. Stop on loss, crash or incorrect routing. No automatic migration of production settings. Uninstall leaves project files and test application data intact.
