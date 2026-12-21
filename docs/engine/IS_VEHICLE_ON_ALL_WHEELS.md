# IS_VEHICLE_ON_ALL_WHEELS

- Engine hash: `0x5649000010089F8E`; native ID `0xD69AB11FF2A2EE6A`; handler RVA `0x4A8A420`.
- Arguments: 2 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
