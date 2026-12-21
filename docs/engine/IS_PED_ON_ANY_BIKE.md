# IS_PED_ON_ANY_BIKE

- Engine hash: `0x564900004D885B2E`; native ID `0x94C74948338D2A83`; handler RVA `0x4BD1220`.
- Arguments: 2 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `inferred-high`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
