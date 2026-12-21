# IS_SPECIAL_ABILITY_ENABLED

- Engine hash: `0x56490000C01238CC`; native ID `0xA062B76B21937A68`; handler RVA `0x4503960`.
- Arguments: 3 argument cells confirmed by x64 reads of the argument buffer.
- Context: the mod's own script tick only. Present and resource callbacks are forbidden.
- Preconditions: a live script fiber and the native-specific entity, player, UI or streaming state. Record concrete no-op conditions here before adding another call path.
- Observed behavior: on Jason (`0x072B3FF4`) with ability type `0` and type `1`, `IS_SPECIAL_ABILITY_ENABLED(player,type)` returned `1` while both were inactive. After `_SPECIAL_ABILITY_SET_ACTIVATE(player,1)` made type 1 active and `_SPECIAL_ABILITY_SET_DISABLED(player,1,true)` made it inactive, the enabled getter still returned `1`. It is therefore not a reliable indicator of the current active on/off state on this build.
- Catalog confidence: `corroborated`.
- Evidence: `evidence/handler-asm/IS_SPECIAL_ABILITY_ENABLED.asm` and `handler-report.json` in `6gta-engine-re`.
- Live evidence: 6GTA dev-console, 21.12.2026 third headless session; live-abilities-types-baseline.tsv, live-ability-type1-activate-charge.tsv, live-ability-type1-disable-toggle.tsv; observations-20261221-headless.md.
