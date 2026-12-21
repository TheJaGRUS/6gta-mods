# IS_PED_IN_ANY_VEHICLE

- Engine hash: `0x564900003B0171EE`; native ID `0xE2DA35F466854298`; handler RVA `0x4BF5E90`.
- Arguments: 5 argument cells and 1 result cells, confirmed by 47 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: x64dbg recorded a live breakpoint hit at runtime address `0x00007FFF57BC5E90` on build 1794606036; live dev-console invocation with `(player,false,false,false)` reached the handler; the HTTP client timed out, so the boolean result was not captured.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live x64 evidence: 6gta-engine-re evidence/x64-live-handler-hits-20261221.json (commits 494f62f, df588a4); 6gta-mods docs/engine/observations-20261221-headless.md.
