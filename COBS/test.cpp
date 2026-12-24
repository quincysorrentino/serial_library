#include "COBSEncode.h"
#include <cstddef>
#include <random>
#include <ostream>
#include <vector>
#include <gtest/gtest.h>

using Bytes = std::vector<std::byte>;

void debug_print(std::vector<std::byte> input, std::vector<std::byte> output){
    std::cout << "\nInput: " << std::endl;
    for (size_t i = 0; i < input.size(); i++){
        std::cout << std::to_integer<int>(input[i]) << " ";
    }
    std::cout << "\nOutput: " << std::endl;
    for (size_t i = 0; i < output.size(); i++){
        std::cout << std::to_integer<int>(output[i]) << " ";
    }
}

TEST(Encode, RejectsWrongInputSize) {
    const Bytes input(10, std::byte{0x01});
    Bytes output(256);

    EXPECT_EQ(COBSEncode::encode(input, output), COBSEncode::ERROR::INVALID_ARGUMENTS);
}

TEST(Encode, RejectsWrongOutputSize) {
    const Bytes input(254, std::byte{0x01});
    Bytes output(10);

    EXPECT_EQ(COBSEncode::encode(input, output), COBSEncode::ERROR::INVALID_ARGUMENTS);
}

TEST(Encode, NoZeros) {
    const Bytes input(254, std::byte{0x01});
    Bytes output(256);

    // FF, the 254 data bytes, 00
    Bytes expected(256, std::byte{0x01});
    expected.front() = std::byte{0xFF};
    expected.back() = std::byte{0x00};

    ASSERT_FALSE(COBSEncode::encode(input, output).has_value());
    EXPECT_EQ(output, expected);
}

TEST(Encode, AllZeros) {
    const Bytes input(254, std::byte{0x00});
    Bytes output(256);

    // 255 distance bytes of 01, then 00
    Bytes expected(256, std::byte{0x01});
    expected.back() = std::byte{0x00};

    ASSERT_FALSE(COBSEncode::encode(input, output).has_value());
    EXPECT_EQ(output, expected);
}

TEST(Encode, ZeroInMiddle) {
    Bytes input(254, std::byte{0x22});
    input[10] = std::byte{0x00};
    Bytes output(256);

    Bytes expected(256, std::byte{0x22});
    expected[0] = std::byte{0x0B};    // 11 bytes to the zero
    expected[11] = std::byte{0xF4};   // 244 bytes to the end
    expected[255] = std::byte{0x00};

    ASSERT_FALSE(COBSEncode::encode(input, output).has_value());
    EXPECT_EQ(output, expected);
}

// Checks the reset between calls, reusing the same output
TEST(Encode, CanBeCalledRepeatedly) {
    Bytes first(254, std::byte{0x22});
    first[10] = std::byte{0x00};
    Bytes second(254, std::byte{0x01});
    Bytes output(256);

    ASSERT_FALSE(COBSEncode::encode(first, output).has_value());
    ASSERT_FALSE(COBSEncode::encode(second, output).has_value());

    Bytes fresh_output(256);
    ASSERT_FALSE(COBSEncode::encode(second, fresh_output).has_value());
    EXPECT_EQ(output, fresh_output);
}

// A 256-byte output buffer must never be reallocated
TEST(Encode, DoesNotReallocateOutput) {
    const Bytes input(254, std::byte{0x01});
    Bytes output(256);
    const std::byte* buffer = output.data();

    for (int i = 0; i < 3; i++) {
        ASSERT_FALSE(COBSEncode::encode(input, output).has_value());
        EXPECT_EQ(output.data(), buffer);
    }
}

TEST(Decode, RejectsWrongInputSize) {
    const Bytes input(10, std::byte{0x01});
    Bytes output(254);

    EXPECT_EQ(COBSEncode::decode(input, output), COBSEncode::ERROR::INVALID_ARGUMENTS);
}

TEST(Decode, RejectsWrongOutputSize) {
    Bytes input(256, std::byte{0x01});
    input.back() = std::byte{0x00};
    Bytes output(10);

    EXPECT_EQ(COBSEncode::decode(input, output), COBSEncode::ERROR::INVALID_ARGUMENTS);
}

