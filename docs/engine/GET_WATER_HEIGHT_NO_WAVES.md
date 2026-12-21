# GET_WATER_HEIGHT_NO_WAVES

- Engine hash: `0x56490000262017F8`; native ID `0x5D9D3FC0230C96F5`; handler RVA `0x4A87930`.
- Arguments: 3 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
