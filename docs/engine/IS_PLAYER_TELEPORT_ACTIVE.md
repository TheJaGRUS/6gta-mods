# IS_PLAYER_TELEPORT_ACTIVE

- Engine hash: `0x564900003A11D118`; native ID `0x787C014AF7A11514`; handler RVA `0x4503460`.
- Arguments: 0 argument cells and 1 result cells, confirmed by 2 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
