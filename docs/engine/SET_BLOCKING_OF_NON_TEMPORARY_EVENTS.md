# SET_BLOCKING_OF_NON_TEMPORARY_EVENTS

- Engine hash: `0x56490000DFE34E4A`; native ID `0x9268240B607556B2`; handler RVA `0x4BD5CB0`.
- Arguments: 3 argument cells and 0 result cells, confirmed by 13 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
