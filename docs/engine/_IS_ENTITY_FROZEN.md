# _IS_ENTITY_FROZEN

- Engine hash: `0x56490000B07A3821`; native ID `0xA848BFF0F7C2B682`; handler RVA `0x3C0DE10`.
- Arguments: 2 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
