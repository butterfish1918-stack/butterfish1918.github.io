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

## Windows usability slice 1 — RC4 test candidate (unpublished)

| ID | Native entry point / action | Pass criterion |
|---|---|---|
| U01 | Session → Open project; open an existing disposable full session | Selected track, current device/channel names, transport and last-save status visible |
| U02 | Sources → Track signal chain; select empty layer 2 then recording insert 3 | Exact target displayed; instrument/effect type filters correct; no cross-slot load |
| U03 | Scan installed, then Add scan folder; use a multi-component VST3 bundle | Each component listed independently by vendor/name/UID; cancel retains prior cache |
| U04 | Load wrong type, remove bundle or fail instantiation after a known plugin is loaded | Specific error; existing plugin and state retained |
| U05 | Save full session, close, reopen saved snapshot | Arrangement, plugins and takes restored |
| U06 | Close window or select Install update; choose Cancel | Studio remains open; installer not executed |
| U07 | Choose Save and continue; cancel folder selection or cause write failure | Studio remains open; no installer launch |
| U08 | Choose Discard then Cancel or explicitly confirm | Only confirmed discard continues |
| U09 | Attempt close/update during capture, print, discovery or an archive dialog | Blocked until operation/dialog completed |
| U10 | Use 125–150% Windows scaling, smaller display; navigate with keyboard | Controls readable, selected component/target retained across refresh |
| U11 | Save a new project, then use New project or Open project | Explicit protection of previous work; no accidental export mistaken for full save |
| U12 | During Save and continue, move a mapped external MIDI fader and send MIDI Start; cancel or finish the save | No held external fader/transport changes alter the save snapshot or replay into the next project; fresh input works after cancellation |

Automated fixtures cover stable slot mapping, transition-choice/failed-save gating and synthetic component cache identities. They do not execute the full GUI interactions above. Record real Windows results separately. Native-only mode cannot save a complete composition project; it must not represent a rack export as a full save. Scan runs in the native host one bundle at a time; cancel takes effect between probes, and native plugin crashes can still terminate the process. Legacy bundle-level quarantine and favourites remain shared across components. Recoverable component load failures are cached separately and do not block sibling components; a crash or unknown bundle-probe failure still conservatively quarantines the bundle. Enumeration is cancellable; cancel during a third-party probe takes effect when it returns. No ASIO/device routing or audio rendering changes are in scope.

## Slice 2 — experimental ASIO build gate (not a release)

`-DORION_ASIO=ON` enables JUCE's bundled ASIO SDK for Windows desktop builds only; OFF remains the default. WASAPI and DirectSound are unchanged. The experimental branch compiles the integrated desktop without uploading an ASIO executable or publishing a release. Review the JUCE and Steinberg ASIO SDK distribution terms and establish the project's applicable license before distributing an ASIO-enabled binary. Device drivers are installed separately by the user.

| ID | Procedure | Pass criterion |
|---|---|---|
| D01 | Compile Windows integrated desktop with ORION_ASIO=ON | Build and desktop fixtures succeed; does not establish hardware compatibility |
| D02 | On a licensed test build, choose MiniFuse ASIO with the native driver installed | Driver and physical channels identified, playback and disposable capture work |
| D03 | Separately select ASIO4ALL and its configured device | Correct input/output, playback and disposable capture; no assumed equivalence to D02 |
| D04 | Switch back to Windows Audio, disconnect/reconnect interface | Explicit status; no unnoticed input substitution or resumed capture |

Device recall, mono capture, meters and take naming are not implemented by this build flag. Hardware tests remain blocked until a suitable test executable and Windows hardware session are available.

| D05 | Choose a driver, physical channels, rate and buffer; click Use and remember, restart | Exact approved configuration restored; no automatic replacement of input or driver |
| D06 | Unplug a saved interface before launch or during disposable capture | No unapproved audio processing or capture; previous profile retained; interrupted recording remains flagged |
| D07 | Change channels in Audio device without Use and remember; then approve explicitly | Changed route stays muted until approved; explicit approval writes local profile; no project modification |
| D08 | Corrupt a disposable local Audio device v1.xml profile | No automatic device fallback; settings accessible; explicit approval replaces invalid profile |

| D09 | Enable only physical input 2, select its named mono source, record known signal | One-channel 24-bit WAV contains input 2, not input 1 or duplicated stereo |
| D10 | Enable both physical inputs, record each mono then pair with distinct tones | Each mono file contains its own signal; stereo file preserves L/R physical order |
| D11 | Record master and premaster, then vinyl after mono recording | All remain two-channel WAV; no stale mono configuration |
| D12 | Change or disconnect device during file selection or capture | Explicit source reselection required; existing partial recording retained |

| D13 | Open Input meters before recording; send distinct levels to enabled inputs | Independent raw input peak and RMS, named physical source, peak hold and clip latch; reset clears hold |
| D14 | Stop input or disconnect interface, then change physical channels | No stale meter presented as live; new route clears prior readings; no software input monitoring enabled |

Raw meters are pre-processing and do not change gain, monitoring or the recording format. Signal indication uses a -60 dBFS RMS threshold, not a guarantee of recording suitability. Peak hold is latched until explicit reset or route change. The interface direct-monitor control is hardware-specific and remains outside ORION.

