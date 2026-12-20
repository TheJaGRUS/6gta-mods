#include <shvi/natives_full.hpp>

#include <cassert>
#include <cstring>

namespace {
shvi_api api{};
std::uint64_t hash{};
std::uint64_t arguments[16]{};
int count{};
std::uint64_t result[4]{};

void nativeInit(std::uint64_t value) { hash = value; count = 0; }
void nativePush(std::uint64_t value) { arguments[count++] = value; }
std::uint64_t* nativeCall() { return result; }
}

int main() {
    api.native_init = nativeInit;
    api.native_push64 = nativePush;
    api.native_call = nativeCall;
    shvi::api() = &api;

    const shvi::nativedb::Vec3 position{1.f, 2.f, 3.f, 0.f};
    std::uint64_t vectorWords[2]{};
    std::memcpy(vectorWords, &position, sizeof(vectorWords));
    shvi::nativedb::ENTITY::SET_ENTITY_COORDS_NO_OFFSET({0x11,0x22}, position, false, true, false, 0.f);

    assert(hash == shvi_engine_hash("SET_ENTITY_COORDS_NO_OFFSET"));
    assert(count == 8);
    assert(arguments[0] == 0x11 && arguments[1] == 0x22);
    assert(arguments[2] == vectorWords[0] && arguments[3] == vectorWords[1]);
    assert(arguments[4] == 0 && arguments[5] == 1 && arguments[6] == 0);
    assert(arguments[7] == shvi_f2u(0.f));

    shvi::nativedb::ENTITY::SET_ENTITY_HEADING({0x11,0x22}, 90.f);
    assert(count == 3);
    assert(arguments[0] == 0x11 && arguments[1] == 0x22 && arguments[2] == shvi_f2u(90.f));
}
