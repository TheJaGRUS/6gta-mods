#include "../wanted-protection.hpp"
#include <cassert>
#include <vector>

namespace {
const shvi_entity_ref first{31, 2}, second{52, 4};
std::vector<std::uint64_t> args;
std::uint64_t hash{}, result[4]{};
int maxWanted = 5, stars = 3;
bool firstProtected{}, secondProtected{};

std::uint64_t* call() {
    using shvi::sdk::EngineHash;
    result[0] = 0;
    if (hash == EngineHash("GET_MAX_WANTED_LEVEL")) result[0] = maxWanted;
    else if (hash == EngineHash("SET_MAX_WANTED_LEVEL")) maxWanted = static_cast<int>(args.at(0));
    else if (hash == EngineHash("GET_PLAYER_WANTED_LEVEL")) result[0] = stars;
    else if (hash == EngineHash("CLEAR_PLAYER_WANTED_LEVEL")) stars = 0;
    else if (hash == EngineHash("DOES_ENTITY_EXIST")) result[0] = 1;
    else if (hash == EngineHash("_SET_DISABLE_PLAYER_WANTED_LEVEL")) {
        const bool original = args.at(0) == first.lo && args.at(1) == first.hi;
        assert(original || (args.at(0) == second.lo && args.at(1) == second.hi));
        (original ? firstProtected : secondProtected) = args.at(2) != 0;
    } else assert(false);
    return result;
}
}

int main() {
    online::WantedProtection regularPlayer(false);
    assert(!regularPlayer.supported() && regularPlayer.update(true, first));
    assert(maxWanted == 5 && stars == 3);

    shvi_api api{};
    api.native_exists = [](std::uint64_t) { return 1; };
    api.script_owner_tick = []() -> int { return SHVI_OK; };
    api.native_init = [](std::uint64_t id) { hash = id; args.clear(); };
    api.native_push64 = [](std::uint64_t value) { args.push_back(value); };
    api.native_call = call;
    shvi::api() = &api;
    online::OwnerTickScope tick;

    online::WantedProtection admin(true);
    assert(admin.supported() && admin.update(true, first));
    assert(maxWanted == 0 && stars == 0 && firstProtected);

    maxWanted = 4;
    stars = 2;
    assert(admin.update(true, first));
    assert(maxWanted == 0 && stars == 0 && firstProtected);

    assert(admin.update(true, {}));
    assert(maxWanted == 0 && !firstProtected);
    stars = 1;
    assert(admin.update(true, second));
    assert(maxWanted == 0 && stars == 0 && secondProtected);

    assert(admin.update(false, second));
    assert(maxWanted == 5 && !secondProtected);
}
