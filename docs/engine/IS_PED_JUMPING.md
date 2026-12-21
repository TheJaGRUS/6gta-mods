# IS_PED_JUMPING

- Engine hash: `0x5649000007E5BC0E`; native ID `0xFF5F4068312543A6`; handler RVA `0x4BD0EA0`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/handler-asm/IS_PED_JUMPING.asm` and `handler-report.json` in `6gta-engine-re`.
