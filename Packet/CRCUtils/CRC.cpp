#include "CRC.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

constexpr uint8_t POLYNOMIAL = 0x1D;
// used as both the initial value and the final XOR
constexpr uint8_t XOR_VALUE = 0xFF;

// table[i] is the crc remainder of the single byte i
constexpr std::array<uint8_t, 256> makeTable(){
    std::array<uint8_t, 256> table{};

    for (size_t i = 0; i < table.size(); i++){
        uint8_t crc = static_cast<uint8_t>(i);
        for (int bit = 0; bit < 8; bit++){
            // when the top bit is shifted out, subtract (XOR) the polynomial
            if (crc & 0x80) {
                crc = static_cast<uint8_t>((crc << 1) ^ POLYNOMIAL);
            } else {
                crc = static_cast<uint8_t>(crc << 1);
            }
        }
        table[i] = crc;
    }

    return table;
}

// built at compile time
constexpr std::array<uint8_t, 256> TABLE = makeTable();

}

uint8_t CRC::calculate(std::span<const std::byte> data, uint8_t previous){
    // undoes the previous call's final XOR, or gives the initial 0xFF when previous is 0
    uint8_t crc = previous ^ XOR_VALUE;

    for (std::byte b : data){
        crc = TABLE[crc ^ std::to_integer<uint8_t>(b)];
    }

    return crc ^ XOR_VALUE;
}

bool CRC::verify(std::span<const std::byte> data, uint8_t expected){
    return calculate(data) == expected;
}
