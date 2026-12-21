# Engine knowledge base

Target build: `1794606036`. EXE SHA-256: `E95020B2FA4A721DB3DF59FDECF75621730AC559D8835252F6C3B658D5A08993`.

Every native used by `online-native` needs an entry here before a new call is added. Record its exact argument cells, allowed callback, preconditions, observed result and verification evidence. Unknown or inferred behavior stays marked as such.

## Experiments

Build `6gta-dev-console.asi` only for a test profile and set `SIXGTA_DEV_CONSOLE=1`. The console listens on `127.0.0.1:17995` and executes requests on the mod's script fiber.

```text
http://127.0.0.1:17995/call?native=PLAYER_PED_ID
http://127.0.0.1:17995/call?native=GET_ENTITY_COORDS&player=1&args=true
```

`player=1` inserts `PLAYER_PED_ID()` before the listed arguments. Results include four raw cells and four decoded floats. Do not ship the console ASI in release manifests.

Set `SHVI_NATIVE_TRACE=1` to collect the native ring. New SEH faults dump recent calls; VODKA includes the last 16 trace lines in its crash report.

## Entries

- [Full native catalog](CATALOG.md)
- [PLAYER_PED_ID](PLAYER_PED_ID.md)
- [GET_ENTITY_COORDS](GET_ENTITY_COORDS.md)
- [SET_ENTITY_COORDS_NO_OFFSET](SET_ENTITY_COORDS_NO_OFFSET.md)
- [UI_DRAW_TEXT](UI_DRAW_TEXT.md)
- [Spawn recipe](recipes/spawn.md)
- [Native fault recipe](recipes/native-fault.md)
- [Live headless observations, 21.12.2026](observations-20261221-headless.md)
