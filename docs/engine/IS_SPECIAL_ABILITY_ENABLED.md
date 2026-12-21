# IS_SPECIAL_ABILITY_ENABLED

- Engine hash: `0x56490000C01238CC`; native ID `0xA062B76B21937A68`; handler RVA `0x4503960`.
- Arguments: 3 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/handler-asm/IS_SPECIAL_ABILITY_ENABLED.asm` and `handler-report.json` in `6gta-engine-re`.
