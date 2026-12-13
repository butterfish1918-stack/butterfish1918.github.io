# Offline contextual ranker pilot — experimental preview

Development revision: fedf64782fbd10737c9e295475f0620d13f557e4
Frozen baseline: 76163d8fd660be05772132c29c03044337fce794
Baseline benchmark run: https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49131070090
Mandarin + Classical pilot acceptance (runtime-identical prior revision): https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49132375955
Final acceptance: https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49132412566
Compatibility: https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49132412602

## Scope
87 original constructed Mandarin cases, 32 headword families, ten existing grammar uses, 18 development / 16 replay / 53 held-out. 66 initial slot profiles, plus weak adjacent and tied alternative profiles; 15 Classical source-linked/negative cases and 10 narrowly scoped contextual use IDs. No expansion to 80–100 uses, no French. Chinese Notes dictionary counts remain 87,004 and 49,731; no private books copied. Profiles are versioned local evidence sidecars, separate from the shared worker and activated only with an installed compatible dictionary. Shell cache includes the small evidence assets; removal of dictionary data leaves the shell intact.

## Results
Held-out lexical recall 33/33 both, grammar recall 11/11 both, boundary recall 1/2 baseline and 2/2 new. Matched coverage lexical errors 22/30 baseline vs 0/30 new; grammar 0/10 both. New answers 30/32 answerable lexical cases, wrong assertions 0/3 no-answer lexical cases; baseline 2/3. Exact lexical evidence 21/30 new; grammar 10/10 new vs 9/10 baseline. These are editorially constructed cases, not a blind corpus; profiles were authored with knowledge of the benchmark themes and labels. No independent double annotation or general accuracy claim. Classical 15/15 targeted checks passed; these are existing source-linked excerpts and constructed negatives, not an independent held-out Classical corpus. Text witnesses checked against CText for Analects 2.17, Mengzi 1A.7, Shiji 48 and Xunzi Quan xue; Qing wording and source locators carried forward from the existing app.

Feedback replay: two distinct corrections, four later cases, 3/4 first alternatives correct with adaptation off and on. Duplicate and conflicting corrections do not increase adjustment, uncertainty gate unchanged. Broader adaptation is disabled. Exact correction memory is private and local; explicit metadata export excludes passages, titles and comments. Exact source or pack revision mismatch conservatively prevents automatic reattachment.

## Browser evidence
- CLASSICAL_BROWSER {"viewport": {"width": 1280, "height": 900}, "coldWorkerMs": 251.5, "offline": true, "separateSettings": true, "inferredActor": true}
- PILOT_BROWSER {"viewport": {"width": 1280, "height": 900}, "coldWorkerMs": 466.7, "warmWorkerMs": 0.2, "offline": true, "feedbackReloadUndo": true, "grammarBoundaryMissingExport": true, "repeatedLe": true, "ordinaryFallback": true}
- CLASSICAL_BROWSER {"viewport": {"width": 390, "height": 844}, "coldWorkerMs": 279.7, "offline": true, "separateSettings": true, "inferredActor": true}
- PILOT_BROWSER {"viewport": {"width": 390, "height": 844}, "coldWorkerMs": 496.4, "warmWorkerMs": 0.4, "offline": true, "feedbackReloadUndo": true, "grammarBoundaryMissingExport": true, "repeatedLe": true, "ordinaryFallback": true}

The browser tests run on desktop CI Chromium at desktop and mobile viewports, not physical phones. Existing ordinary lookup remains synchronous; new indexed contextual analysis runs in a Web Worker. Full general segmentation, corpus frequency prior (no reliable frequencies supplied), a naturally occurring blind benchmark, independent linguistic review and cross-version correction migration remain outside this verified pilot. Personal acceptance remains open; baseline is the default, experimental is opt-in per language. No production promotion or automatic migration of existing preview study data.

## v18 — compound-cue guardrails (2026-12-13)
Validated development revision: 54a1fee61361aa05d28f26001b90ba56e073c2bb
- Full-dictionary pilot: https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49133005694
- Compatibility: https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49133005739
- 16/16 constructed cue regressions passed: 9 misleading assertions suppressed, 7 positive controls retained. Original benchmark unchanged: matched lexical errors 0/30, grammar 0/10, lexical no-answer assertions 0/3, Classical 15/15.
- Evidence sidecar 1.0.1; shell v18. Older evidence revision corrections are not automatically reattached. This is a targeted rule guard, not sentence-level segmentation or independent linguistic evaluation.
- Only this isolated preview is updated. Existing production and other previews are not changed.
