#include "Packet/CRCUtils/CRC.h"
#include <cstddef>
#include <cstdint>
#include <vector>
#include <gtest/gtest.h>

using Bytes = std::vector<std::byte>;

// "123456789" is the standard check input, 0x4B is the published result
const Bytes CHECK_INPUT{
    std::byte{'1'}, std::byte{'2'}, std::byte{'3'},
    std::byte{'4'}, std::byte{'5'}, std::byte{'6'},
    std::byte{'7'}, std::byte{'8'}, std::byte{'9'},
};

TEST(CRC, MatchesStandardCheckValue) {
    EXPECT_EQ(CRC::calculate(CHECK_INPUT), 0x4B);
}

TEST(CRC, EmptyInput) {
    EXPECT_EQ(CRC::calculate({}), 0x00);
}

// Splitting the data anywhere must give the same crc as one call
TEST(CRC, ChainedCallsMatchSingleCall) {
    for (size_t split = 0; split <= CHECK_INPUT.size(); split++) {
        const Bytes first(CHECK_INPUT.begin(), CHECK_INPUT.begin() + split);
        const Bytes second(CHECK_INPUT.begin() + split, CHECK_INPUT.end());

        EXPECT_EQ(CRC::calculate(second, CRC::calculate(first)), 0x4B);
    }
}

// Header plus max payload is 252 bytes
TEST(CRC, DetectsEverySingleBitFlip) {
    Bytes data(252, std::byte{0x00});
    const uint8_t crc = CRC::calculate(data);
    ASSERT_TRUE(CRC::verify(data, crc));

    for (std::byte& b : data) {
        for (int bit = 0; bit < 8; bit++) {
            const std::byte mask = std::byte{1} << bit;
            b ^= mask;
            EXPECT_FALSE(CRC::verify(data, crc));
            b ^= mask;
        }
    }
}
