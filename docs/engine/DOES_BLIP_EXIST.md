# DOES_BLIP_EXIST

- Engine hash: `0x56490000AE92DD96`; native ID `0xBF7F4C4E327D05E8`; handler RVA `0x44BDB20`.
- Arguments: 1 argument cells and 1 result cells, confirmed by 2 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
