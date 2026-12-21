# IS_PLAYER_SWITCH_IN_PROGRESS

- Engine hash: `0x5649000056135ACC`; native ID `0xAD6886E212DF34E0`; handler RVA `0x445FE00`.
- Arguments: 0 argument cells and 1 result cells, confirmed by 8 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
