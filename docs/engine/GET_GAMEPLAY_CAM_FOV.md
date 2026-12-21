# GET_GAMEPLAY_CAM_FOV

- Engine hash: `0x564900004D6B3BFA`; native ID `0x311391AF095691A5`; handler RVA `0x3CD1EA0`.
- Arguments: 0 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
