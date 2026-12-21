# GET_PED_IN_VEHICLE_SEAT

- Engine hash: `0x56490000388FDE9A`; native ID `0x8F49AC9944BF22DD`; handler RVA `0x4A85110`.
- Arguments: 3 argument cells and 2 result cells, confirmed by 1 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
