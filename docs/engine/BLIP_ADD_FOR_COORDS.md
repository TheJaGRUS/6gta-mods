# BLIP_ADD_FOR_COORDS

- Engine hash: `0x564900009795D4B2`; native ID `0x09692FFDAAB262AC`; handler RVA `0x44BBFE0`.
- Arguments: 3 argument cells confirmed by the targeted handler export.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `natives/` handler pseudocode and `handler-report.json` in `6gta-engine-re`.
