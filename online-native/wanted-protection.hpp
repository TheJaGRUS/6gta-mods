#pragma once

#include <optional>
#include <shvi/natives_full.hpp>
#include "owner-tick.hpp"

namespace online {
class WantedProtection {
public:
    explicit WantedProtection(bool admin) {
        if (!admin) return;
        const auto has = [](const char* name) { return shvi::api()->native_exists(shvi::sdk::EngineHash(name)) != 0; };
        canDisable = has("_SET_DISABLE_PLAYER_WANTED_LEVEL");
        canCap = has("GET_MAX_WANTED_LEVEL") && has("SET_MAX_WANTED_LEVEL");
        available = (canDisable || canCap) && has("GET_PLAYER_WANTED_LEVEL") && has("CLEAR_PLAYER_WANTED_LEVEL");
    }

    bool supported() const { return available; }

    bool update(bool enabled, shvi_entity_ref active) {
        namespace game = shvi::nativedb;
        if (!available || (!enabled && !previousCap && !hasEntity(protectedPed))) return true;
        if (online::owner_tick() != SHVI_OK) return false;

        if (enabled && canCap) {
            const auto cap = game::PLAYER::GET_MAX_WANTED_LEVEL();
            if (!previousCap) previousCap = cap;
            if (cap != 0) game::PLAYER::SET_MAX_WANTED_LEVEL(0);
        }

        const bool changed = protectedPed.lo != active.lo || protectedPed.hi != active.hi;
        if (hasEntity(protectedPed) && (!enabled || changed)) {
            if (canDisable && game::ENTITY::DOES_ENTITY_EXIST(protectedPed)) {
                game::PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(protectedPed, false);
            }
            protectedPed = {};
        }
        if (enabled && hasEntity(active)) {
            if (canDisable) game::PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(active, true);
            if (changed || game::PLAYER::GET_PLAYER_WANTED_LEVEL(active) != 0) {
                game::PLAYER::CLEAR_PLAYER_WANTED_LEVEL(active);
            }
            protectedPed = active;
        }

        if (!enabled && previousCap) {
            game::PLAYER::SET_MAX_WANTED_LEVEL(*previousCap);
            previousCap.reset();
        }
        return true;
    }

private:
    static bool hasEntity(shvi_entity_ref entity) { return entity.lo || entity.hi; }
    bool available{}, canDisable{}, canCap{};
    std::optional<int> previousCap;
    shvi_entity_ref protectedPed{};
};
}
