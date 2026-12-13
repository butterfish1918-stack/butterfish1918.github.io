# Mandarin & Classical shared lookup — release candidate acceptance

Date: 2026-12-13

## Tested and deployed revisions
- Development code: 5df292f4f41497450caedfbd2b76af061870bbb2
- Isolated hosted preview: main revision 5cc31c450c82c2c5eac44839381e815a28926b71
- [Acceptance workflow](https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49125122817): all three jobs passed.
- [Pages deployment](https://github.com/butterfish1918-stack/butterfish1918.github.io/actions/runs/49125131765): passed.
- [Preview](https://butterfish1918-stack.github.io/butterfish1918.github.io/classical-preview/mandarin-lookup-test/)

The deployed app source matches the tested branch apart from preview labels and isolated browser-storage/cache identifiers. The previous preview and production Mandarin app are not replaced.

## Automated acceptance
Desktop (1280 × 900) and mobile (390 × 844): shared occurrence-based lookup, selection mapping, phrase resizing, English grammar questions, pinyin and script search, notes, contrast exercises, offline lookup, pack removal/reinstallation, failed update recovery, private reference import, archive preservation, existing Classical workflows and 11-column Mandarin TSV compatibility passed. Firefox and WebKit smoke checks passed. The offline study suite used a local HTTP server; this is not a claim of a live hosted browser acceptance test.

Modern Mandarin: 87,004 dictionary senses and 20 curated grammar constructions. Classical Chinese: 49,731 dictionary senses and 18 curated grammar constructions. See packs/MANDARIN-SOURCES.md and packs/README.md for provenance and limitations. These are reference corpora and rule-based contextual helpers, not comprehensive parsing engines or complete transcriptions of the user's books.

## Personal acceptance checklist (not yet performed)
- [ ] Open the hosted preview; confirm existing production/preview data are not shown or changed.
- [ ] Install Modern Mandarin; search simplified/traditional forms, pinyin and an English grammar query.
- [ ] Select two occurrences of 了 in different contexts; expand/contract a phrase.
- [ ] Save an occurrence note; queue a contrast; verify the answer is concealed until an attempt.
- [ ] Enable offline study, disconnect, reload, and repeat dictionary and grammar lookup.
- [ ] Reconnect, remove Mandarin pack, confirm saved notes persist and pack-dependent reviews pause; reinstall and resume.
- [ ] Export an archive; keep the backup before any future migration.

## Release gate
Personal hosted acceptance and explicit approval are required before any production promotion or data migration. No French pack or additional language is in scope. Private reference material is not distributed. This document records the tested revisions and does not itself change runtime code.

## Follow-up default-installation update
Both available full Chinese packs now provision on first connected use without an Install click. Prior accepted revision and CI links above apply to the earlier manual-install candidate. New acceptance covers first-run full counts, one upstream download, durable removal and reinstall; the new revision needs its own passing CI. Existing private edition data remain separate. The shell cache version is advanced to v15 for this change.
