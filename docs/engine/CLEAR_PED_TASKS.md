# CLEAR_PED_TASKS

- Engine hash: `0x56490000DE3316AB`; native ID `0xE9500D321E10C3ED`; handler RVA `0x44BD630`.
- Arguments: 4 argument cells and 0 result cells, confirmed by 7 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
