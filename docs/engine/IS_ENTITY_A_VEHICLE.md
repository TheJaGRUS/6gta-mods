# IS_ENTITY_A_VEHICLE

- Engine hash: `0x56490000BE800B01`; native ID `0xA03313B33C26950B`; handler RVA `0x3C0D8E0`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 14 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
