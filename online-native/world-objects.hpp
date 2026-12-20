#pragma once

#include "local-bridge.hpp"
#include <shvi/natives_full.hpp>

namespace online {
struct WorldIdLabel;
class WorldObjects {
public:
    explicit WorldObjects(bool enabled);
    void update(LocalBridge& bridge, shvi_entity_ref player, shvi::nativedb::Vec3 origin);
    void collectObjectIds(const LocalBridge& bridge, const SessionEvents& session, std::vector<WorldIdLabel>& labels) const;
    bool reset(bool leaving = false);
private:
    struct Item {
        std::string key;
        shvi_entity_ref entity;
        std::uint64_t model{};
        const void* address{};
        std::uint64_t keepUntil{};
        bool destroyed{}, visible{}, collision{};
    };
    struct Replica {
        std::string id;
        std::uint64_t model{}, task{}, pin{}, retryAt{};
        shvi_entity_ref entity{};
        const void* address{};
        bool configured{};
    };
    struct Nearby {
        shvi_entity_ref entity;
        std::uint64_t model;
        const void* address;
    };
    void updateReplicas(const std::vector<PropReplica>& rows, shvi::nativedb::Vec3 here,
                        shvi::nativedb::Vec3 origin, std::uint64_t now);
    bool resolve(Replica& replica);
    bool remove(Replica& replica);
    bool sameObject(const Item& item) const;
    void retire(Item& item, std::uint64_t now);
    void confirmBroken(Item& item);
    void discover(shvi::nativedb::Vec3 here, std::uint64_t now);
    bool supported{}, canCreate{}, poolScanned{};
    std::uint64_t nextPool{}, nextReady{}, nextReport{};
    std::array<shvi_entity_ref, 1024> pool{};
    int cursor{}, count{};
    std::vector<Item> items;
    std::vector<Item> inactive;
    std::vector<Nearby> nearby, scanning;
    std::vector<Replica> replicas;
    std::vector<std::uint64_t> untrackedModels;
    std::uint64_t nextCreate{};
};
}
