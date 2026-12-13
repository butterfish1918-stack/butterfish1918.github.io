# ORION Windows acceptance tests

Record build commit, Windows version, device/driver, plugin versions, pass/fail/blocked, steps, and evidence. Never use the only copy of a recording or project.

| ID | Procedure | Pass criterion |
|---|---|---|
| P01 | Extract, verify manifest and launch standalone | UI opens, no crash |
| P02 | Launch integrated with WebView2 | Composition editor opens and exchanges data |
| P03 | Install without admin, launch Start Menu entry | Correct commit and mode |
| P04 | Remove installed test release | Projects/settings/archives retained |
| A01 | Select audio interface and play test tone | Correct output, no clipping or dropout |
| A02 | Switch 44.1/48/96 kHz and buffers | Graceful device change or clear error |
| A03 | Record stereo test, save, reopen | Correct duration, channel order and levels |
| A04 | Disconnect interface during disposable recording, then reconnect | Interrupted capture is flagged and retained; restart only manually |
| V01 | Load known VST3 instrument and effect | Editor opens, processing and state recall work |
| V02 | Attempt unavailable/incompatible plugin | Error, no destructive project change |
| V03 | Terminate disposable plugin session and restart | Recovery gate, safe opening and deferred state preservation |
| S01 | MIDI composition -> commit audio -> mix -> export | Reopened session reproduces result |
| S02 | Move project folder and reopen | Managed assets resolve or clear failure |
| S03 | Kill process during disposable session | Recovery tested, no original loss |
| S04 | Print dry/wet, compare latency-aligned captures and recall take | Separate assets and correct association retained |
| S05 | Reduce selected tracks, recall original and alternative generation | Both audio generations and relevant states retained |
| R01 | Extract known audio CD | Two-pass report, tracks readable; compare known rip externally |
| R02 | Record vinyl via wired input | Correct levels, sample rate, immutable original |
| R03 | Render restoration and compare difference | Original unchanged, expected audio and versions |
| R04 | RX working copy / external reimport / remaster | Source lineage, format and fingerprints verified |
| R05 | Export album WAV and FLAC with cover | PCM verified, player reads tags and artwork |
| R06 | Compare archive copy, alter one disposable file | Changed file reported, no automatic overwrite |
| L01 | Long session and large archive operation | No unexpected crash, record CPU/RAM/dropouts |

CI packaging does not execute these GUI/hardware tests. Do not mark them passed based solely on compilation. Record release blockers before distribution.
