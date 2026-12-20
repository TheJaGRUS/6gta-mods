# PLAYER_PED_ID

- Engine hash: `0x56490000FA92E226`.
- Arguments: none.
- Result: 16-byte entity reference in the first two cells.
- Context: script callback or permitted plugin tick.
- Preconditions: the gameplay player must exist; a zero or stale reference must not be dereferenced.
- Verified behavior: the debug console returned the same reference subsequently accepted by `GET_ENTITY_COORDS` and `DOES_ENTITY_EXIST`.
- Evidence: live headless session, `native-trace` entries and `dev-console` acceptance on build `1794606036`.
