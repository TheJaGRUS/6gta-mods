# SET_ENTITY_HEALTH

- Engine hash: `0x56490000FBCD1831`; native ID `0x742054EA53D89812`; handler RVA `0x3C13BE0`.
- Arguments: 7 argument cells and 0 result cells, confirmed by 4 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-medium`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
