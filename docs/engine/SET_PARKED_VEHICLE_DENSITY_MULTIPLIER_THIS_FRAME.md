# SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME

- Engine hash: `0x56490000DD46CEBE`; native ID `0xC729E2B501205689`; handler RVA `0x4A908C0`.
- Arguments: 1 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
