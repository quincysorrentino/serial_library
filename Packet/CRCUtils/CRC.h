#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// CRC-8/SAE-J1850: polynomial 0x1D, initial value 0xFF, final XOR 0xFF
class CRC {
    public:
        // To checksum data split over several vectors, pass the crc of the previous one:
        //   uint8_t crc = CRC::calculate(header);
        //   crc = CRC::calculate(payload, crc);
        static uint8_t calculate(std::span<const std::byte> data, uint8_t previous = 0x00);

        // true if data matches the crc that was received with it
        static bool verify(std::span<const std::byte> data, uint8_t expected);
};
