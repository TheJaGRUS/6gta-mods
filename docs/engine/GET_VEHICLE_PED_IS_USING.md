# GET_VEHICLE_PED_IS_USING

- Engine hash: `0x564900006DE3AADA`; native ID `0xE5D157829F6B52FE`; handler RVA `0x4BF5050`.
- Arguments: 3 argument cells and 2 result cells, confirmed by 36 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: x64dbg recorded a live breakpoint hit at runtime address `0x00007FFF57BC5050` on build 1794606036; live dev-console invocation reached the handler; the HTTP client timed out while the debugger was single-stepping, so no return value was captured.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live x64 evidence: 6gta-engine-re evidence/x64-live-handler-hits-20261221.json (commits 494f62f, df588a4); 6gta-mods docs/engine/observations-20261221-headless.md.
