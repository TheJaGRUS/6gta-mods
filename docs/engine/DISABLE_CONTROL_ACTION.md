# DISABLE_CONTROL_ACTION

- Engine hash: `0x564900003800C0DC`; native ID `0xF863094301664992`; handler RVA `0x4BC94F0`.
- Arguments: 3 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `verified-high`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
