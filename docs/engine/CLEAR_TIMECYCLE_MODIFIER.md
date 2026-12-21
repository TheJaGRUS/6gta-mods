# CLEAR_TIMECYCLE_MODIFIER

- Engine hash: `0x564900008D8DF8EE`; native ID `0x29CB6E04F1C0B50D`; handler RVA `0x3C066F0`.
- Arguments: 0 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
