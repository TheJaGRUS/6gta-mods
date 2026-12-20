#include "../owner-tick.hpp"

#include <cassert>

int main() {
    assert(online::owner_tick() != SHVI_OK);
    {
        online::OwnerTickScope outer;
        assert(online::owner_tick() == SHVI_OK);
        {
            online::OwnerTickScope inner;
            assert(online::owner_tick() == SHVI_OK);
        }
        assert(online::owner_tick() == SHVI_OK);
    }
    assert(online::owner_tick() != SHVI_OK);
}
