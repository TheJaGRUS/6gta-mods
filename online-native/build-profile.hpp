#pragma once

#include <array>
#include <cstdint>

namespace online::build_profile {
inline constexpr std::uint32_t game = 1794606036;
inline constexpr bool supports(std::uint32_t actual) { return actual == game; }
inline constexpr std::uintptr_t entityTaskResult = 0x28;
inline constexpr std::uintptr_t outfitTaskResult = 0x10;
inline constexpr std::uintptr_t snowReader = 0x01F6D020;
inline constexpr std::uintptr_t snowValue = 0x0AB46408;
inline constexpr std::array<unsigned char, 12> snowSignature{
    0x48,0x83,0xEC,0x28,0xC5,0xFA,0x10,0x05,0xDC,0x93,0xBD,0x08,
};
}
