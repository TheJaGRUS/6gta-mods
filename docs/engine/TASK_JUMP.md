# TASK_JUMP

- Engine hash: `0x564900000356E3CE`; native ID `0xFB1F984EF51BF79E`; handler RVA `0x44C6EF0`.
- Arguments: 3 argument cells confirmed by the full script census. The handler reads 2 cells; the trailing cell is marked unused-by-handler.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/script-signature-supplement.json` and `handler-report.json` in `6gta-engine-re`.
