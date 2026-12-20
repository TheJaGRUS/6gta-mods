#include "../bird-flight.hpp"
#include <cassert>
#include <limits>

int main() {
    using namespace online;
    assert(!supportsAmbientFlight(0x389F3B73FB0A0D87ULL)); // Chicken
    assert(!supportsAmbientFlight(0xB63445F9AC41BF1AULL)); // Dodo
    assert(!supportsAmbientFlight(0xA13F54B1AF590A18ULL)); // Turkey
    assert(supportsAmbientFlight(0xF531FC253EC0DCAAULL)); // Gull
    assert(supportsAmbientFlight(0x19C29F14560B5178ULL)); // Goose
    assert(!isBirdFlightHeight(.12f, false));
    assert(!isBirdFlightHeight(1.f, false));
    assert(isBirdFlightHeight(2.4f, false));
    assert(isBirdFlightHeight(1.f, true));
    assert(!isBirdFlightHeight(.5f, true));
    assert(!isBirdFlightHeight(std::numeric_limits<float>::quiet_NaN(), true));
}
