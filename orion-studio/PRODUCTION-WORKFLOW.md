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
Current v0.9 preview has native stereo VST3 slots, audio clips, rack/package persistence, mixer automation and basic plugin delay compensation. It does not yet have dedicated per-track print/commit, auxiliary sidechain buses, bleed matrix, separate recording/mix chains, complete MIDI expression/host transport, or validated third-party mixing/mastering workflows. Prioritize these before duplicating mastering processors. All implementation and validation claims must be grounded in actual builds/tests.
