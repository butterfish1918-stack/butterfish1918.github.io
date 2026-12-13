# Accuracy target: 95%
User-directed target, 13 December 2026. Engineering completion percentages are not accuracy measurements.

## Release criteria (provisional operational interpretation)
- Primary: at least 95% precision for asserted contextual dictionary senses on independently labelled, representative Mandarin reading passages. Report the denominator, number of errors, abstentions and uncertainty interval.
- Coverage: provisional minimum 90% of answerable target occurrences, separately report unanswerable or ambiguous occurrences and false assertions there. Do not count abstentions as correct.
- Segmentation: target at least 95% exact-token-span micro F1, report precision/recall, sentence exact match, out-of-dictionary breakdown and corpus exclusions.
- Grammatical analysis: target 95% correct contextual grammatical interpretation; measure POS separately from grammatical construction and dependency analysis, with coverage, false assertions and end-to-end performance. No equivalence between POS and word sense.
- Evaluate Classical Chinese independently with source-linked texts and expert annotation; no Mandarin frequency or model transfer by default.
- Freeze model, thresholds, dictionary and evaluation protocol before independent testing. Split by source/document and near-duplicate family; record corpus licensing, provenance and confidence intervals. Existing GSDSimp development and previously inspected test splits cannot constitute a new blind release test.
- Avoid regression in ordinary lookup, offline use, personal feedback, notes and review storage. Do not deploy the new research scorer until integration and acceptance tests pass.

## Current evidence
v24 development segmentation F1: 74.46%. v25 UPOS accuracy with supplied boundaries and covered tokens: 86.50%, coverage 80.89%; ambiguous covered tokens: 76.95%. End-to-end exact span plus UPOS recall: 60.21%. General contextual sense accuracy is not established. No 95% claim.
v26 explores supervised character gap prediction independently of dictionary coverage; this is a diagnostic benchmark, not an activated reader feature.
