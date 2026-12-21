# SET_ENTITY_VISIBLE

- Engine hash: `0x56490000D043E8E1`; native ID `0x37B27ED0E86B4B03`; handler RVA `0x3C14F80`.
- Arguments: 3 argument cells and 0 result cells, confirmed by 4 game-script call sites.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: called by the current online mod; no isolated live-result experiment is recorded in this entry yet.
- Catalog confidence: `corroborated`.
- Evidence: `signature-report.json` and `native-call-index.tsv` in `6gta-engine-re`.
