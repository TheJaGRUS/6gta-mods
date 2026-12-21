# _IS_PED_CURRENT_WEAPON_HOLSTERED

- Engine hash: `0x564900008047BCEF`; native ID `0x272EFAD142263DCA`; handler RVA `0x4A89310`.
- Arguments: 2 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `guide`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
