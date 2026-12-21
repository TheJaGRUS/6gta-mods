# GET_GAMEPLAY_CAM_COORD

- Engine hash: `0x564900009388CF79`; native ID `0xF467A691A6ACDFDF`; handler RVA `0x3CD1E40`.
- Arguments: 0 argument cells and 2 result cells, confirmed by 2 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: x64dbg recorded a live breakpoint hit at runtime address `0x00007FFF56CA1E40` on build 1794606036; the handler was reached during the live debugger-hosted session (it was also hit while triggering PLAYER_PED_ID); its HTTP response was not captured as a completed console result.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live x64 evidence: 6gta-engine-re evidence/x64-live-handler-hits-20261221.json (commits 494f62f, df588a4); 6gta-mods docs/engine/observations-20261221-headless.md.
