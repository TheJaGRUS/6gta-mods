# GET_ENTITY_COORDS

- Engine hash: `0x564900001647F1CB`.
- Arguments: entity reference (two cells), `bool` (one cell); three cells total.
- Result: 16-byte `Vec3` in the result buffer; X, Y and Z occupy the first three floats.
- Context: script callback or permitted plugin tick.
- Preconditions: use a live entity reference. Coordinate conversion to the server origin is a separate mod operation.
- Verified behavior: `GET_ENTITY_COORDS(PLAYER_PED_ID(), true)` returned `[-662.399292, 315.745148, 2.95879626]`, matching the active avatar reported by the mod.
- Evidence: debug console and native trace on build `1794606036`.
