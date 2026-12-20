#pragma once

#include <shvi/natives_full.hpp>

namespace online {
inline std::uint32_t activeStoryOutfit(shvi_entity_ref ped, std::uint64_t model) {
    // player_story000_00 and player_story000_01 are the story player models.
    if (model != 0x6B13B6B43F959856ull && model != 0xFBF1DAE41545B75Dull) return 0;
    namespace game = shvi::nativedb;
    const auto* api = shvi::api();
    for (const char* native : {"PLAYER_PED_ID", "GET_PLAYER_INDEX", "VI_GET_PLAYER_CHARACTER_HASH", "_GET_PERSCHAR_OUTFIT"}) {
        if (!api->native_exists(shvi::sdk::EngineHash(native))) return 0;
    }
    const auto local = game::PLAYER::PLAYER_PED_ID();
    if (local.lo != ped.lo || local.hi != ped.hi) return 0;
    const auto character = game::PLAYER::VI_GET_PLAYER_CHARACTER_HASH(game::PLAYER::GET_PLAYER_INDEX());
    return character ? game::PERSCHAR::_GET_PERSCHAR_OUTFIT(static_cast<std::uint32_t>(character)) : 0;
}
}