| D15 | Save a folder session, record the same physical source twice, reopen session and record again | Recordings directory under session; distinct increasing source-specific names; no existing file overwritten |
| D16 | Save/open a portable package, then Record as...; cancel or choose existing file | Package-specific sibling recording folder; cancellation creates no take; existing file unchanged |
| D17 | Cancel/abort project open or save; then start a new unsaved project | Prior destination retained on failure, cleared on successful new/recovery/raw-render open; unsaved recording asks for a destination |

The automatic naming applies to ordinary raw/master/premaster WAV recording only, not performance printing or vinyl archive. The recorded WAV is not automatically inserted into a track. The source name identifies a physical input or mix bus, not an assumed instrument. Exclusive file creation refuses a conflicting name; a failed writer may leave a reserved empty file rather than deleting a potentially externally changed file.

| D18 | Configure a live external MIDI track with missing output, then Play | Playback refuses missing port; reapply a valid output explicitly |
| D19 | Configure a live external MIDI track and try internal performance print or master WAV | Explicit omission block before files are created; raw physical recording remains available; committed routes and dry reamp handled separately |
| D20 | Unplug MIDI output during hardware playback, then reconnect | Poll detects missing output and stops transport; partial active WAV flagged; reapply port before restart |
| D21 | Open Recording preflight with disabled audio, missing MIDI input and no recording destination | Specific audio/MIDI/route/destination warnings; no promise of signal, clock lock or instrument response |

The conservative internal print/mix gate covers any uncommitted external MIDI route in the session, including unselected tracks (shared routing/bleed may contribute). Disable the live route or capture/import the external instrument first. Dry reamp uses existing audio and is exempt from the internal print gate. MIDI presence polling checks identifiers approximately once per second; rapid unplug/replug between polls and driver-level failures may be missed. No automatic physical audio return routing or MIDI hardware round-trip latency calibration is implemented.

| D22 | Open Record as..., restart the audio device with identical settings, then confirm filename | Old recording request refused even if driver and channel names match |
| D23 | Open safe native rack or send a different track identity set from composer | Prior project recording directory cleared; same-identity arrangement updates retain it |
| D24 | Remove or make project recording directory unavailable, then Record as... | Manual chooser remains usable at Music folder; automatic recording refuses unavailable destination |
| D25 | Recording workspace at 820 logical pixels and 125% / 150% Windows scaling | Wider named source selector and explicit Audio device / Hardware MIDI controls; actual visual acceptance required |

## Slice 3 — project/session recall

| ID | Procedure | Pass criterion |
|---|---|---|
| P10 | Save a new folder session then choose Save session twice | First save chooses directory; later saves reuse it; three verified immutable manifests remain |
| P11 | Save session as... and cancel; then save to another dedicated folder | Cancellation retains current folder; successful save switches destination and subsequent takes |
| P12 | Open a folder session, including relinked assets; then Save session | Save uses original session folder, not alternate asset folder; existing snapshots remain |
| P13 | Remove confirmed folder or fail save during close | No silent fallback or shutdown; Save as remains available after failure |
| P14 | Open portable package, new project, recovery or native-only rack | No stale folder reuse; first full folder save requires selection |

Save session writes a new verified timestamped manifest, not an in-place overwrite. Save as copies referenced managed assets, not arbitrary unreferenced raw recordings. Portable-package export remains a separate command. Unsaved-change detection is still conservative; no clean-state claim is made. All procedures require real Windows acceptance.

| P15 | Save two snapshots in one folder, save another portable project, restart and open Project browser | One entry per folder and package; last-used snapshot selected; earlier versions available |
| P16 | Move/delete a recent project or its last snapshot | Missing entry visible; no implicit latest selection; Browse files remains available |
| P17 | Open selected recent project or recovery after unsaved edits; cancel save/discard prompt | Current project remains open; selected file not loaded |

Recent history is machine-local, bounded to 24 projects and 200 visible snapshots per folder; it is not an asset inventory. Only confirmed saves and successful project restores update recents. Missing or invalid recent-list metadata must not block project save or open. Project names are folder/package names; custom project titles remain a future improvement.

| P18 | Save full session, edit browser notes, mixer gain or routing, wait for idle checks | MODIFIED shown for detected differences; close still asks for save/discard |
| P19 | Change VST state only, stop and click Check changes | Full plugin-state comparison detects difference when plugin exposes it; no plugin-state polling during playback |
| P20 | Cancel or fail save; open new or restored project | Prior saved baseline never replaced by failed save; new/open clears comparison until confirmed save |

Change detection compares browser composition JSON, serialized native rack metadata and plugin state at explicit or existing idle recovery checks. Routine idle structural comparison does not query plugin state or reset transport. Hash comparisons are informational, not a permission to skip close confirmation; external sample content, unsent transient edits and state not exposed by plugins are outside this check. A matching status is explicitly point-in-time. Existing project opens start without a comparison baseline until a new full save.

| P21 | Interrupt editor validation before native replacement | Timeout preserves previous rack and re-enables studio; late validation response ignored |
| P22 | Restore known different installed VST version | Original state deferred with explicit version reason; no application of old state to different known version |

Version checks require both descriptors to expose a version. Explicit preset application retains its previous behavior. Post-restore acknowledgement and recalled comparison baseline are not yet implemented.

| P23 | Open saved project and acknowledge applied composition | Baseline based on resolved saved rack, not recaptured live plugin states; current match remains unverified |
| P24 | Lose or mismatch editor application acknowledgement | No baseline or recent entry; playback and full save blocked; reopen project |
| P25 | Relink plugin explicitly and open | New save required to establish baseline |

