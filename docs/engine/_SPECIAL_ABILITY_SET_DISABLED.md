# _SPECIAL_ABILITY_SET_DISABLED

- Engine hash: `0x56490000173B2A34`; native ID `0x10FE878A519C8447`; handler RVA `0x4509250`.
- Arguments: four cells: a two-cell player entity reference, ability index and boolean; no result cells. Confirmed by one game-script call site and the handler.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- No-op conditions: the player-system object is unavailable or its ability slot for the requested index is null; the handler then returns without invoking the ability setter. A null entity reference resolves to a null player object and reaches the same guard.
- Observed behavior: the game script supplies the argument count; a live rendered-client ability transition still needs a separate check.
- Evidence: `signature-report.json`, `native-call-index.tsv`, `natives/_SPECIAL_ABILITY_SET_DISABLED.c` and `natives/impl/SPECIAL_ABILITY_SET_DISABLED_IMPL.c` in `6gta-engine-re`.
