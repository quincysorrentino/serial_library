#include "Packet/Packet.h"
#include "Packet/CRCUtils/CRC.h"
#include "COBS/COBSEncode.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <gtest/gtest.h>

using Bytes = std::vector<std::byte>;

// The first 4 bytes of the serialized packet
Bytes headerBytes(const Packet& packet) {
    const Bytes& serialized = packet.getSerializedPacket();
    return Bytes(serialized.begin(), serialized.begin() + Packet::HEADER_SIZE);
}

TEST(Header, SetFromPayload) {
    const Packet packet(Bytes(10, std::byte{0x11}));
    const Packet::Header header = packet.getHeader();

    EXPECT_EQ(header.messageID, 0);
    EXPECT_EQ(header.length, 10);
    EXPECT_EQ(header.sequenceNum, 0);
    EXPECT_EQ(header.flag, 0);
}

TEST(SerializeHeader, EmptyPayload) {
    const Packet packet(Bytes{});

    // header and crc, with nothing in between
    ASSERT_EQ(packet.getSerializedPacket().size(), Packet::HEADER_SIZE + Packet::CRC_SIZE);
    EXPECT_EQ(headerBytes(packet), Bytes(4, std::byte{0x00}));
}

TEST(SerializeHeader, LengthIsSecondByte) {
    const Packet packet(Bytes(248, std::byte{0x11}));

    const Bytes expected{std::byte{0x00}, std::byte{0xF8}, std::byte{0x00}, std::byte{0x00}};
    ASSERT_EQ(packet.getSerializedPacket().size(), Packet::MAX_PACKET_SIZE);
    EXPECT_EQ(headerBytes(packet), expected);
}

TEST(Payload, IsStored) {
    const Bytes payload{std::byte{0xAA}, std::byte{0x00}, std::byte{0xBB}};
    const Packet packet(payload);

    EXPECT_TRUE(std::ranges::equal(packet.getPayload(), payload));
}

// A reused packet must match a new one, with nothing left from the old payload
TEST(SetPayload, ReuseMatchesNewPacket) {
    // starts small, to check that room for the largest packet is always reserved
    Packet reused(Bytes{});
    const std::byte* buffer = reused.getSerializedPacket().data();

    for (size_t size : {248, 3, 0, 248}) {
        const Bytes payload(size, std::byte{0x22});
        const Packet fresh(payload);

        ASSERT_TRUE(reused.setPayload(payload));
        EXPECT_EQ(reused.getSerializedPacket(), fresh.getSerializedPacket());
        // same address, so the buffer was never reallocated
        EXPECT_EQ(reused.getSerializedPacket().data(), buffer);
    }
}

// The old packet must not be sent by mistake after a failed setPayload
TEST(SetPayload, OversizedPayloadEmptiesPacket) {
    Packet packet(Bytes(10, std::byte{0x11}));

    EXPECT_FALSE(packet.setPayload(Bytes(249, std::byte{0x11})));
    EXPECT_TRUE(packet.getSerializedPacket().empty());

    // and it can still be used afterwards
    EXPECT_TRUE(packet.setPayload(Bytes(10, std::byte{0x11})));
    EXPECT_EQ(packet.getHeader().length, 10);
}

TEST(PacketCRC, CoversHeaderAndPayload) {
    const Packet packet(Bytes{std::byte{0xAA}, std::byte{0xBB}});

    const Bytes covered{
        std::byte{0x00}, std::byte{0x02}, std::byte{0x00}, std::byte{0x00},   // header
        std::byte{0xAA}, std::byte{0xBB},                                     // payload
    };
    EXPECT_EQ(packet.getCRC(), CRC::calculate(covered));
}

TEST(SerializePacket, HeaderPayloadThenCRC) {
    const Packet packet(Bytes{std::byte{0xAA}, std::byte{0xBB}});

    Bytes expected(7, std::byte{0x00});
    expected[1] = std::byte{0x02};    // length
    expected[4] = std::byte{0xAA};
    expected[5] = std::byte{0xBB};
    expected[6] = static_cast<std::byte>(packet.getCRC());

    EXPECT_EQ(packet.getSerializedPacket(), expected);
}

// Sends every payload size through COBS and checks what the receiver would see
TEST(SerializePacket, EveryPayloadSizeSurvivesCOBS) {
    Bytes encoded;
    Bytes decoded;

    for (size_t size = 0; size <= 248; size++) {
        const Packet packet(Bytes(size, std::byte{0x11}));
        const Bytes& serialized = packet.getSerializedPacket();

        ASSERT_EQ(serialized.size(), 4 + size + 1);

        ASSERT_FALSE(COBSEncode::encode(serialized, encoded).has_value()) << "payload size " << size;
        ASSERT_EQ(encoded.size(), serialized.size() + 2);
        ASSERT_FALSE(COBSEncode::decode(encoded, decoded).has_value()) << "payload size " << size;
        ASSERT_EQ(decoded, serialized);

        // the crc is the last byte and covers everything before it
        ASSERT_EQ(std::to_integer<size_t>(decoded[1]), size);
        const uint8_t crc = std::to_integer<uint8_t>(decoded.back());
        decoded.pop_back();
        ASSERT_TRUE(CRC::verify(decoded, crc)) << "payload size " << size;
    }
}

TEST(SerializePacket, OversizedPayloadLeavesPacketEmpty) {
    const Packet packet(Bytes(249, std::byte{0x11}));

    EXPECT_TRUE(packet.getSerializedPacket().empty());
    EXPECT_TRUE(packet.getPayload().empty());
    EXPECT_EQ(packet.getHeader().length, 0);
    EXPECT_EQ(packet.getCRC(), 0);
}
