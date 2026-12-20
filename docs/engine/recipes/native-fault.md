# Native fault capture

1. Set `SHVI_NATIVE_TRACE=1` before starting the game.
2. SHVI keeps the last 256 calls with sequence, hash/name, up to 32 arguments, result, OS thread, frame and mod script ID.
3. A new SEH fault dumps the recent ring once. Quarantined or refused calls do not repeatedly dump it.
4. VODKA's unhandled-exception reporter reads the last 16 trace lines from `shvi.log` without heap allocation and appends them to its own crash output.
5. `tests/native_trace_plugin.cpp` provides an isolated verification with `UI_DRAW_TEXT((void*)1, ...)`; `SHVI_TRACE_TEST_CRASH=1` additionally causes a real unhandled access violation on a test-only thread.
6. Remove the test ASI after the experiment. It is not part of the release.

Evidence: `shvi_tests` covers ring order and overflow; `larp-loader` tests cover the last-16 parser. Live `engine.log` contains the fault stack followed by the named `UI_DRAW_TEXT` trace and its arguments.
