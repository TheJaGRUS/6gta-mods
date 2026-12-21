# FREEZE_ENTITY_POSITION

- Engine hash: `0x5649000065C16D57`; native ID `0x294E68AB82610485`; handler RVA `0x3C08A00`.
- Arguments: three cells: a two-cell entity reference and a boolean; no result cells. Confirmed by eight game-script call sites and the handler.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- No-op conditions: a null entity reference, an unresolved entity, or a missing entity extension returns without changing the frozen state. Additional type-specific guards return for unsupported entity classes and ped states.
- Observed behavior: the online mod uses the call while placing remote entities; no isolated rendered-client experiment is recorded.
- Evidence: `signature-report.json`, `native-call-index.tsv`, `natives/FREEZE_ENTITY_POSITION.c` and `natives/impl/FREEZE_ENTITY_POSITION_IMPL.c` in `6gta-engine-re`.
