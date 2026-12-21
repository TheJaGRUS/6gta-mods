# HAS_COLLISION_LOADED_AROUND_ENTITY

- Engine hash: `0x56490000851687F9`; native ID `0xAD4630A3414E9FF6`; handler RVA `0x3C0CE60`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
