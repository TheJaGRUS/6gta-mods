# _GET_PED_MAX_STAMINA

- Engine hash: `0x5649000035C12E9C`; native ID `0x49EC11AA34BD501D`; handler RVA `0x4BCD340`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `evidence/handler-asm/_GET_PED_MAX_STAMINA.asm` and `handler-report.json` in `6gta-engine-re`.
