# GET_ENTITY_CAN_BE_DAMAGED

- Engine hash: `0x56490000E4938B5D`; native ID `0x0D0FFA028A20618C`; handler RVA `0x3C09B60`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
