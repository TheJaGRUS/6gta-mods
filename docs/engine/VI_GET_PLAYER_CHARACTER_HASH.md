# VI_GET_PLAYER_CHARACTER_HASH

- Engine hash: `0x564900005BB263C6`; native ID `0x6BB683FC651CCE47`; handler RVA `0x4500A90`.
- Arguments: 1 argument cells and 1 result cells, confirmed by 10 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: with player index `0`, returned `0x072B3FF4` for the active Jason character. After the live script-function switch its value became `0xD058819F` (Lucia) on the first poll, 359 ms after the request, and PLAYER_PED_ID changed its high cell.
- Catalog confidence: `verified-descriptive`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
- Live evidence: 6GTA switch probe, 21.12.2026 live headless session; live-switch-lucia.json; observations-20261221-headless.md.
