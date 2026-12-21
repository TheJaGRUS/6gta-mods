# PLACE_ENTITY_ON_GROUND_PROPERLY

- Engine hash: `0x5649000016C4ED9B`; native ID `0x6188D2D66A786EC4`; handler RVA `0x3C0FBB0`.
- Arguments: 3 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