The second-stage timeout cannot roll back an already replaced rack. It blocks normal playback and full save and requires reopening; it does not claim transactional rollback.

| P26 | Edit composition without sending it to native, invoke Recovery snapshot | Separate composition-only draft saved; no mismatched native rack checkpoint |
| P27 | Inspect and export composition draft | Explicit new JSON file, current session unchanged; no plugin or WAV state claimed |
| P28 | Rotate recovery with another project and legacy/damaged slots present | Only empty slots or same-project eligible slots reused; legacy and other project files retained |

Recovery v2 adds source and identity metadata; legacy v1 remains readable and protected from automatic rotation. There are 12 combined slots and 12 composition draft slots globally; if no same-project or empty slot remains, manual archival is needed. Unsaved identities use the first track ID; changes to that ID may create another group. Composition drafts are checked approximately once per minute while idle, only when the editor can provide a valid snapshot. Combined checkpoints remain five-minute idle operations. Draft export is not full session recovery and does not include browser sample buffers.

| P29 | Launch integrated desktop, force termination after idle recovery, relaunch | Interrupted-session prompt offers review or continue; no automatic restore/deletion |
| P30 | Exit normally, relaunch; run a second simultaneous instance | Clean shutdown removes owned marker; second instance does not clear or replace first marker |
| P31 | Place invalid or symlink session marker | Marker preserved; startup still usable, detection disabled |

The integrated desktop uses a local active-session marker protected by a lifetime interprocess lock. This indicates abnormal or incomplete shutdown, not a diagnosed crash or proof that recoverable changes exist. Dismissal leaves all checkpoints intact. Native-only preview does not write this marker.

| P32 | Open a recalled session with deferred VSTs and missing assets, then Session / Recall report | Named slots, reasons, asset paths, audio approval, MIDI and destination reported; no state changed |
| P33 | Copy report or open its existing recovery tools | Report copied locally; selected tool opens after report closes; no automatic replacement |

Recall report checks live referenced paths for presence only. Exact managed fingerprints remain checked during folder-open recovery. It does not continuously rehash audio or inspect archived equipment plugin states. Reopening the original project with its matching VST version is the supported deferred-version resolution path; no automatic migration.

## RC6 consolidation acceptance

| ID | Procedure | Expected result |
|---|---|---|
| P34 | Edit current project; inspect recovery from project browser or composer; select a checkpoint; cancel | Inspection is read-only; restore invokes save/discard confirmation; cancel retains current session |
| P35 | Open normal or safe project from composer with unsaved native work | Same full-session save/discard guard as native project opening |
| P36 | Change selected recovery checkpoint before accepting transition | Timestamp/size mismatch rejects restore; select again |
| P37 | Fail final recall acknowledgement and attempt full save | Save refused before requesting composer snapshot; reopen or deliberately discard |

RC6 release gate: run integrated Windows desktop at 100%, 125%, 150% scaling; open/save/reopen a disposable project with VST3 states and dry/wet recordings; simulate missing assets and version mismatch; force terminate after recovery and verify non-destructive startup prompt; test clean shutdown and simultaneous instances; validate real MiniFuse stereo/mono capture and ASIO4ALL with no silent fallback. These are manual tests, not satisfied by core or desktop compilation. Do not publish ASIO-enabled binaries until licensing/distribution requirements are cleared.

## Slice 4 — audio and MIDI editing

| ID | Procedure | Expected result |
|---|---|---|
| E01 | Ctrl-wheel over timeline and change zoom slider | Pointer/cursor anchored zoom, bounded to arrangement; bar.step ruler adapts |
| E02 | Shift-wheel or horizontal wheel, double-click clip | Scroll horizontally; double-click focuses selected clip |
| E03 | Drag ordinary clip body or inward edge; inspect preview and release | Preview only until release; single metadata edit; undo restores; WAV unchanged |
| E04 | Attempt drag on protected take or stale timeline | No drag edit; protected takes continue through comp tools |

At the initial E01–E04 stage, minimum zoom was one bar. Subsequent stages below add finer zoom, outward trims and linear crossfades; edit snap remains sixteenth-note or coarser. Actual Windows interaction and scaling tests remain outstanding.

| E05 | Zoom to one sixteenth-note step; enter absolute cursor step; use arrow keys | Bounded precision navigation; Shift-arrow uses selected snap; no audio change |
| E06 | Select clip while idle; switch waveform gain and lane height | Selected waveform requested; display changes do not alter audio or project gain |
| E07 | Request visible waveforms during active work | Refuse new preview requests; up to 16 source thumbnails retained when idle |
| E08 | Focus timeline canvas and Ctrl-Z/Y | Existing local timeline history used; text-field undo unaffected |

Waveform jobs already running may continue in the background. Thumbnail rendering is an overview, not a sample-accurate editor. The stored clip position remains an integer musical step. All changes are pending Windows GUI acceptance.

| E09 | Trim ordinary clip inward, then extend either edge to available original audio | Original offset/length preserved appropriately; beyond-source attempts rejected; no WAV rewrite |
| E10 | Drag past source or arrangement bounds, then release; try during playback | Invalid preview shown in red; no metadata change or history entry |
| E11 | Select an ordinary clip and place cursor within a staggered same-channel overlap; Crossfade overlap | Earlier fade-out and later fade-in match overlap; undo/redo changes both together |
| E12 | Attempt nested, triple, protected-take or conflicting-fade overlap | Explicit rejection; both sources and previous metadata unchanged |
| E13 | Shorten a clip with long fades; Clear fades; save and reopen | Fade lengths bounded to clip, stationary edge prioritised; clearing persists through existing rack format |

