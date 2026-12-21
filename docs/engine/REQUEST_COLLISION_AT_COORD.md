# REQUEST_COLLISION_AT_COORD

- Engine hash: `0x56490000CD9805E7`; native ID `0x9D5FCC36F5C8DF0E`; handler RVA `0x4469E80`.
- Arguments: 2 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: x64dbg recorded a live breakpoint hit at runtime address `0x00007FFF57439E80` on build 1794606036; the handler was reached during the live debugger-hosted session; no completed console result was captured for this call.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
- Live x64 evidence: 6gta-engine-re evidence/x64-live-handler-hits-20261221.json (commits 494f62f, df588a4); 6gta-mods docs/engine/observations-20261221-headless.md.
