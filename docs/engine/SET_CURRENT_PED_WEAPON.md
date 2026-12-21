# SET_CURRENT_PED_WEAPON

- Engine hash: `0x56490000B8278882`; native ID `0xAB6883F352096D4D`; handler RVA `0x4A8ECA0`.
- Arguments: 8 argument cells and 0 result cells, confirmed by 7 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
