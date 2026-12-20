# Working on 6GTA mods

- `online-native` is the canonical ASI source; do not edit launcher copies as an independent implementation.
- Use `online-native/build-profile.hpp` for build-specific constants. Refuse unknown game builds instead of trying unverified offsets.
- Before adding a native call, read `docs/engine/README.md` and the native's entry. If it is missing, first verify the signature and callback with the debug console or the SHVI/Ghidra evidence, then add the entry.
- Do not call natives from present/resource callbacks unless the entry explicitly allows that context.
- `6gta-dev-console.asi`, `native-trace-test.asi` and ABI probe plugins are test-only and must not enter release manifests.
- Run the matching `online-native/tests/*.test.cpp` and a live script-fiber check for consequential native changes. A build alone is not gameplay verification.
- Tests: `npm test` or `powershell -NoProfile -ExecutionPolicy Bypass -File tools\test-online-native.ps1` on Windows with MSVC Build Tools. CI runs the same command on `windows-latest` for push to `main` and pull requests. The runner compiles into a temporary directory; never commit `.obj`, `.exe` or test binaries.
- `shvi-sdk/restored/include/shvi/` is restored ABI, not game data. Do not commit game binaries, DLL/ASI/EXE, dumps, keys, `.env` or logs.
- Full ASI build requires the ScriptHook VI SDK and the `character-presets.json`, `npc-taxonomy.json`, `world-settings.json` catalogs from the site environment. Use `6gta-launcher/tools/build-online-native.ps1` or an agreed build script; a draft build is not a release.
- Keep `docs/CURRENT.md` current: version, commit, active task, changed files, blockers and next action.
- Do not force-push `main`, do not overwrite other agents' uncommitted changes, and do not change network, game sessions or release files on srv910 without an explicit reason and a check of consequences.
- Branch protection for private repositories is unavailable on the current free GitHub plan; until the owner upgrades or changes visibility, use the CI result and the PR/commit review as the review gate.