# _SET_DISABLE_PLAYER_WANTED_LEVEL

- Engine hash: `0x56490000B3F3EF4A`; native ID `0xC6E004E4798B2EC7`; handler RVA `0x3E91860`.
- Arguments: 3 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
