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

The experiment was repeated in the third session. After `SET_GAME_PAUSED(true)` returned `0`, the host focused the VODKA process window and sent Escape twice with `WScript.Shell.AppActivate` + `SendKeys`. The first console readback timed out after 3 s and all later ones returned 503, so the fiber was not resumed by that input path either. Do not call `SET_GAME_PAUSED(true)` from the console fiber you intend to use for unpause or readback.

A separate test-only `6gta-pause-probe.asi` (SHA-256 `21DF1524E8D9191882851D2FEE1D1D395E9B6D537ECA0C8D1F27427C1730878B`) was built to move the calls from the script fiber into an ABI 1.1 `tick_register` callback. The callback ran in the connected game: its tick counter reached `925`. When armed, it read `GET_GAME_TIMER=45963`, then `SET_GAME_PAUSED(1)` returned `0` at tick `925`. The tick counter never advanced again: `timerAfterPause`, `timerBeforeResume` and `timerAfterResume` all stayed zero because the callback did not run, so the planned three-second `SET_GAME_PAUSED(0)` was never issued. Direct `PostMessage(WM_KEYDOWN/WM_KEYUP, VK_ESCAPE)` to the hidden `sgaWindowClass` game window (HWND obtained by enumerating the VODKA process), and `keybd_event` Escape after `SetForegroundWindow`, also failed to advance the tick. Conclusion: SHVI tick callbacks stop together with the game tick; a pause recipe needs a controller outside the paused game (for example a second process driving a rendered client's normal UI), not another SHVI fiber or tick callback.

The external-input route was also tried on a **rendered** VODKA window (title `Americas | VODKA …`, process connected through the engine player teleport). `GET_GAME_TIMER` read `0x190DF` and then `0x195A5`; `SET_GAME_PAUSED(true)` returned `0`; a following `GET_GAME_TIMER` on the dev-console fiber timed out and later calls returned HTTP 503. `WScript.Shell.AppActivate` by PID/title returned `False`. After restoring the window's visibility with `ShowWindow`, injecting an Alt key and calling `SetForegroundWindow`, `GetForegroundWindow()` returned the game HWND (`52232608`) and `SendKeys('{ESC}')` was sent twice while it remained foreground. The console still returned 503 and the pending timer request never completed; the render window continued updating its fps title. Thus synthetic Escape through this path did not clear the native pause either. A positive pause/unpause recipe is still not verified; the practical warning is not to call `SET_GAME_PAUSED(true)` from SHVI unless a separate proven resume mechanism for that native state exists.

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

### Wallet and bank — confirmed on the source-built SHVI host

The runtime owner core above did not register `VI_CASH`. The source-built public SHVI core (`1BA3B668…`) logs `gta6: Z-ROX money sites: all 8 bound (VI_ITEM_COUNT, VI_CASH, VI_GIVE_ITEM, VI_SET_BANK, VI_WALLET_LIMIT)`. A live headless session on that core with the original shim ASI returned:

| Call | Observed result |
|---|---|
| `VI_CASH(0)` | `0x4E20` = `20000` cash on hand |
| `VI_CASH(1)` | `0x1E8480` = `2,000,000` bank balance |
| `VI_ITEM_COUNT(0x7C407083)` | `0x4E20` = `20000` units of `CURRENCY_CASH` |
| `VI_WALLET_LIMIT(0xFFFFFFFFFFFFFFFF)` | `0` = normal `$20,000` limit; the HTTP argument parser does not accept `-1`, so the same `int32` bit pattern was passed as `uint64` |
| `VI_SET_BANK(2000100, true)` | returned `0x1E84E4` = `2000100`; following `VI_CASH(1)` also returned `2000100` |
| `VI_SET_BANK(2000000, true)` | returned `0x1E8480`; following `VI_CASH(1)` returned `0x1E8480`, restoring the original bank balance |
| `VI_WALLET_LIMIT(1)` then readback with the all-ones argument | setter and readback both returned `1` |
| `VI_WALLET_LIMIT(0)` then readback with the all-ones argument | setter and readback both returned `0`; final cash was still `0x4E20` and bank `0x1E8480` |

Verified recipe on the source-built host: bank read/write uses `VI_CASH(1)` and `VI_SET_BANK(dollars, true)`; the live balance round-tripped from `2000000` to `2000100` and back. The wallet-limit toggle round-tripped `0 → 1 → 0` and was restored. `VI_GIVE_ITEM` was bound but was not called because adding wallet cash is not reversible with the bound calls; it remains unverified. The shared runtime owner core was restored after this experiment.

Raw evidence: `.work/6gta/live-money-public-core-baseline.tsv`, `.work/6gta/live-money-public-core-setbank.tsv`, `.work/6gta/live-money-wallet-limit.tsv`.

## Special abilities, both ability slots — confirmed in a third headless session

The active character was read with `VI_GET_PLAYER_CHARACTER_HASH(GET_PLAYER_INDEX())` as `0x072B3FF4`; `PLAYER_PED_ID()` returned the two-cell reference `0x1296A013B20E52A3, 0x200036B28FC8A`, and `GET_ENTITY_MODEL` returned `0xFBF1DAE41545B75D`.

| Slot | Baseline |
|---|---|
| type `0` | `IS_SPECIAL_ABILITY_ENABLED=1`, `IS_SPECIAL_ABILITY_ACTIVE=0`, `VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT=20.0` |
| type `1` | `IS_SPECIAL_ABILITY_ENABLED=1`, `IS_SPECIAL_ABILITY_ACTIVE=0`, `VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT=0.0` |

Verified positive transitions, with every native call returning status `0`:

1. `_SPECIAL_ABILITY_SET_ACTIVATE(player, 1)` → after 500 ms `IS_SPECIAL_ABILITY_ACTIVE(player,1)=1`; type `0` remained inactive. The effect was reproduced a second time after deactivation.
2. `_SPECIAL_ABILITY_SET_DISABLED(player, 1, true)` → after 400 ms `IS_SPECIAL_ABILITY_ACTIVE(player,1)=0`. `IS_SPECIAL_ABILITY_ENABLED(player,1)` still returned `1`, so the enabled getter did not mirror the active state.
3. `_SPECIAL_ABILITY_SET_DISABLED(player, 1, false)` after re-activation left active `0`; it did not by itself reactivate the ability.
4. On type `0`, `VI_RESET_PLAYER_SPECIAL_ABILITY(player,0)` changed `VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT` from `20.0` to `10.0`. Calling `VI_FILL_PLAYER_SPECIAL_ABILITY_PART(player,0,0)` before the reset left `20.0`, and after the reset left `10.0`. `VI_RESET_PLAYER_SPECIAL_ABILITY(player,1)` left the type-1 amount at `0.0`.

Negative controls on type `0`: `_SPECIAL_ABILITY_SET_ACTIVATE(player,0)` returned success but active stayed `0`; `IS_SPECIAL_ABILITY_ENABLED(player,0)` stayed `1`; `VI_CHARGE_SPECIAL_ABILITY(player,0,1.0,false,false)` left amount at `20.0`. The earlier same calls on type `1` with amount `0.0` also did not raise its amount, although activation succeeded.

Recipe conclusion for this build: activate the working player ability slot with `_SPECIAL_ABILITY_SET_ACTIVATE(player,1)`, read state with `IS_SPECIAL_ABILITY_ACTIVE(player,1)`, and deactivate with `_SPECIAL_ABILITY_SET_DISABLED(player,1,true)`. Do not use `IS_SPECIAL_ABILITY_ENABLED` as proof of the current on/off state, and do not treat the type-0 amount as a generic 0..1 charge gauge. Whether type `1` is the current character's ability or a global second slot was not established.

Raw request/response evidence: `.work/6gta/live-abilities-types-baseline.tsv`, `live-ability-type1-activate-charge.tsv`, `live-ability-type1-disable-toggle.tsv`, `live-ability-fill-reset.tsv`, `live-ability-fill-after-reset.tsv`.

## Character identity baseline

In the third session `VI_GET_PLAYER_CHARACTER_HASH(0)` returned `0x072B3FF4`; `VI_GET_SECONDARY_PLAYER_PED()` returned the second two-cell entity reference `0x1296A013B20E52A3, 0x200066B28FC8B` while the active `PLAYER_PED_ID()` was `0x1296A013B20E52A3, 0x200036B28FC8A`. `IS_PLAYER_SWITCH_IN_PROGRESS()` was `0`. No protagonist switch was issued or confirmed in this session.

## Protagonist switch Jason → Lucia — confirmed

A test-only `6gta-switch-probe.asi` (SHA-256 `FE5394C0DF1F6D3344638F54D433B90A41FF06558569C5AAB686C50C901C3162`) used the SHVI script-fiber API with the same native-script call as the existing `AvatarSwitch`:

```
args = [0xD058819F, 0, 0, 1, 0]             // target Lucia
script_function_call(0x48391B87, 0x29143, args, 5, &task, 1)
```

Observed in a live headless session:

| Point | `script_function_call` | task handle | `script_task_is_completed` | `IS_PLAYER_SWITCH_IN_PROGRESS` | `VI_GET_PLAYER_CHARACTER_HASH(0)` | `PLAYER_PED_ID()` |
|---|---|---|---|---|---|---|
| Before | — | — | — | — | `0x072B3FF4` | `EE3AC33726B3C2A3:200036B28FF0D` |
| First poll, 359 ms after request | `0` | `39459855424` | return `0`, done `1` | `0` | `0xD058819F` | `EE3AC33726B3C2A3:200066B28FF0E` |

The low cell stayed the same while the high cell changed; the game returned its new `PLAYER_PED_ID()` and the protagonist hash became Lucia. One poll with `script_wait(250)` was enough. This confirms the switch request, task completion and resulting character/ped change. It does not confirm returning the new ped to a previous coordinates area or synchronizing the new appearance to remote players; those are separate steps in the full `AvatarSwitch::update` path.

Raw evidence: `.work/6gta/live-switch-lucia.json`, `.work/6gta/live-switch-lucia.log`.
