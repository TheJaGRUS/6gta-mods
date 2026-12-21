# SET_PED_CAN_RAGDOLL

- Engine hash: `0x56490000CF1384C4`; native ID `0xA95AB1D54ED7C88F`; handler RVA `0x4BD83B0`.
- Arguments: 3 argument cells and 0 result cells, confirmed by 2 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
