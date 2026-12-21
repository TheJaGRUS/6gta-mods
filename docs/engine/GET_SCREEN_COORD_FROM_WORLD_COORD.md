# GET_SCREEN_COORD_FROM_WORLD_COORD

- Engine hash: `0x564900001F950E4B`; native ID `0x3374F13934AF2850`; handler RVA `0x3C0C570`.
- Arguments: 4 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
