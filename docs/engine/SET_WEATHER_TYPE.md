# SET_WEATHER_TYPE

- Engine hash: `0x56490000A048D623`; native ID `0x01F6A4A5A6E8B0E5`; handler RVA `0x3E920D0`.
- Arguments: 7 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-high`.
- Evidence: `evidence/handler-asm/SET_WEATHER_TYPE.asm` and `handler-report.json` in `6gta-engine-re`.
