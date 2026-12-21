# _SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME

- Engine hash: `0x56490000DCA25782`; native ID `0x1DF591DA54F2AAC0`; handler RVA `0x4BDBD40`.
- Arguments: 1 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
