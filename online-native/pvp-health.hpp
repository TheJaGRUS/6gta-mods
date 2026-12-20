#pragma once
#include <algorithm>
#include <cstdint>

namespace online {
struct PvpHealth {
    std::uint64_t revision{};
    unsigned hp{};
    std::uint64_t received{};
};

inline int scaledHealth(int maximum, unsigned percent) {
    return static_cast<int>((std::int64_t(maximum)*percent+99)/100);
}

class PlayerLife {
    std::uint64_t revision{};
    unsigned lastHp{100};
    bool sawDeath{}, newSession{};
    std::uint64_t nextRespawn{}, verifyDeath{};
public:
    void reconnect() { newSession=true; }
    void replacementWhileDead() { if (revision && !lastHp) sawDeath=true; }
    template<class SetHealth, class Respawn>
    void observe(const PvpHealth& state, int current, int maximum, bool dead, std::uint64_t now,
                 SetHealth set, Respawn respawn) {
        if (maximum<=0) return;
        if (newSession) {
            if (state.revision<revision || (state.revision==revision && state.hp!=lastHp)) *this={};
            newSession=false;
        }
        if (state.revision<revision) return;
        if (state.revision>revision) {
            if (state.hp && !dead && state.hp<lastHp && current>0) {
                const int wounded=revision ? (std::max)(1,current-scaledHealth(maximum,lastHp-state.hp)) : current;
                const int desired=(std::min)(wounded,scaledHealth(maximum,state.hp));
                if (desired!=current) set(desired);
            }
            if (state.hp || lastHp) sawDeath=false;
            revision=state.revision;
            lastHp=state.hp;
        }
        if (lastHp) return;
        if (dead || current<=0) sawDeath=true;
        else if (!sawDeath && now>=verifyDeath) {
            set(0);
            verifyDeath=now+500;
        } else if (sawDeath && now>=nextRespawn) {
            respawn(revision);
            nextRespawn=now+800;
        }
    }
};
}
