# GET_ENTITY_MODEL

- Engine hash: `0x56490000DAFCB3EC`; native ID `0x6DEF2C9A2589560C`; handler RVA `0x3C0A460`.
- Arguments: 2 argument cells and 1 result cells, confirmed by 25 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: `GET_ENTITY_MODEL(PLAYER_PED_ID())` returned the 64-bit model hash `0xFBF1DAE41545B75D` for the active Jason ped on build 1794606036.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`. Live evidence: 6GTA dev-console, 21.12.2026 third headless session; observations-20261221-headless.md.
