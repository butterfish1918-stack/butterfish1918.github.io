# Phase 79 — Release candidate source audit

Scope: targeted review of archive output paths, export progress and capacity, device readiness, recovery snapshot gating, and backup verification. This is not a complete code or security audit.

| ID | Finding | Correction | Verification |
|---|---|---|---|
| RC-01 | Single-source export, RX exchange and edition exchange only excluded the current entry | Pass the selected archive root into each desk and reject destinations inside that tree | Native compilation and physical test pending |
| RC-02 | Single-source album progress regressed between tracks | Count completed write/read frames cumulatively | Native compilation pending |
| RC-03 | FLAC rewrite and repeated embedded artwork consumed additional disk space | Conservative capacity check includes temporary PCM-sized headroom and repeated cover bytes | Runtime test pending; compression size still varies |
| RC-04 | Device restart could permit a new operation before an outstanding fault notice was serviced; print preflight did not check watchdog | Require ready device without outstanding notice; gate print and input capture | Core regression added |
| RC-05 | Device range exceeded the native engine's supported sample-rate ceiling | Reject above 192 kHz | Core regression added |
| RC-06 | Recovery save could reset a count-in or review | Reject those active states | GUI test pending |
| RC-07 | Backup could fingerprint files modified during read | Compare size and modification time before and after | Runtime test pending; not an atomic filesystem snapshot |

Release gates: Phase 76 full build/package and corrected Phase 77 core workflow have passed. Later desktop/package validation and all hands-on release gates remain outstanding. Do not label the final release until the exact candidate passes the gates in RELEASE-GATES.md.

Known deferred issues: native ASIO, signed installer, actual VST3 fault isolation, physical audio and optical drive testing, codec/player compatibility, cryptographic archive hashes. No claims of hardware certification. A preview artifact may be tested on disposable data only.
