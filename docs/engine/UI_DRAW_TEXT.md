# UI_DRAW_TEXT

- Engine hash: `0x564900004635A4E5`.
- Arguments: UTF-8 pointer, normalized X, normalized Y, scale, font index, RGBA and alignment.
- Context: script callback; the overlay consumes the copied text on the presentation thread.
- Preconditions: text pointer is readable and font/alignment values are supported. The caller must not pass native calls from a present callback.
- Verified behavior: ordinary mod labels render through this call.
- Fault evidence: `UI_DRAW_TEXT((void*)1, 0, 0, 0, 0, 0, 0)` raised an SEH access violation, which SHVI quarantined. The trace recorded the name, all seven arguments, result, thread `24376`, frame `30` and script `2`; VODKA included the trace in its crash report.
- Source: core overlay binding and `native_trace_plugin.cpp` in `6gta-shvi`.