Crossfades are complementary linear ramps, not equal-power curves or destructive renders. They replace the two facing fades, retain outer fades, and require pre-existing overlap. The original audio duration is taken from resident or disk metadata; it is not inferred from a waveform thumbnail. Edits remain on the musical grid, and take references are protected. Windows GUI and auditory acceptance pending.

| E14 | Select ordinary clip; enter 12.5 ms in and 25 ms out with different curves; Apply fades | Independent numerical durations and shape shown; no musical-grid rounding |
| E15 | Apply excessive or malformed duration; attempt on a protected take | No edit or undo entry; existing envelope unchanged |
| E16 | Save and reopen nonlinear fades; open a legacy linear project | Curves retained in rack v31; old projects default to linear; linear-only saves remain v30 |
| E17 | Apply precision fades, trim, undo twice, redo, then make new edit | Named undo/redo buttons track successful edits; new edit clears redo; original WAV unchanged |

The three clip curves are linear, smooth S (smoothstep), and equal-power (sine). The overlap command still creates complementary linear fades; numerical editing permits independent curves and durations. Both resident and disk-streaming playback use the same envelope. Rack v31 is needed only when nonlinear curve metadata is present; older software cannot open those files. History remains local to the open timeline and limited to 32 edits. Windows GUI and listening tests pending.

| E18 | Drag a donor range, Hear base and Hear donor before Add range | Blue draft range, no recipe mutation or active take changes |
| E19 | Enable linked-channel and level-matched review | Same passage, equal-weight monitor average, attenuation-only RMS match; no effects or take activation |
| E20 | Add range, select a passage from dropdown, adjust boundaries/fade/donor, Replace selected | Recipe coverage updates, overlaps and excessive fades rejected, undo restores prior recipe |
| E21 | Zoom range, scroll, fit all | Aligned take waveforms and visible range; active/archived and rating labels |

Audition is direct WAV playback, not a real-time assembled comp or a production mix. Level matching scans the selected range synchronously and can take longer on large batches. Existing render-inactive and source-recipe persistence remain unchanged. Windows interaction and listening acceptance pending.

| E22 | In embedded composer, draw notes and drag a note horizontally/vertically; resize at right edge | Duration-length blocks; one edit on release; note cents and velocity retained |
| E23 | Shift-select multiple notes; nudge, quantise, duplicate, change velocity, delete; undo | Selection edits atomic; collision or bounds rejection leaves original notes intact |
| E24 | Select different pattern or track, undo/redo, reload | Selection is transient and does not leak to other patterns; project schema unchanged |
| E25 | Change roll zoom and octave, inspect velocity lane and native send | Visible note geometry follows existing pattern data; native snapshot still uses original timing model |

Piano roll is shared by browser and embedded desktop. The timing grid remains sixteenth-note steps; quantise aligns existing starts to a coarser selected grid. Duration blocks are clipped visually at the pattern end, without changing stored note duration. Selection and display controls are transient. Browser DOM and Windows WebView2 interaction tests remain pending.

| E26 | Select tool, drag rectangle across note bodies; Shift-add; cancel drag | Selected notes intersect region; no composition edits until a command |
| E27 | Copy/cut and paste at header cursor in another pattern; attempt collision | Internal clipboard preserves relative starts, pitch, cents, lengths and velocities; collision rejected; cut/paste undoable separately |
| E28 | Drag velocity bar for selected chord; release; undo | Relative velocity changes applied as one edit; bounded 1–127 |
| E29 | Humanise with same seed/amount on identical source; accent grid; octave transpose; create variation | Deterministic velocity changes, no timing jitter; independent new pattern, arrangement unchanged |

Internal clipboard only (not OS clipboard); velocity editing changes selected notes relatively and shows visible bars subject to horizontal space. Humanisation changes velocity only, not sub-step timing. New variation duplicates the entire pattern with deterministic velocity changes without placing it into the arrangement. Manual WebView2 acceptance outstanding.

| E30 | Apply connected MIDI ports; send incoming clock and stop clock | Observed BPM appears after sufficient pulses and disappears after silence; project BPM stays unchanged |
| E31 | Enable outgoing clock, then incoming Start/Stop | Mutually exclusive toggles; incoming Start/Stop follows local BPM only; input loss after external start stops playback |
| E32 | Use Stop / MIDI panic while idle or playing | Clear queued output, send Stop, sustain-off, All Notes Off and All Sound Off on all 16 channels; local recording stopped and partial file retained |
| E33 | Select physical return; choose Record return + play; cancel file chooser or disconnect before confirmation | Cancel leaves playback stopped; recheck source/device/ports; writer created before local playback starts; failed launch preserves partial WAV |
| E34 | Choose master return, disable output or enable incoming Start/Stop; attempt Record return + play | Preflight blocks unsupported launch; ordinary manual raw recording remains available |

Incoming MIDI clock is observed only, not tempo-following. External Start/Stop is serviced on the UI timer. Hardware capture starts the WAV writer before playback but does not compensate round-trip latency or auto-import/auto-stop the WAV. Monitor physical return through the interface; align manually in timeline. Actual MIDI devices and Windows GUI remain untested.

