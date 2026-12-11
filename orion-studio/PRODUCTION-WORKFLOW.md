# ORION Studio — Production workflow requirements
Recorded 11 December 2026 from the user's description. This is a design baseline, not an implementation or third-party compatibility claim.

## User's workflow
1. Compose and listen to MIDI instrument performances.
2. Build the recorded sound before committing: microphone modeling (IK Multimedia T-RackS Mic Room), compression, tape simulation and other recording-style effects.
3. Commit the processed performance to audio, then continue working with recordings.
4. Guitar: MusicLab RealEight into AmpliTube (usual choice) or TONEX, then print the sound.
5. Use iZotope Neutron and sidechain relationships to reduce frequency conflicts. Deliberately allow some audible cross-channel bleed to emulate a live recording.
6. Aim for a convincing live, physical, tape-like recording character, then master using iZotope Ozone.

## Host architecture and priorities
- Separate performance source, recording insert chain, print/commit boundary, audio take, mix insert chain and master chain. Preserve the editable MIDI and original plugin settings when committing; suppress the live source to avoid doubling. Support uncommit, alternative takes and reprinting.
- Real-time print first for dependable third-party plugin/hardware operation, then optional faster-than-real-time bounce after testing. Record individual pre-fader wet takes with optional dry capture, tail handling, accurate placement and delay correction; support simultaneous multitrack printing. Never bake Ozone or downstream Neutron processing into recording takes by default. Allow an explicit user-selected print boundary.
- Expand ordered serial insert slots and support genuine stereo auxiliary VST3 input buses; separate main signal from detector/key signal. Enable pre/post-fader sends, source/destination assignment, selectable sidechain keys and group buses. Reject instantaneous feedback cycles; avoid uncontrolled routing loops.
- Distinguish spectral masking from actual phase cancellation. Neutron Unmask relies on appropriate sidechain routing; phase/polarity tools and mono/correlation meters address coherence issues. Do not equate sidechaining with phase correction.
- Separate audible bleed matrix from non-audible detector sidechain routing. Offer independent adjustable crossfeeds, optional gain, pan, filtering and short propagation delays; take from a defined pre-bleed source to prevent recursion. Start with bleed disabled; user controls intensity. Preserve timing, polarity and gain staging. Shared room/ambience returns and optional tape workflow should remain distinct from bleed.
- Support guitar articulation/key switches, MIDI CC, pitch bend, sustain, and accurate host transport/tempo reporting for RealEight and other instruments; verify actual installed version. Support RealEight -> AmpliTube or TONEX -> optional recording inserts -> audio take.
- Complement owned plugins rather than duplicate them: transparent floating-point mixer, optional safety processing rather than mandatory soft saturation; pre/post gain/peak/loudness/spectrum, phase correlation, bypass, reference comparison; use Ozone as final mastering chain.
- Store source, printed takes, inserts, routing, sidechains, bleed and mix/print boundaries in the unified project, with plugin binaries external. Mobile can edit arrangement and play compatible printed audio once supported; native VST plugins remain desktop-specific.

## Suggested acceptance tests
- Print a MIDI instrument with a microphone model, compressor and tape effect; compare take to monitored chain, confirm tail and sample alignment; switch source/take without double playback and reprint.
- RealEight articulation and tempo behavior into AmpliTube or TONEX; verify plugin chains, playback and saved state.
- Neutron receives specified external sidechain keys and changes its processing without mixing the key into the audible channel. Test compatible inter-plugin communication separately, not assumed.
- Add a controlled audible bleed feed and independently adjust its level, spectrum and delay; verify no feedback, no unintended summing, mono compatibility and latency alignment.
- Reopen full project with printed takes, archived sources and routing intact; export pre-master and Ozone-processed output.
- Verify native VST3 compatibility with user's installed editions and real audio hardware.

## Current gaps
Current v0.9 preview has native stereo VST3 slots, audio clips, rack/package persistence, mixer automation and basic plugin delay compensation. Separate recording/mix chains (four recording inserts and two mix inserts) and selected-track real-time print/commit with source/take switching are now implemented in source; GUI/runtime validation remains outstanding. Auxiliary sidechain buses, bleed matrix, layered instruments, multi-output plugin buses, complete MIDI expression/host transport and validated third-party mixing/mastering workflows remain outstanding. Prioritize these before duplicating mastering processors. All implementation and validation claims must be grounded in actual builds/tests.

