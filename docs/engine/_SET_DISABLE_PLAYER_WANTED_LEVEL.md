# _SET_DISABLE_PLAYER_WANTED_LEVEL

- Engine hash: `0x56490000B3F3EF4A`; native ID `0xC6E004E4798B2EC7`; handler RVA `0x3E91860`.
- Arguments: 3 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `evidence/handler-asm/_SET_DISABLE_PLAYER_WANTED_LEVEL.asm` and `handler-report.json` in `6gta-engine-re`.
