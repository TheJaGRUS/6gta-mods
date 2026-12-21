# IS_WAYPOINT_ACTIVE

- Engine hash: `0x564900005E4DF47B`; native ID `0x3954A11BDFD4E440`; handler RVA `0x44C0DE0`.
- Arguments: 0 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
