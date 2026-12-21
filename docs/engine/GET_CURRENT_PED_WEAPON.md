# GET_CURRENT_PED_WEAPON

- Engine hash: `0x56490000B0237302`; native ID `0x465FE2ABC5781BB4`; handler RVA `0x4A82950`.
- Arguments: 5 argument cells and 1 result cells, confirmed by 15 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
