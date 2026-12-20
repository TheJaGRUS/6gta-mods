# Initial online spawn

Build: `1794606036`.

1. Wait for a live avatar, gameplay camera and local bridge spawn.
2. Enter an owner-tick scope on the current script iteration. SHVI may resume a fiber on another OS thread after `script_wait`, so a thread-local scope is renewed for every iteration.
3. Request collision and optionally start the sphere load scene/focus for a remote target.
4. After the scene is ready, move the avatar with `SET_ENTITY_COORDS_NO_OFFSET` using the verified eight-cell ABI and set heading.
5. Recheck the entity and position every iteration; do not report success merely because the native returned.
6. For grounded spawns, sample the surface and verify the unfrozen resting position before sending `spawned`.
7. Unfreeze, clear load scene/focus and confirm stability.
8. The bridge sends `worldReady`; only then is the client connected.

Observed failure mechanisms:

- `owner_tick=-1` prevented any move (`moved=0`).
- A function-wide thread-local scope disappeared after thread migration.
- Pointer-packed `Vec3` caused `SET_ENTITY_COORDS_NO_OFFSET` access violations.

Evidence: 10/10 separate headless processes reached `connected`, with isolated logs in `spawn-acceptance`. Ten rendered-client entries remain a separate acceptance requirement.
