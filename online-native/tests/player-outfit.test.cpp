#include "../player-outfit.hpp"
#include <cassert>

namespace {
using shvi::sdk::EngineHash;
std::uint64_t native{}, result[2]{};
std::uint64_t arg{};
bool outfitNative = true;
constexpr shvi_entity_ref local{42, 3};
constexpr std::uint64_t storyModel = 0xFBF1DAE41545B75Dull;
constexpr std::uint32_t character = 0x072B3FF4u, outfit = 0x8675abcd;

std::uint64_t* call() {
    result[0] = result[1] = 0;
    if (native == EngineHash("PLAYER_PED_ID")) {
        result[0] = local.lo;
        result[1] = local.hi;
    } else if (native == EngineHash("VI_GET_PLAYER_CHARACTER_HASH")) {
        assert(arg == 0);
        result[0] = character;
    } else if (native == EngineHash("_GET_PERSCHAR_OUTFIT")) {
        assert(arg == character);
        result[0] = outfit;
    } else assert(native == EngineHash("GET_PLAYER_INDEX"));
    return result;
}
}

int main() {
    shvi_api api{};
    api.native_exists = [](std::uint64_t id) -> int {
        return outfitNative || id != EngineHash("_GET_PERSCHAR_OUTFIT");
    };
    api.native_init = [](std::uint64_t id) { native = id; };
    api.native_push64 = [](std::uint64_t value) { arg = value; };
    api.native_call = call;
    shvi::api() = &api;

    assert(online::activeStoryOutfit(local, storyModel) == outfit);
    assert(online::activeStoryOutfit({42, 4}, storyModel) == 0);
    assert(online::activeStoryOutfit(local, 0xCCA00A502D233F2Eull) == 0);
    outfitNative = false;
    assert(online::activeStoryOutfit(local, storyModel) == 0);
}
