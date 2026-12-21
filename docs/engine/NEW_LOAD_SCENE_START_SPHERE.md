# NEW_LOAD_SCENE_START_SPHERE

- Engine hash: `0x56490000FA037FEB`; native ID `0x40D0E830AEC0755A`; handler RVA `0x4460840`.
- Arguments: 4 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `inferred-high`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
