# GET_GAMEPLAY_CAM_ROT

- Engine hash: `0x5649000013A010B5`; native ID `0xA7D6A859FDAD2D4A`; handler RVA `0x3CD1FC0`.
- Arguments: 1 argument cells and 2 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
