# NEW_LOAD_SCENE_STOP

- Engine hash: `0x564900007C05B1F6`; native ID `0x63C1863CA574FEE6`; handler RVA `0x44608B0`.
- Arguments: 0 argument cells and 0 result cells, confirmed by 3 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `inferred-high`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
