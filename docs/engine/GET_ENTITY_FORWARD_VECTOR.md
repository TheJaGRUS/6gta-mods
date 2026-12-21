# GET_ENTITY_FORWARD_VECTOR

- Engine hash: `0x5649000084DCECBF`; native ID `0xA44F6468DBED263F`; handler RVA `0x3C09E60`.
- Arguments: 2 argument cells and 2 result cells, confirmed by 12 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
