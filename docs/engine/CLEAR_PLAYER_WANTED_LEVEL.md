# CLEAR_PLAYER_WANTED_LEVEL

- Engine hash: `0x5649000054EA5BCC`; native ID `0x6D738559B1B46693`; handler RVA `0x3E83400`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-medium`.
- Evidence: `evidence/handler-asm/CLEAR_PLAYER_WANTED_LEVEL.asm` and `handler-report.json` in `6gta-engine-re`.