| E35 | Hardware MIDI → Align / import return; select a WAV with a known isolated reference transient | First-five-second waveform, threshold-based onset candidate and editable expected/recorded times |
| E36 | Use measured delay, edit offset and destination step; import | Sample-rounded source offset in ordinary clip metadata; original WAV untouched; end clamped to arrangement |
| E37 | Try negative delay, excessive trim, changed WAV, stale session or committed track | Reject without modifying project audio; no automatic route changes |
| E38 | Explicitly select disable destination external MIDI route and import | Only destination MIDI note route cleared; internal instruments and original recording unchanged |

Calibration estimates the observed reference delay in an existing WAV (includes instrument attack and capture/scheduling offsets). It is not an automatic electrical loopback measurement, a continuous external clock follower or a persistent device calibration. The candidate must be checked by ear; waveform search is limited to the first five seconds. Early returns require manual placement; negative trim is rejected. Windows listening and UI acceptance pending.

## Private RC7 test build acceptance

| ID | Action | Expected |
|---|---|---|
| E39 | Install RC7 Test alongside published ORION; compare shortcuts, folders and app settings | Separate AppId, executable directory, app data and WebView2 storage; published build remains intact |
| E40 | Open test copy of a project; change settings, save, restart | Test settings and recovery remain in test profile; no automatic published updates |
| E41 | Uninstall test build | Only test binaries and shortcuts removed; project and application-data files retained |

The private installer is non-ASIO (standard Windows audio backends), unsigned and intended for disposable project copies. The ASIO experiment remains compile-only pending distribution review. Plugin vendor settings and explicitly selected project files are not sandboxed. Tests E01–E41 remain hands-on until recorded against the exact build.

## RC7 preflight audit corrections

- Empty/zero-width marquee selects nothing; cancelling restores the previous selection. No-op note edits do not create undo entries; ordinary edits preserve note order and keyboard focus.
- A newer incoming MIDI transport command takes precedence over an older command requeued after lock contention. Pending file selection and active scans do not apply external transport or fader edits.
- Discovery checkpoint write failures stop the scan with an explicit error; previous persisted results remain. Re-run scan after correcting the storage problem. No automatic quarantine bypass.

## Stabilization: recovery, portable save and capture finalization

| ID | Action | Expected |
|---|---|---|
| B01 | Terminate a disposable scan while probing a bundle, restart | The incomplete bundle is quarantined via its durable Pending marker; prior discovery checkpoints remain; a scan-only session does not create a global live-plugin recovery gate |
| B02 | Interrupt a session with actual loaded VST3 instances | Live-session recovery gate and individual pending quarantine remain; acknowledgement archives the old journal |
| B03 | Make plugin library unwritable during a probe | Probe does not proceed without durable Pending record; explicit read-only reason; no subsequent probes |
| B04 | Save portable package with copied audio/equipment; simulate truncated or mismatched readback | Verification refuses publication before replacing baseline; previously saved snapshots unchanged |
| B05 | Stop raw mono/stereo or vinyl capture; simulate truncated, empty or mismatched finalized WAV | File retained and reported interrupted, not a successful capture; frame count/channel count/rate verified after writer closes |
| B06 | Exercise RIFF block limit | Reject block exceeding 32-bit container capacity, retain partial file |

Existing pending live-session journals are not automatically cleared, including journals created by older versions during scanning. User-reported acknowledgement failure still requires exact local error evidence. Discovery remains in-process; native third-party crashes are not process-isolated. Portable save readback temporarily holds a second parsed package (bounded by existing package limits). WAV finalization checks size and metadata, not bit-for-bit audio correctness.

## Stabilization: audio engine and signal integrity

| ID | Action | Expected |
|---|---|---|
| B07 | Two inserts report opposite latency changes without changing total latency | Playback/capture stops rather than using stale per-insert compensation |
| B08 | An active recording, mixing, group or master effect changes its channel count | Processing refuses the unsupported or changed layout, without passing a mismatched buffer |
| B09 | Invalid audio callback block during playback or review | Stop playback/review; recording/print flagged, output cleared |
| B10 | Sum or gain multiplication produces nonfinite master audio | Stop and flag recording/print rather than silently presenting zeroed samples as a successful mix |

Group mute is applied after its inserts; channel sends and sidechain taps intentionally precede group mute. Direct monitoring remains at the audio interface. These checks do not certify third-party plugin timing, physical routing or listening quality.

## Stabilization: timeline and comp consistency

| ID | Action | Expected |
|---|---|---|
| B11 | Repeat an identical move, fade setting or crossfade | No new undo step or clip revision |
| B12 | Edit timeline while review/save active | Operation refused before changing local history |
| B13 | Save/import comp recipe using a second member of its own base batch or excessive fade | Invalid recipe rejected consistently at UI, persistence and render validation |
| B14 | Match a single dry channel when another member lacks dry audio | Selected-channel review requires only its own source; linked review still requires every member |
| B15 | Start take review with unapproved or unavailable audio device | Explicit refusal |

Generation history and long-file review have been inspected, but generation recall and actual audio listening still require further acceptance. No source WAV edits are introduced by this patch.

## Stabilization: archive integrity

| ID | Action | Expected |
|---|---|---|
| B16 | Tag FLAC export; simulate invalid FLAC or existing staging file | No pre-deletion of source; failed rewrite retains source and does not overwrite existing staging |
| B17 | Extract CD, cancel or change disc at a track boundary | Abort before album publication; exact WAV byte length checked for each pass; repeated bytes compared |
| B18 | Archive audit finds different bytes with matching fingerprint | Report failure, not successful verification |
| B19 | Apply spectral restoration to invalid/nonfinite input | Refuse processing before FFT |

