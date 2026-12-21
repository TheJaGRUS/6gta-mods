# VI_PED_APPLY_OUTFIT

- Binding: named SHVI engine function, not an entry in the game's native handler table.
- Arguments: Core engine binding; invoked with a two-cell entity reference, outfit and boolean.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Evidence: the call site in `online-native` and the binding implementation in `6gta-shvi`.
