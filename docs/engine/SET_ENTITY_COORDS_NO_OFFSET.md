# SET_ENTITY_COORDS_NO_OFFSET

- Engine hash: `0x564900004C83DE8D`; native ID `0x53E25C7ADC65CCAE`; handler RVA `0x3C136D0`.
- Arguments: eight cells: entity reference (two), `Vec3` (two), three booleans, final float.
- ABI requirement: `Vec3` is passed by value as two 64-bit words. Passing a pointer to a local `Vec3` produces seven cells and led to access violations.
- Context: own script tick; `owner_tick` must be valid on the current resumed thread.
- Preconditions: live entity, requested collision loaded, finite target and no conflicting pending entity update. Freeze/unfreeze and stream-focus cleanup belong to the same script iteration.
- Verified behavior: corrected packing and per-iteration `OwnerTickScope` completed repeated headless spawns without `spawn incomplete` or native fault.
- No-op conditions from the handler: non-finite/out-of-range X or Y, a null entity reference, an unresolved entity, or an entity type other than ped, vehicle and object returns without moving it. Some attachment cleanup paths also return early when the attached-parent chain is absent.
- Evidence: `native-abi.test.cpp`, `owner-tick.test.cpp`, 10/10 headless runs and commit `86f3c1f`; Ghidra `natives/SET_ENTITY_COORDS_NO_OFFSET.c`, `natives/impl/SET_ENTITY_COORDS_NO_OFFSET_IMPL.c` and `natives/impl/SET_ENTITY_COORDS_NO_OFFSET_CORE.c` in `6gta-engine-re`.
- Rendered acceptance remains open: VODKA intermittently exits before the spawn path, so a 10/10 rendered run has not been achieved.
