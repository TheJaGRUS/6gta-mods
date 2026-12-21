# SET_TRANSITION_TIMECYCLE_MODIFIER

- Engine hash: `0x56490000BB2BA72A`; native ID `0x0B7E27F3006D85F6`; handler RVA `0x3C16820`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/handler-asm/SET_TRANSITION_TIMECYCLE_MODIFIER.asm` and `handler-report.json` in `6gta-engine-re`.
