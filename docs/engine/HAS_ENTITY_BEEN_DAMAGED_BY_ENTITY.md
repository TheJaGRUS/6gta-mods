# HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY

- Engine hash: `0x5649000007FC77E0`; native ID `0xEEBC537984918413`; handler RVA `0x3C0D1A0`.
- Arguments: 6 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
