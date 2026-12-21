# GET_VEHICLE_PED_IS_USING

- Engine hash: `0x564900006DE3AADA`; native ID `0xE5D157829F6B52FE`; handler RVA `0x4BF5050`.
- Arguments: 3 argument cells and 2 result cells, confirmed by 36 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
