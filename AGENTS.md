# Working on 6GTA mods

- `online-native` is the canonical ASI source; do not edit launcher copies as an independent implementation.
- Use `online-native/build-profile.hpp` for build-specific constants. Refuse unknown game builds instead of trying unverified offsets.
- Before adding a native call, read `docs/engine/README.md` and the native's entry. If it is missing, first verify the signature and callback with the debug console or the SHVI/Ghidra evidence, then add the entry.
- Do not call natives from present/resource callbacks unless the entry explicitly allows that context.
- `6gta-dev-console.asi`, `native-trace-test.asi` and ABI probe plugins are test-only and must not enter release manifests.
- Run the matching `online-native/tests/*.test.cpp` and a live script-fiber check for consequential native changes. A build alone is not gameplay verification.
