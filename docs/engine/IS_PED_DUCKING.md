# IS_PED_DUCKING

- Engine hash: `0x564900009199C77D`; native ID `0x4A3A181499F79EF6`; handler RVA `0x4BD0260`.
- Arguments: 2 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `inferred-medium`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
