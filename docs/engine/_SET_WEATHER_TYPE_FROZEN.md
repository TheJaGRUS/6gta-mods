# _SET_WEATHER_TYPE_FROZEN

- Engine hash: `0x56490000A24BE83D`; native ID `0x247EEB5028B53208`; handler RVA `0x3E91FC0`.
- Arguments: 1 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
