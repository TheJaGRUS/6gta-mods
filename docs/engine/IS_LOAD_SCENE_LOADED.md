# IS_LOAD_SCENE_LOADED

- Engine hash: `0x56490000325A0FBC`; native ID `0xA3F8F868F6F608E4`; handler RVA `0x445FA60`.
- Arguments: 0 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide-order-conflict`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
