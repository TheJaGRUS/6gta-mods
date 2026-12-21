# _APPLY_VEHICLE_PRESET_BY_HASH

- Binding: named SHVI engine function, not an entry in the game's native handler table.
- Arguments: Core binding alias; invoked with a two-cell vehicle reference and appearance preset.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Evidence: the call site in `online-native` and the binding implementation in `6gta-shvi`.
