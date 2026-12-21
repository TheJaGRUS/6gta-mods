# DOES_ENTITY_EXIST

- Engine hash: `0x564900003AC90869`; native ID `0xD1F0E9882BD42914`; handler RVA `0x3C07510`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 182 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
