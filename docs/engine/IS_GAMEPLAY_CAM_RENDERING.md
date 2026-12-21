# IS_GAMEPLAY_CAM_RENDERING

- Engine hash: `0x564900000EF276DA`; native ID `0xB7CB1BED799F158E`; handler RVA `0x3CD4260`.
- Arguments: 0 argument cells and 1 result cells, confirmed by 11 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