Two matching CD reader passes are not AccurateRip, offset-corrected or secure-rip certification. Physical CD drive testing remains outstanding. FLAC exports retain their existing decoded PCM verification; tag replacement uses a same-directory rename and fails closed if unsupported. Archive fingerprints are noncryptographic; do not substitute these for independent backups. Restoration quality requires listening tests.

## Stabilization: library access and conflicting operations

| ID | Action | Expected |
|---|---|---|
| B20 | Launch clean test profile with no arrangement; open Context tools | Plugin library and Diagnostics accessible; discovery-only mode cannot load a component into an unselected insert |
| B21 | Recovery pending or library read-only | Explicit reason; scan/load buttons disabled; recovery acknowledgement accessible where writable |
| B22 | Attempt another scan or archive operation during active scan, save or recording chooser | Conflicting operation refused |
| B23 | Select Open arrangement in empty context | Full-project transition guard in integrated build; native fallback in native-only build |
| B24 | Recovery acknowledgement reports long error | Scrollable persistent diagnostics message |

Native modal/window layout and third-party scanning remain subject to Windows desktop acceptance. No recovery gate bypass or production changes.

| B25 | Archive a pending recovery journal, with and without a conflicting destination | Preserve exact bytes; on failure retain gate and original report; never erase or overwrite an existing report |
| B26 | Scan installed bundles with quarantined entries | Show separate processed, failed and skipped counts; resume may omit previously cached and blocked bundles before counting |

| B27 | Scan a mixture of working, failed and quarantined VST3 bundles | Final counts distinguish processed, failed, skipped and not attempted; last failure remains readable and copyable after refreshing or filtering |
| B28 | Cancel during folder enumeration, then during component discovery | Enumeration cancellation reports that no bundles were probed in that pass; discovery cancellation retains completed checkpoints and reports the remaining count |
| B29 | Make discovery checkpoint storage unavailable during a scan | Stop with a checkpoint-specific error; count the unsaved bundle as failed and preserve the previous cache |
| B30 | View a long error while recovery is pending or the library is read-only | Scroll the diagnostic text; gate explanation remains visible in component details; scanning/loading stay disabled until safe |

| B31 | Attempt to unload during playback, count-in, review, scan, pending recording chooser or full save | Refuse without resetting the transport or removing the existing insert |
| B32 | Inject a graph rebuild failure during unload | Restore the entire previous slot, including automation, wet setting and comparison state; report if graph recovery also fails |
| B33 | Change the audio device or session/slot revision while asynchronous plugin creation is pending | Reject stale installation, leave previous insert intact and retain the prior library classification |
| B34 | Existing processor throws during reset before a new component is probed | Report reset failure, retain prior classification and do not start component discovery |

| B35 | Discover a trusted multi-component VST3 bundle | A separate scanner process returns exact component identities; the parent window remains responsive and each completed bundle is checkpointed |
| B36 | Scan a controlled crash or hang fixture | Parent survives; a hang times out after 60 seconds; interrupted bundle requires explicit retry; earlier results remain |
| B37 | Cancel during an active worker probe or close the discovery dialog | Terminate the worker and mark the interrupted bundle for explicit retry; no partial result is imported |
| B38 | Feed malformed, duplicate or wrong-bundle scanner XML | Reject entire result without replacing the existing discovery cache |
| B39 | Simulate failure to launch the scanner process | Stop discovery with a launch error; retain the prior plugin classification |
| B40 | Invoke scanner worker with invalid arguments | Exit nonzero without constructing Player or opening the studio |

| B41 | Launch controlled scanner subprocess with valid output, abrupt nonzero exit, missing or malformed XML | Only the successful, valid result is accepted; subprocess failure does not terminate the test parent |
| B42 | Worker writes valid XML but exits nonzero before normal completion | Discard the result; exit status takes precedence over output |
| B43 | Run shortened-deadline sleeping fixture and immediate cancellation fixture | Terminate and confirm exit within bounded wait; do not accept output |
| B44 | Launch desktop executable in invalid worker mode | Exact exit code 2; no studio window or project initialization |

B41–B44 are additionally covered by the scanner subprocess CTest target. The abrupt-exit fixture is not a real third-party plugin crash; physical VST3 testing remains necessary.

| B45 | Select an exact cached instrument/effect from a multi-component bundle | Resolve only the chosen component; no explicit in-process discovery call before instantiation |
| B46 | Select obsolete, duplicate, wrong-type or blocked cached component | Refuse before instantiation and preserve existing insert |
| B47 | Instantiated component reports mismatched identity or version | Refuse replacement; explicit rescan/retry required |
| B48 | Device or session changes during asynchronous creation, including a failed callback | Reject stale result before attributing failure to the component; preserve the prior classification |

| B49 | Audio callbacks stop beyond the watchdog deadline and resume before the next UI tick | Latch interruption before processing the returning block; stop transport and retain partial recordings |
| B50 | Reconnect the interface or change the device format while a recording chooser is open | Invalidate the captured device generation; refuse stale recording initiation |
| B51 | Processor throws during device reset, release or preparation, or rejects the new bus layout | Contain exception; keep processor state and refuse audio processing through incomplete graph; report need to inspect plugins and reopen device |
| B52 | Change audio device while recording chooser or archive work is active | Refuse conflicting device-settings operation |
| B53 | Return to a supported device format after a previous graph-preparation failure | Only successful preparation and approved route permit audio; no automatic transport restart |

