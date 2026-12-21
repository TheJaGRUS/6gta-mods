# IS_PED_RUNNING

- Engine hash: `0x56490000E9A5578F`; native ID `0xE890D75D3AD79003`; handler RVA `0x44C1430`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/handler-asm/IS_PED_RUNNING.asm` and `handler-report.json` in `6gta-engine-re`.
