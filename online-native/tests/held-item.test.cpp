#include "../held-item.hpp"
#include <cassert>

namespace {
struct FakeWeapon {
    bool remote = true, readOk = true, pending = false;
    std::uint32_t slot = 0, owned = 0, requested = 0;
    int gives = 0, equips = 0;
    bool isRemote() const { return remote; }
    bool read(std::uint32_t& result) const { result = slot; return readOk; }
    bool has(std::uint32_t item) const { return item == owned; }
    bool giving() const { return pending; }
    void give(std::uint32_t item) { ++gives; requested = item; }
    void equip(std::uint32_t item) { ++equips; slot = item; }
};
}

int main() {
    online::ReplicaHeldItem replica;
    FakeWeapon engine;
    engine.remote = false;
    replica.update(engine, 1, 0);
    assert(engine.gives == 0 && engine.equips == 0);
    engine.remote = true;
    engine.readOk = false;
    replica.update(engine, 1, 250);
    assert(engine.gives == 0);
    engine.readOk = true;
    for (unsigned now = 500; now <= 5000; now += 500) replica.update(engine, 1, now);
    assert(engine.requested == 1 && engine.gives == 3 && engine.equips == 0);
    // A grant can finish after the last retry, and is verified before equip.
    engine.owned = 1;
    replica.update(engine, 1, 5500);
    assert(engine.equips == 1 && engine.slot == 1);
    replica.update(engine, 2, 5501);
    assert(engine.requested == 2 && engine.slot == 0);
    engine.pending = true;
    replica.update(engine, 3, 5502);
    assert(engine.requested == 2);
    engine.pending = false;
    engine.owned = 2;
    replica.update(engine, 3, 5800);
    assert(engine.requested == 3 && engine.slot != 2);
    engine.owned = 3;
    replica.update(engine, 3, 6400);
    assert(engine.slot == 3);
    replica.update(engine, 0, 6401);
    assert(engine.slot == 0);

    online::ReplicaHeldItem observed;
    std::uint32_t item = 3;
    engine.slot = 3;
    observed.observe(engine, nullptr, 10000);
    assert(engine.slot == 3);  // Legacy peer, no observation.
    observed.observe(engine, &item, 10000);
    observed.observe(engine, nullptr, 11000);
    assert(engine.slot == 3);
    observed.observe(engine, nullptr, 11201);
    assert(engine.slot == 0);
    observed.observe(engine, &item, 11300);
    assert(engine.slot == 3);
}
