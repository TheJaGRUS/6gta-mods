# VI_SWITCH_PLAYER_CHARACTER_ASYNC

- Binding: named SHVI engine function, not an entry in the game's native handler table.
- Arguments: Core binding name used for feature detection; the mod calls the game script wrapper at native+0x29143 with five cells.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Evidence: the call site in `online-native` and the binding implementation in `6gta-shvi`.