| B54 | Reset throws after multitrack print completion | Abort commit; close writers and retain staged audio and journal |
| B55 | Graph rebuild fails during print activation | Restore prior clip inventory and all committed-track flags |
| B56 | Recover a finalized destination with invalid RIFF size, wrong frame count or stale data header | Reject rather than interpret unrelated trailing bytes as audio |
| B57 | Recover a missing staging file with an exact-length finalized destination | Copy only; report explicitly that destination identity is unverified |
| B58 | Recovery source changes during copy or is a symbolic link | Refuse that stream and retain the original |
| B59 | Completed recording journal cannot be deleted | Report remaining journal without treating successful audio commit as failed |

| B60 | Start ordinary mono or stereo capture and terminate the application before writer finalization | A version-two journal identifies the original WAV, channel count, rate and frame ceiling; copy complete available frames only |
| B61 | Recover interrupted 24-bit mono WAV with incomplete trailing frame or finalized odd-byte data length | Preserve complete PCM frames and correct RIFF padding; do not convert to stereo |
| B62 | Start vinyl capture longer than ten minutes and interrupt it | Recovery accepts the recorded frame ceiling; original staging capture stays unchanged; markers and archive metadata are not reconstructed |
| B63 | Open recovery journal for a direct recording still owned by another instance | Refuse while journal lock is held |
| B64 | Complete and verify a normal direct recording | Remove its journal only after verification; retain journal if recording failed or deletion failed |
| B65 | Restart with retained recording journals | Offer review or defer; no automatic recovery, import, deletion or overwrite |
| B66 | Read legacy version-one performance print journal | Preserve backward-compatible multitrack recovery |

| B67 | Fail graph rebuild after rack replacement begins during portable project recall | Retain extracted WAVs; block playback, rack capture and full save until successful reopen; do not claim previous rack restored |
| B68 | Fail project validation or asset extraction before rack mutation | Preserve previous rack; clean up only uncommitted extracted files |
| B69 | Device restarts during staged plugin recall with unchanged nominal rate and block size | Reject stale staged rack before replacement |
| B70 | Delay or reject composition acknowledgement after native rack replacement | Keep audio and saving blocked until successful acknowledgement or reopen |
| B71 | Submit duplicate browser save request during an existing save-and-continue operation | Do not cancel or replace the active save |
| B72 | Read back checkpoint with different valid rack or source identity | Reject replacement checkpoint and retain prior snapshot |
| B73 | Extract portable WAV whose readback does not match packaged bytes | Abort recall before replacing rack |

| B74 | Effect changes main/auxiliary bus topology without changing total channels | Refuse incompatible topology before processing; stop transport if it changes during playback |
| B75 | Instrument enables an output bus beyond the first eight supported buses or an unexpected input | Reject unsupported topology; do not silently discard enabled outputs |
| B76 | Instrument moves an enabled output between buses while preserving total channels | Stop playback and require routing recalculation |
| B77 | Instrument or recording insert changes topology/latency during a print block | Stop the print before the affected dry/wet recording checkpoint; preserve earlier partial audio and journal |
| B78 | Use normal stereo effects with disabled, mono or stereo first auxiliary input | Preserve supported packing and latency alignment; unsupported extra enabled auxiliary buses are rejected |

| B79 | Run composed synthetic impulse fixture with 1-, 7-, 64-sample and irregular blocks | All impulses arrive at master exactly 48 samples after source; no extra samples or stereo discrepancies |
| B80 | Compare dry and wet recording windows with distinct recording-chain delays | Both contain the original 128-sample duration, including source samples zero and 127; no shifted or missing impulses |
| B81 | Feed aligned sidechain into second insert after a seven-sample first insert | Main and key impulses coincide at sample 28 relative to source, independent of block boundaries |
| B82 | Combine two unequal-latency groups and direct committed-clip path | All paths meet at the same master sample with expected summed amplitude |

B79–B82 have a composed renderer self-test using synthetic exact-delay processors and the production compensation, routing and print helpers. This is not an end-to-end JUCE graph test or measured VST3/USB latency.

| B83 | Inject processor reset failure during a timeline move, trim, split or crossfade | Keep clip inventory and undo/redo history unchanged; no source WAV is modified |
| B84 | Undo or redo an edit whose newly referenced WAV is missing or has changed format/duration | Reject transaction without consuming undo/redo history |
| B85 | Edit or remove an audio clip in the older numeric editor during playback, review, recall or full save | Reject before changing clip state |
| B86 | Remove an individual active take in the numeric editor and inject a graph rebuild failure | Restore the previous clip inventory and committed-track flag; block audio if rollback graph also fails |
| B87 | Validate clips with negative/nonfinite source offsets or nonpositive/nonfinite lengths | Reject before accessing samples |
| B88 | Nudge or snap with extreme grid values | Clamp the result without signed integer overflow |

| B89 | Split a resampled clip at a fractional-sample grid boundary | Adjacent pieces use one shared half-open sample boundary; original samples and existing outer fades are reproduced within numerical tolerance |
| B90 | Trim the start of a resampled clip without adding an edge fade | Remaining samples preserve the original source phase and end boundary |
| B91 | Render split clips from memory and streamed read-ahead using irregular blocks | Outputs match sample by sample; no cache underruns in the fully supplied fixture |
| B92 | Crossfade two constant-level sources on fractional grid boundaries | Complementary linear fades preserve constant summed level throughout overlap |

