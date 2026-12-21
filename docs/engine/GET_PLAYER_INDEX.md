# GET_PLAYER_INDEX

- Engine hash: `0x56490000309BBDC1`; native ID `0x26A8372BB81C7A4F`; handler RVA `0x4501320`.
- Arguments: 0 argument cells and 1 result cells, confirmed by 63 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: live dev-console on headless build 1794606036 returned player index `0` (raw cell `0x0`). The same index identified the local player in IS_PLAYER_DEAD and VI_GET_PLAYER_CHARACTER_HASH calls.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`. Live evidence: 6GTA dev-console, 21.12.2026 headless session; observations-20261221-headless.md.