## Extended production requirements — layered performances and studio realism (11 December 2026)
User explicitly sometimes layers multiple VST instruments on the same musical part, especially drums. Treat one musical part/performance as a shared MIDI source feeding multiple parallel instrument layers, not a single plugin slot. Preserve independent layer MIDI filters (notes/ranges/channels/velocity, drum map, transposition), expression, tuning, gain/pan/polarity, sample offsets, insert chains, latency, output routing and mute/solo. Support multi-output VST drum kits and separate close/overhead/room outputs where available; do not claim fabricated microphone isolation when a plugin only supplies a mixed stereo signal. One shared timing variation per played note for layered versions of the same instrument; independent controlled variation for distinct performers. Permit summed or per-layer/output recording and grouped source/take recall without doubling. Expand slots via bounded configurable chains rather than unbounded allocations; preserve existing single-instrument sessions.

### Performance realism
- Non-destructive, repeatable humanisation with separate timing, velocity, articulation, note length, phrasing, dynamics and tempo-map controls; correlated section groove, musician-specific offsets and phrase-level accents rather than independent white-noise jitter. Save the seed and allow lock/preview/regenerate of takes. Drum-specific ghost notes, accents, alternating hits, choke groups and optional limb-aware constraints; defer to plugin's round robins and articulations when available. Support MIDI CC, keyswitches, pitch bend, sustain, tempo changes and expressive automation. Keep quantized source available.
- Multiple takes and real double tracking: independently performed or deliberately varied takes, not simply duplicated panned files. Save performance decisions and print provenance.

### Virtual live room and control room
- Optional stage/room model with source and microphone coordinates, directivity, distance attenuation, frequency-dependent bleed, short propagation delays and early reflections. Offer a simpler manual bleed matrix; source taps immutable within processing block, no recursive crossfeeds. Separate shared room/overhead returns from sidechain detector keys. Configurable close/overhead/room/DI tracks, mono/stereo options, polarity, fine time alignment and phase/correlation monitoring. If source already has room/bleed, offer bypass to avoid double ambience. Bleed can be printed with the session or kept live as explicitly chosen; preserve routing when recalling takes. Multi-output support must precede true per-microphone processing for relevant plugins.
- Consistent acoustic environment across instruments, rather than unrelated reverb per track. Controlled and optional room coloration, cabinet/microphone/console/tape effects via existing plugins, preamp trim and calibration meters. Noise, hum, tape drift, crosstalk or wow/flutter optional and normally disabled; no blanket saturation or compulsory degradation. Preserve transparent floating-point path, user-defined analog headroom, loudness-matched A/B, clipping warnings, DC/mono checks. Separate intended acoustic delay from plugin delay compensation.
- Reamping: retain optional dry DI/source and wet take; route dry to alternative amps or mic chains without regenerating performance. Guitar: independent doubles and amp/mic perspectives, matched monitoring.

### Recording quality of life
- Dedicated Studio workspace: source/record/mix views, visible patchbay and layer/channel strips, input and pre/post-insert meters, clip indicators, VU/peak display, plugin bypass/order/copy, drag reorder, favorites, chain presets and quick templates (drums, guitar DI/amp, vocals, strings, full ensemble). Missing-plugin report, plugin scanning/cache, safe recovery and compatibility tests.
- Arm channels, record/print selection, linked multitrack recording, dry/wet parallel capture, count-in/pre-roll/post-roll, punch-in/out, loop takes, audition/comp, clip crossfades, automatic tail capture with bounded duration, freeze/unfreeze and batch reprint. Print progress/cancel safely; retain originals, automatic take naming/versioning, notes, timestamps, undo/redo and autosave/recovery. Guard source edits that invalidate takes, mark stale recordings, explicit reprint.
- Cue mixes, click/guide track not included in final print, input monitoring with latency warning, talkback-style notes/markers, recording slate, group mute/solo, solo-in-place vs exclusive solo, mono/dim/mute monitor controls, A/B reference tracks excluded from render. Meter and routing visibility; latency-calibrated audio recording.
- Export selection, dry/wet/mic/stem/bus/premaster/master exports with same start and optional tail; consolidated project with relative/embedded assets, source archive, templates, mobile-accessible arrangement and printed playback when implemented. No overwrite of takes; save-as/version history; disk/memory warnings. Keep processing optional and avoid restricting user to simulated studio workflow.

### Revised order
1. Shared-performance instrument layers and expandable recording chains, MIDI filtering/mapping and multi-output routing foundations (prioritize before sidechains/bleed).
2. Transparent gain staging, accurate transport/tempo and expressive MIDI; true auxiliary sidechains and group buses.
3. Per-layer and multitrack print, dry/wet capture, take management and punch/loop workflows.
4. Manual bleed matrix, virtual room/microphone geometry and phase tools; test live routing and print boundaries.
5. Studio templates, patchbay, metering/reference checks, reliable export and recovery.
Actual implementation and third-party plugin compatibility are distinct from these planned requirements. Test shared groove, independent layer mapping, multi-output routing, no doubled playback, per-layer PDC, aligned stems, bleed isolation, no feedback, and deterministic project recall before claiming complete support.
