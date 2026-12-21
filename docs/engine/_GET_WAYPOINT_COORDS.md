# _GET_WAYPOINT_COORDS

- Engine hash: `0x5649000058AD4B58`; native ID `0x3C0878C4D64CF2F8`; handler RVA `0x44BE440`.
- Arguments: 0 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
