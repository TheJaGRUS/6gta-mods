# SET_MAX_WANTED_LEVEL

- Engine hash: `0x56490000665A06F5`; native ID `0x11DC91E6D75B42D3`; handler RVA `0x3E90B70`.
- Arguments: 1 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-high`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
