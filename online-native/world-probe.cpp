#include <cstdio>
#include <windows.h>
#include <shvi/natives_full.hpp>

namespace {
namespace game = shvi::nativedb;

bool onlineDiagnostic() {
    wchar_t enabled[2]{};
    return GetEnvironmentVariableW(L"SIXGTA_ONLINE_DIAGNOSTIC", enabled, 2) == 1 && enabled[0] == L'1';
}

void checkWorld(void*) {
    const auto* api = shvi::api();
    const auto required = {
        "PLAYER_PED_ID", "DOES_ENTITY_EXIST", "GET_ENTITY_MODEL", "VI_PED_EQUIP_METAPED_ITEM",
    };
    for (const char* name : required) {
        if (!api->native_exists(shvi_engine_hash(name))) {
            char message[160]{};
            std::snprintf(message, sizeof(message), "6GTA online world probe: unavailable native %s", name);
            api->log(message);
            return;
        }
    }

    api->log("6GTA online world probe: waiting for the local player");
    for (;;) {
        if (api->is_blocked()) {
            api->log("6GTA online world probe: game host blocked script calls");
            return;
        }
        const auto player = game::PLAYER::PLAYER_PED_ID();
        if ((player.lo || player.hi) && game::ENTITY::DOES_ENTITY_EXIST(player)) {
            const auto model = game::ENTITY::GET_ENTITY_MODEL(player);
            if (model) {
                char message[128]{};
                std::snprintf(message, sizeof(message),
                    "6GTA online world probe: live player model %08X on build %u", model, api->game_build());
                api->log(message);
                return;
            }
        }
        api->script_wait(250);
    }
}
}

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* api) {
    if (!onlineDiagnostic()) return SHVI_E_BLOCKED;
    if (!shvi_api_compatible(api) || !SHVI_API_HAS(api, native_exists) || !api->native_exists) {
        return SHVI_E_ABI_MISMATCH;
    }
    shvi::api() = api;
    return api->script_register(SHVI_THIS_MODULE, checkWorld, nullptr);
}
