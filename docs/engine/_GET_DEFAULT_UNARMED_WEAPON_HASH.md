# _GET_DEFAULT_UNARMED_WEAPON_HASH

- Engine hash: `0x5649000034F41270`; native ID `0x12D191DEF700EF66`; handler RVA `0x4A82C80`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `evidence/handler-asm/_GET_DEFAULT_UNARMED_WEAPON_HASH.asm` and `handler-report.json` in `6gta-engine-re`.
