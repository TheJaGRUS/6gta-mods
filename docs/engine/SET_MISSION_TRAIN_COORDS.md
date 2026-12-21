# SET_MISSION_TRAIN_COORDS

- Engine hash: `0x56490000D6D70803`; native ID `0xADCBB200795B4854`; handler RVA `0x4A90660`.
- Arguments: 5 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `inferred-high`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
