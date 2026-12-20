#pragma once

#include <cstdint>

namespace online {
struct ReplicaHeldItem {
    std::uint32_t wanted{};
    bool initialized{};
    unsigned equipAttempts{}, giveAttempts{};
    std::uint64_t nextCheck{}, lastSeen{};

    template <class WeaponAccess>
    void observe(WeaponAccess& weapon, const std::uint32_t* sample, std::uint64_t now) {
        if (sample) {
            lastSeen = now;
            update(weapon, *sample, now);
        } else if (initialized && now - lastSeen >= 1200) {
            update(weapon, 0, now);
        }
    }

    template <class WeaponAccess>
    void update(WeaponAccess& weapon, std::uint32_t desired, std::uint64_t now) {
        if (!initialized || wanted != desired) {
            initialized = true;
            wanted = desired;
            equipAttempts = giveAttempts = 0;
            nextCheck = 0;
        }
        if (now < nextCheck) return;
        nextCheck = now + 250;
        if (!weapon.isRemote()) return;
        std::uint32_t current{};
        if (!weapon.read(current)) return;
        if (current == wanted) {
            equipAttempts = giveAttempts = 0;
            nextCheck = now + 750;
            return;
        }
        if (!wanted || weapon.has(wanted)) {
            if (equipAttempts >= 4) return;
            ++equipAttempts;
            weapon.equip(wanted);
        } else if (!weapon.giving() && giveAttempts < 3) {
            ++giveAttempts;
            if (current) weapon.equip(0);
            weapon.give(wanted);
            nextCheck = now + 500;
        }
    }
};
}
