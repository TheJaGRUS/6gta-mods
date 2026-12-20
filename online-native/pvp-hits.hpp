#pragma once
#include <shvi/natives_full.hpp>
#include <cmath>
#include <cstdint>

namespace online {
struct PvpHitHistory {
    std::uint64_t lastReport{};
    bool lethal{};
};
class PvpHits {
    shvi_entity_ref local{}, meleeTarget{};
    std::uint32_t firedItem{};
    std::uint64_t shotUntil{}, meleeUntil{};
    bool attacking{};
    static bool same(shvi_entity_ref a,shvi_entity_ref b) { return a.lo==b.lo && a.hi==b.hi; }
public:
    bool active(std::uint64_t now) const { return attacking && (now<shotUntil || now<meleeUntil); }
    void sample(shvi_entity_ref player,bool enabled,std::uint32_t current,std::uint64_t now) {
        namespace game=shvi::nativedb;
        attacking=enabled;
        local=player;
        if (!enabled) { shotUntil=meleeUntil=0; return; }
        if (current && game::PED::IS_PED_SHOOTING(player)) { firedItem=current; shotUntil=now+350; }
        if (game::PED::IS_PED_IN_MELEE_COMBAT(player)) meleeUntil=now+300;
        meleeTarget=now<meleeUntil ? game::PED::GET_MELEE_TARGET_FOR_PED(player) : shvi_entity_ref{};
    }

    template<class Report>
    void inspect(shvi_entity_ref target,bool canReadKiller,PvpHitHistory& history,std::uint64_t now,Report report) const {
        namespace game=shvi::nativedb;
        const bool killed=canReadKiller && game::ENTITY::IS_ENTITY_DEAD(target) &&
            same(game::PED::GET_PED_SOURCE_OF_DEATH(target),local);
        if (killed && history.lethal) return;
        if (!game::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(target,local,true,true)) {
            if (!killed) return;
            if (history.lastReport && now-history.lastReport<=350) {
                history.lethal=true;
                return;
            }
        }
        // Consume once even when the hit is outside an attack animation.
        game::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(target);
        if (!attacking) return;
        bool melee=now<meleeUntil && same(meleeTarget,target);
        if (!melee && now<meleeUntil && !(meleeTarget.lo || meleeTarget.hi)) {
            const auto a=game::ENTITY::GET_ENTITY_COORDS(local,true);
            const auto b=game::ENTITY::GET_ENTITY_COORDS(target,true);
            melee=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)<=3.f;
        }
        if (!melee && now>=shotUntil) return;
        if (report(!melee,melee?0:firedItem)) history={now,killed};
    }
};
}
