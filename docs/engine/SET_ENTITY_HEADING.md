# SET_ENTITY_HEADING

- Engine hash: `0x56490000E0FF064D`; native ID `0xBA3B9AE430D463F9`; handler RVA `0x3C13B80`.
- Arguments: 3 argument cells and 0 result cells, confirmed by 3 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
