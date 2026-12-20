#include "../build-profile.hpp"

#include <cassert>

int main() {
    static_assert(online::build_profile::supports(online::build_profile::game));
    static_assert(!online::build_profile::supports(0));
    static_assert(!online::build_profile::supports(online::build_profile::game + 1));
    assert(online::build_profile::entityTaskResult == 0x28);
    assert(online::build_profile::outfitTaskResult == 0x10);
    assert(online::build_profile::snowSignature.size() == 12);
}