B89–B92 use nine tempo/output-rate combinations (113.5, 137 and 179 BPM; 44.1, 48 and 96 kHz) with a 32 kHz source. The absolute clip start now uses the first sample at or after the exact timeline position instead of rounding to nearest. Fractional-grid clips in older sessions can consequently move by up to one sample; source files and session metadata are unchanged.

| B93 | Zoom or scroll into a trimmed clip, or display a source shorter than the clip reference | Waveform uses actual visible source intersection and occupies only corresponding timeline pixels |
| B94 | Replace or remove a previewed WAV while studio is idle | Invalidate cached timeline thumbnail when size or modification time changes; missing source preview disappears |
| B95 | Load comp previews with more than 12 available takes | Prioritize base and donor and bound thumbnail count |
| B96 | Request comp passage extending beyond actual source length | Reject rather than silently shorten requested range; tolerate only one-sample final arrangement rounding |
| B97 | Interrupt export between linked comp channels or dry/wet versions | Preserve original takes and incomplete-output marker; do not add partially rendered batch to session |
| B98 | Complete synchronized comp export | Verify PCM channel count, bit depth, sample rate and frame count before adding inactive clips; remove incomplete marker after commit |

| B99 | Overlapping and simultaneous same-pitch notes at fractional tempo, including last-bar notes | Deterministic retriggers, note-off before subsequent note-on, no scheduled notes held at arrangement end |
| B100 | Throw from MIDI event sink or reject invalid timeline reload | Exception reaches host fault handling; first failed emission not consumed; invalid load preserves previous schedule |
| B101 | Route identical sequence to native instrument and hardware MIDI channel 16 | Matching event frame and pitch; correct external channel; note release before MIDI Stop |
| B102 | Receive sustain, sostenuto, soft pedal and channel-mode reset messages from connected input | Supported controls reach the selected live instrument; other unmapped CCs remain excluded |
| B103 | Disconnect MIDI input during playback dependent on that input | Stop transport/reset local instruments, invalidate pending input commands; require explicit port reapply |
| B104 | Stop a routed external instrument or use emergency panic | Release pedals, send All Notes Off and center pitch wheel on addressed channels; emergency panic additionally sends All Sound Off |
| B105 | Pending external Start coincides with detected hardware synchronization failure | Fault handling takes precedence; do not restart in the same service cycle |

| B106 | Create invalid or duplicate notes through tracker, generator or phrase tools | Reject mutation, restore previous composition and preserve undo/redo history |
| B107 | Attempt an edit with no changes or inject a mutation exception | No unnecessary history entry; failed edit restores original pattern |
| B108 | Undo/redo a valid composition snapshot | Validate before consuming history; preserve exact note values and hydrate pattern accessors |
| B109 | Send a new arrangement while recording chooser, archive work or project recall is pending | Reject conflicting operation |
| B110 | Inject graph reset failure before native arrangement replacement | Stop playback; retain previous arrangement metadata; report graph fault |
| B111 | Inject graph rebuild failure after native arrangement mutation begins | Retain original audio assets and block playback/saving until complete project reopened |

| B112 | Read/write stereo streaming queue across ring wrap | Bulk copies reproduce individual sample reads; publish only complete written spans |
| B113 | Insufficient read-ahead for a resampled block | Reject before modifying destination mix or consuming cache |
| B114 | Change clip revision while playback graph is stale | Stop playback instead of rebuilding clip index or using old stream references inside audio callback |
| B115 | Decoder fails outside clip's audible interval | Do not stop playback solely for that inactive interval; report failure when its audio is required |
| B116 | Reset or preparation throws while starting playback | Stop and contain fault; no uncontrolled exception escapes the playback start handler |

B112–B113 have core regression fixtures. These changes reduce per-sample copying overhead, but do not establish measured CPU improvement, allocation-free third-party processing, or extended-session stability.

| B117 | Stress 64 streaming caches with irregular producer and consumer blocks, starting at nonzero absolute positions | Exact stereo samples across three complete wraps per cache; all capacity reclaimed after draining |
| B118 | Serialize/restore a 128-bar, 16-track arrangement containing 250,000 notes and 128 clip references three times | Exact serialized rack roundtrip and stable per-track clip index |
| B119 | Restart the restored dense arrangement 48 times | Stopped output silent; deterministic first 512 samples after every restart |
| B120 | Run the stress suite in CTest | Completion within the 120-second watchdog; report measured elapsed wall time without treating it as a real-time throughput guarantee |

B117–B120 are implemented in `orion-render --stress-test` (CTest `orion-core-stress`). The 64 caches hold 64 MiB of PCM in total, excluding overhead, and the fixture transfers 25,174,592 stereo frames. The producer/consumer blocks alternate in a single thread; this does not establish concurrent correctness, physical disk throughput, long-duration real-time performance, or JUCE/plugin memory stability. Repeated rack recall here tests the serialized core rack, not opening a desktop project with live VST3 instances.

The B01–B120 tables are manual/integration acceptance checklists, not a claim that all cases have been exercised in a running Windows GUI. Library discovery runs in a worker. Normal installation resolves the exact cached component without an explicit in-process discovery pass; JUCE and the plugin may still execute discovery internally during instantiation. Live instantiation, recall and processing remain in the DAW process. This is crash containment, not an operating-system security sandbox.
