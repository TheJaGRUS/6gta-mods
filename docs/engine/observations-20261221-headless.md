# Live engine observations — 2026-12-21, headless VODKA

- Game build: `1794606036` (`game_scarlett_master.exe`, SHA-256 `E95020B2FA4A721DB3DF59FDECF75621730AC559D8835252F6C3B658D5A08993`).
- Runtime: headless online entry through the owned test account; server confirmed `local player ready for the online session` and `connected`.
- Tooling: test-only `6gta-dev-console.asi` built from `online-native/dev-console.cpp`; `GET_ENTITY_COORDS(PLAYER_PED_ID(), true)` returned `[-2692.1499, -4732.25, 2.97918868]`, matching the live headless player.
- `SHVI_NATIVE_TRACE=1` was enabled for the session. No fault was produced, so no crash trace dump is claimed from this run.

## Baseline

| Call | Observed value |
|---|---|
| `GET_PLAYER_INDEX()` | `0` |
| `IS_PLAYER_DEAD(0)` | `0` |
| `IS_ENTITY_DEAD(PLAYER_PED_ID())` | `0` |
| `GET_ENTITY_HEALTH(PLAYER_PED_ID())` | `180` (`0xB4`) |
| `IS_SPECIAL_ABILITY_ENABLED(PLAYER_PED_ID(), 0)` | `1` |
| `IS_SPECIAL_ABILITY_ACTIVE(PLAYER_PED_ID(), 0)` | `0` |
| `VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(PLAYER_PED_ID(), 0)` | `20.0` (`0x41A00000`) |

## Ability calls that returned success without the expected state change

All calls were made on the mod's script fiber through the dev console and returned status cell `0`.

| Call | Result |
|---|---|
| `_SPECIAL_ABILITY_SET_ACTIVATE(PLAYER_PED_ID(), 0)` | `IS_SPECIAL_ABILITY_ACTIVE` stayed `0`; `VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT` stayed `20.0` across three polls over about one second. |
| `_SPECIAL_ABILITY_SET_DISABLED(PLAYER_PED_ID(), 0, true)` | `IS_SPECIAL_ABILITY_ENABLED` stayed `1` after 500 ms; amount stayed `20.0`. |
| `_SPECIAL_ABILITY_SET_DISABLED(PLAYER_PED_ID(), 0, false)` | `IS_SPECIAL_ABILITY_ENABLED` stayed `1`. |
| `VI_CHARGE_SPECIAL_ABILITY(PLAYER_PED_ID(), 0, 1.0, false, false)` | After 700 ms amount stayed `20.0`; active stayed `0`. |

Conclusion for these entry points: returning `SHVI_OK` from native_call is not evidence that the ability state changed. The recipe for positive ability activation is not verified by this experiment.

## Pause

`SET_GAME_PAUSED(true)` returned `0`. The immediately following console requests received HTTP 503 (`native call timed out`): the same mod script fiber stopped servicing the console, so `SET_GAME_PAUSED(false)` could not be issued from that fiber and no timer/state readback was obtained. A pause recipe therefore needs an independent thread/controller for unpausing and a separate measured run; this experiment only establishes the self-pause hazard.

Raw request/response logs from this run were kept outside the repository in `.work/6gta/live-baseline.tsv`, `live-ability-activate.tsv`, `live-ability-disable-charge.tsv`, and `live-pause.tsv`.

## Death and resurrection — confirmed in a second headless session

All calls below used the current `PLAYER_PED_ID()` and returned native_call status `0`.

| Step | Observation |
|---|---|
| Before | `IS_ENTITY_DEAD(player)=0`, `IS_PLAYER_DEAD(GET_PLAYER_INDEX())=0`, `GET_ENTITY_HEALTH(player)=180` (`0xB4`). |
| `SET_ENTITY_HEALTH(player, 0, 0, true, true)` | `IS_ENTITY_DEAD(player)=1`, `IS_PLAYER_DEAD(0)=1`, `GET_ENTITY_HEALTH(player)=0`. |
| `RESURRECT_PED(player)` | After about 800 ms: `IS_ENTITY_DEAD(player)=0`, health `180` (`0xB4`), and `GET_ENTITY_COORDS(player,true)` returned `[-2692.33643, -4732.32324, 3.00577426]`. |

The entity reference passed to `RESURRECT_PED` was resolved again through `PLAYER_PED_ID()` by the console, so this verifies successful resurrection with the current player ped; it does not answer whether the handle is replaced without such a lookup. The later console readback was unavailable only because the fixed 240-second session ended normally.

Raw request/response evidence: `.work/6gta/live-death-resurrect.tsv`.

## Money bindings — partial live evidence

- `SET_PED_MONEY(player, 100)` returned status `0`; `GET_PED_MONEY(player)` subsequently returned `100` (`0x64`). This confirms the ped loot/carried-cash field only, not the account wallet.
- `VI_CASH`, `VI_ITEM_COUNT` and the other SHVI wallet bindings answered `{"ok":false,"error":"native is not registered"}` in this runtime. Therefore this experiment does not verify the in-game wallet/bank recipe.

Raw request/response evidence: `.work/6gta/live-money-baseline.tsv`.
