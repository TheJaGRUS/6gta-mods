# APPLY_DAMAGE_TO_PED

- Engine hash: `0x564900004DC27FCF`; native ID `0x29C0E72B968EA831`; handler RVA `0x4BD88B0`.
- Arguments: 8 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
