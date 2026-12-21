# GET_TIMECYCLE_MODIFIER_INDEX

- Engine hash: `0x56490000594FEEC4`; native ID `0x6C1D4C2C58FAC6BD`; handler RVA `0x3C0C9D0`.
- Arguments: 0 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
