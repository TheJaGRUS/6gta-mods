# _GET_PERSCHAR_PED_INDEX

- Engine hash: `0x5649000064C18F6F`; native ID `0x9351E011CE38F58E`; handler RVA `0x4BCE040`.
- Arguments: 2 argument cells and 2 result cells, confirmed by 81 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