TEST(Decode, NoZeros) {
    Bytes input(256, std::byte{0x01});
    input.front() = std::byte{0xFF};
    input.back() = std::byte{0x00};
    Bytes output(254);

    ASSERT_FALSE(COBSEncode::decode(input, output).has_value());
    EXPECT_EQ(output, Bytes(254, std::byte{0x01}));
}

TEST(Decode, AllZeros) {
    Bytes input(256, std::byte{0x01});
    input.back() = std::byte{0x00};
    Bytes output(254, std::byte{0x55});

    ASSERT_FALSE(COBSEncode::decode(input, output).has_value());
    EXPECT_EQ(output, Bytes(254, std::byte{0x00}));
}

TEST(Decode, ZeroInMiddle) {
    Bytes input(256, std::byte{0x22});
    input[0] = std::byte{0x0B};
    input[11] = std::byte{0xF4};
    input[255] = std::byte{0x00};
    Bytes output(254);

    Bytes expected(254, std::byte{0x22});
    expected[10] = std::byte{0x00};

    ASSERT_FALSE(COBSEncode::decode(input, output).has_value());
    EXPECT_EQ(output, expected);
}

TEST(Decode, RejectsMissingEndMarker) {
    const Bytes input(256, std::byte{0x01});
    Bytes output(254);

    EXPECT_EQ(COBSEncode::decode(input, output), COBSEncode::ERROR::MALFORMED_PACKET);
}

TEST(Decode, RejectsZeroInsidePacket) {
    // Zero where a distance should be
    Bytes zero_distance(256, std::byte{0x01});
    zero_distance[5] = std::byte{0x00};
    zero_distance.back() = std::byte{0x00};

    // Zero in the middle of a block's data
    Bytes zero_data(256, std::byte{0x01});
    zero_data.front() = std::byte{0xFF};
    zero_data[5] = std::byte{0x00};
    zero_data.back() = std::byte{0x00};

    Bytes output(254);
    EXPECT_EQ(COBSEncode::decode(zero_distance, output), COBSEncode::ERROR::MALFORMED_PACKET);
    EXPECT_EQ(COBSEncode::decode(zero_data, output), COBSEncode::ERROR::MALFORMED_PACKET);
}

TEST(Decode, RejectsDistancePastEnd) {
    Bytes input(256, std::byte{0x01});
    input[254] = std::byte{0x02};   // one byte before the end marker
    input.back() = std::byte{0x00};
    Bytes output(254);

    EXPECT_EQ(COBSEncode::decode(input, output), COBSEncode::ERROR::MALFORMED_PACKET);
}

// A corrupt packet must not stop the same buffer being used for the next one
TEST(Decode, WorksAfterMalformedPacket) {
    Bytes bad(256, std::byte{0x01});
    bad[5] = std::byte{0x00};
    bad.back() = std::byte{0x00};
    Bytes good(256, std::byte{0x01});
    good.back() = std::byte{0x00};
    Bytes output(254);
    const std::byte* buffer = output.data();

    ASSERT_EQ(COBSEncode::decode(bad, output), COBSEncode::ERROR::MALFORMED_PACKET);
    ASSERT_FALSE(COBSEncode::decode(good, output).has_value());
    EXPECT_EQ(output, Bytes(254, std::byte{0x00}));
    EXPECT_EQ(output.data(), buffer);
}

TEST(RoundTrip, RandomPackets) {
    std::mt19937 rng(1);   // fixed seed so failures are repeatable
    Bytes input(254);
    Bytes encoded(256);
    Bytes decoded(254);

    for (int i = 0; i < 1000; i++) {
        // Small ranges give lots of zeros, 256 gives few
        const unsigned range = (i % 2 == 0) ? 256 : 3;
        for (std::byte& b : input) {
            b = static_cast<std::byte>(rng() % range);
        }

        ASSERT_FALSE(COBSEncode::encode(input, encoded).has_value());
        ASSERT_FALSE(COBSEncode::decode(encoded, decoded).has_value());
        ASSERT_EQ(decoded, input);
    }
}
