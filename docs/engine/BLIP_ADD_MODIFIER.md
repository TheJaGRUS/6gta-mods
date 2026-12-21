# BLIP_ADD_MODIFIER

- Engine hash: `0x564900001E268B96`; native ID `0x40E921D099D2C9B5`; handler RVA `0x44BC2F0`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 16 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
