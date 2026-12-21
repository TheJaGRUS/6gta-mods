# GET_ENTITY_ATTACHED_TO

- Engine hash: `0x56490000FE1589F9`; native ID `0x75A99B7EA928EC77`; handler RVA `0x3C09A90`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/handler-asm/GET_ENTITY_ATTACHED_TO.asm` and `handler-report.json` in `6gta-engine-re`.
