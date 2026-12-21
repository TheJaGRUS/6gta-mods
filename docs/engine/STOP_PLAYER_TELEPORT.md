# STOP_PLAYER_TELEPORT

- Engine hash: `0x5649000086AB8DBB`; native ID `0xB99FE417F7A7479E`; handler RVA `0x45093D0`.
- Arguments: 0 argument cells and 0 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
