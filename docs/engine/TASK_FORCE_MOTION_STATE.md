# TASK_FORCE_MOTION_STATE

- Engine hash: `0x56490000CAD2EF77`; native ID `0x0010E854B0FA91E5`; handler RVA `0x44C5950`.
- Arguments: 4 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
