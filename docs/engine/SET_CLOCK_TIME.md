# SET_CLOCK_TIME

- Engine hash: `0x5649000026F6AF14`; native ID `0x04D21127C5AD3A60`; handler RVA `0x3CD69A0`.
- Arguments: 4 argument cells and 0 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-high`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
