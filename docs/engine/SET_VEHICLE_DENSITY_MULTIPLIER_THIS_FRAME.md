# SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME

- Engine hash: `0x56490000F4187E51`; native ID `0x03D84ECC9F9C8B14`; handler RVA `0x4A92990`.
- Arguments: 1 argument cells in the catalog; script confirmation is unavailable in the current census, so handler review is still required.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `native-table.csv` in `6gta-engine-re`; handler pseudocode must be attached after review.
