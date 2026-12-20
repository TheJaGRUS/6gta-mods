#include "../dev-console.hpp"

#include <cassert>

int main() {
    dev_console::Request request;
    assert(dev_console::parse("/call?native=PLAYER_PED_ID", request));
    assert(!request.player && request.args.empty());
    assert(request.hash == shvi_engine_hash("PLAYER_PED_ID"));

    assert(dev_console::parse("/call?native=GET_ENTITY_COORDS&player=1&args=true", request));
    assert(request.player && request.args.size() == 1 && request.args[0] == 1);
    assert(request.hash == shvi_engine_hash("GET_ENTITY_COORDS"));

    assert(dev_console::parse("/call?native=TEST_NATIVE&args=0x20,f:1.5,false", request));
    assert(request.args.size() == 3 && request.args[0] == 0x20);
    assert(request.args[1] == shvi_f2u(1.5f) && request.args[2] == 0);

    assert(!dev_console::parse("/call?native=TEST_NATIVE&args=1junk", request));
    assert(!dev_console::parse("/call?native=BAD-NAME", request));
    assert(!dev_console::parse("/call?native=TEST_NATIVE&unknown=1", request));
    assert(!dev_console::parse("/other", request));
}
