# GET_ENTITY_HEALTH

- Engine hash: `0x564900008E3222B7`; native ID `0x158C3F087DC97878`; handler RVA `0x3C09F50`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: `GET_ENTITY_HEALTH(PLAYER_PED_ID())` returned `180` (`0xB4`) for the living player; after `SET_ENTITY_HEALTH(player,0,0,true,true)` it returned `0`; after `RESURRECT_PED(player)` it returned `180` again.
- Catalog confidence: `verified-high`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`. Live evidence: 6GTA dev-console, 21.12.2026 second headless session; live-death-resurrect.tsv; observations-20261221-headless.md.
