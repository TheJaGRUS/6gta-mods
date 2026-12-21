# VI_GET_PERSCHAR_CHARACTER_HASH

- Engine hash: `0x56490000B8E5B362`; native ID `0xE14D40F7F7B2B95D`; handler RVA `0x4BCDE10`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 53 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-descriptive`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
