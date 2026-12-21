# SET_ENTITY_COLLISION

- Engine hash: `0x56490000139FD37D`; native ID `0xF6BAC47309907DF6`; handler RVA `0x3C134D0`.
- Arguments: 5 argument cells and 0 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: x64dbg recorded a live breakpoint hit at runtime address `0x00007FFF56BE34D0` on build 1794606036; live dev-console call with `(player,true,true)` returned status `200`, native_call status cell `0`, raw result `0`. A subsequent collision-state readback was not captured.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live x64 evidence: 6gta-engine-re evidence/x64-live-handler-hits-20261221.json (commits 494f62f, df588a4); 6gta-mods docs/engine/observations-20261221-headless.md.
