# IS_ENTITY_A_PED

- Engine hash: `0x5649000055D33EAB`; native ID `0xD225B15A307E896E`; handler RVA `0x3C0D880`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 26 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: x64dbg recorded a live breakpoint hit at runtime address `0x00007FFF56BDD880` on build 1794606036; live dev-console invocation reached the handler; the HTTP client timed out while the debugger was single-stepping, so the boolean result was not captured.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live x64 evidence: 6gta-engine-re evidence/x64-live-handler-hits-20261221.json (commits 494f62f, df588a4); 6gta-mods docs/engine/observations-20261221-headless.md.
