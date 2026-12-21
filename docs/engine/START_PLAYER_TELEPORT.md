# START_PLAYER_TELEPORT

- Engine hash: `0x56490000C552E06C`; native ID `0xA12259A42077DD3A`; handler RVA `0x4509330`.
- Arguments: ten cells and no result cells, confirmed by three game-script call sites. The targeted decompiler omits the final boolean when displaying the callee signature; the bytecode count is authoritative here.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- No-op conditions: non-finite coordinates, an unavailable local-player object, or a rejected player validation return before teleport work starts.
- Observed behavior: three calls exist in the game's own `0206057F` program near offsets `0xB698`; no isolated online-mod result is recorded.
- Evidence: `native-call-index.tsv`, `natives/START_PLAYER_TELEPORT.c` and `natives/impl/START_PLAYER_TELEPORT_IMPL.c` in `6gta-engine-re`.
