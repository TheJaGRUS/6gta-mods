#pragma once

#include <cmath>
#include <cstdint>

namespace online {
inline bool supportsAmbientFlight(std::uint64_t model) {
    switch (model) {
        case 0x389F3B73FB0A0D87ULL: // Chicken, Cubalaya female
        case 0x502A0DAC6F986643ULL: // Chicken, Cubalaya male
        case 0xD4B6BD5542F359A2ULL: // Chicken, Leghorn female
        case 0x3851359D5123190CULL: // Chicken, Leghorn male
        case 0xB63445F9AC41BF1AULL: // Dodo variants
        case 0xF57BB1C97ED148F6ULL:
        case 0x2DA2039A58ECB543ULL:
        case 0x1A26B4B813B85FF2ULL: // Wild turkey variants
        case 0xB8D81A56022438CDULL:
        case 0xA13F54B1AF590A18ULL:
        case 0xC0ED404234110767ULL: // Prototype
            return false;
        default:
            return true;
    }
}

inline bool isBirdFlightHeight(float height, bool flying) {
    return std::isfinite(height) && height >= (flying ? .85f : 2.f);
}
}
