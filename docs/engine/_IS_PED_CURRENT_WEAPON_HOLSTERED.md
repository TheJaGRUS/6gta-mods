# _IS_PED_CURRENT_WEAPON_HOLSTERED

- Engine hash: `0x564900008047BCEF`; native ID `0x272EFAD142263DCA`; handler RVA `0x4A89310`.
- Arguments: 2 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `evidence/handler-asm/_IS_PED_CURRENT_WEAPON_HOLSTERED.asm` and `handler-report.json` in `6gta-engine-re`.
