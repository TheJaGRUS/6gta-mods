# SET_ENTITY_HEALTH

- Engine hash: `0x56490000FBCD1831`; native ID `0x742054EA53D89812`; handler RVA `0x3C13BE0`.
- Arguments: 7 argument cells and 0 result cells, confirmed by 4 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: `SET_ENTITY_HEALTH(player,0,0,true,true)` returned status `0`; immediately `GET_ENTITY_HEALTH(player)=0`, `IS_ENTITY_DEAD(player)=1`, `IS_PLAYER_DEAD(index)=1`. `RESURRECT_PED(player)` then restored health to `180` and dead to `0`. The health-zero path is the confirmed kill sequence; effect of other argument combinations is not separately proven.
- Catalog confidence: `verified-medium`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live evidence: 6GTA dev-console, 21.12.2026 second headless session; live-death-resurrect.tsv; observations-20261221-headless.md.
