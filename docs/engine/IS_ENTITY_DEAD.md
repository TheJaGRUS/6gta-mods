# IS_ENTITY_DEAD

- Engine hash: `0x56490000B6F7CBAC`; native ID `0x18AFB44582A4E077`; handler RVA `0x3C0DDB0`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 11 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: `IS_ENTITY_DEAD(PLAYER_PED_ID())` returned `0` while alive, `1` after `SET_ENTITY_HEALTH(player,0,0,true,true)`, and `0` roughly 800 ms after `RESURRECT_PED(player)`. `IS_PLAYER_DEAD(GET_PLAYER_INDEX())` matched it in all three states.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`. Live evidence: 6GTA dev-console, 21.12.2026 second headless session; live-death-resurrect.tsv; observations-20261221-headless.md.
