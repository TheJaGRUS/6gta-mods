# GET_ENTITY_PLAYER_IS_FREE_AIMING_AT

- Engine hash: `0x564900008866D9D0`; native ID `0xF47CF152597E83EE`; handler RVA `0x44FF1E0`.
- Arguments: 2 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
