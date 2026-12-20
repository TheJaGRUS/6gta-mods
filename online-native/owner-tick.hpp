// Compatibility shim for the script_owner_tick ABI member.
//
// The shvi_core the online runtime ships identifies as ABI 1.10 with a
// script_owner_tick entry that the public SDK snapshots no longer carry (the
// ABI tail moved on). Its contract — SHVI_OK when the caller runs inside the
// module's own script tick — is emulated exactly with a thread-local flag the
// script fiber sets for the duration of each of its iterations. Resource
// callbacks dispatched on other threads see the flag cleared, matching the
// original behaviour (native calls from them would be rejected by the core).

#pragma once

#include <shvi/shvi.h>

namespace online {

inline thread_local bool owner_tick_active = false;

struct OwnerTickScope {
    OwnerTickScope() : previous(owner_tick_active) { owner_tick_active = true; }
    ~OwnerTickScope() { owner_tick_active = previous; }

private:
    bool previous;
};

inline int owner_tick() {
    return owner_tick_active ? SHVI_OK : SHVI_E_INVALID_ARG;
}


// Synchronous stand-ins for the async native task entries (ABI tail beyond
// the public snapshots): run the native at once on the script fiber and
// report the task completed on the next poll. The callers only schedule a
// task and poll for completion, so the observable behaviour matches.
inline int native_task(const shvi_api* api, uint64_t hash, uint64_t first,
                       const uint64_t* args, int count, uint64_t* handle) {
    api->native_init(hash);
    api->native_push64(first);
    for (int i = 0; i < count; ++i) api->native_push64(args[i]);
    api->native_call();
    *handle = 1;
    return SHVI_OK;
}

inline int task_completed(const shvi_api*, uint64_t, int* done) {
    *done = 1;
    return SHVI_OK;
}

} // namespace online
