# TASK_VEHICLE_DRIVE_WANDER

- Engine hash: `0x5649000036EC0EB0`; native ID `0x62CC82FFB7FEBD6A`; handler RVA `0x44C9430`.
- Arguments: 7 argument cells and 0 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
