# SET_ENTITY_CAN_BE_DAMAGED

- Engine hash: `0x5649000060B6E744`; native ID `0x46F179E0F2F92ADD`; handler RVA `0x3C13310`.
- Arguments: 3 argument cells and 0 result cells, confirmed by 2 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
