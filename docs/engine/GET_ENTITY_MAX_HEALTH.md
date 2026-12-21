# GET_ENTITY_MAX_HEALTH

- Engine hash: `0x56490000C7AE6AA1`; native ID `0x92E8F3C3EA28A89F`; handler RVA `0x3C0A3E0`.
- Arguments: 3 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-high`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
