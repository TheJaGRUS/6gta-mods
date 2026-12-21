# VI_GET_PLAYER_CHARACTER_HASH

- Engine hash: `0x564900005BB263C6`; native ID `0x6BB683FC651CCE47`; handler RVA `0x4500A90`.
- Arguments: 1 argument cells and 1 result cells, confirmed by 10 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-descriptive`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
