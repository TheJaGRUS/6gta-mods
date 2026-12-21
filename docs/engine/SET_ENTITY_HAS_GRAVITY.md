# SET_ENTITY_HAS_GRAVITY

- Engine hash: `0x56490000E2F262BF`; native ID `0x5EF7C058F31248D7`; handler RVA `0x3C13B20`.
- Arguments: 3 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
