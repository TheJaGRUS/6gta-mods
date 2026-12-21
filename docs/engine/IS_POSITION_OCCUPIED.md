# IS_POSITION_OCCUPIED

- Engine hash: `0x56490000452E8D9E`; native ID `0xBC7CEFEA7DA35C12`; handler RVA `0x3E8C290`.
- Arguments: 11 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
