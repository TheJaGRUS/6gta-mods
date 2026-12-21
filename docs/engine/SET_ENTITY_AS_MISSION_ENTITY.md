# SET_ENTITY_AS_MISSION_ENTITY

- Engine hash: `0x564900005D1F9E0F`; native ID `0xF7D1A79123E63D77`; handler RVA `0x3C12F00`.
- Arguments: 4 argument cells and 0 result cells, confirmed by 4 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
