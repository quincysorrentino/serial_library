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

TEST(Header, SetFromArguments) {
    // all different, so swapped fields would be caught
    const Packet packet(Bytes(10, std::byte{0x11}), 1, 2, 3);
    const Packet::Header header = packet.getHeader();

    EXPECT_EQ(header.messageID, 1);
    EXPECT_EQ(header.length, 10);
    EXPECT_EQ(header.sequenceNum, 2);
    EXPECT_EQ(header.flag, 3);
}

TEST(SerializeHeader, EmptyPayload) {
    const Packet packet(Bytes{}, 0, 0, 0);

    // header and crc, with nothing in between
    ASSERT_EQ(packet.getSerializedPacket().size(), Packet::HEADER_SIZE + Packet::CRC_SIZE);
    EXPECT_EQ(headerBytes(packet), Bytes(4, std::byte{0x00}));
}

TEST(SerializeHeader, FieldOrder) {
    // 0xFF checks that the full range of a field is kept
    const Packet packet(Bytes(248, std::byte{0x11}), 0x01, 0x02, 0xFF);

    const Bytes expected{std::byte{0x01}, std::byte{0xF8}, std::byte{0x02}, std::byte{0xFF}};
    ASSERT_EQ(packet.getSerializedPacket().size(), Packet::MAX_PACKET_SIZE);
    EXPECT_EQ(headerBytes(packet), expected);
}

TEST(Payload, IsStored) {
    const Bytes payload{std::byte{0xAA}, std::byte{0x00}, std::byte{0xBB}};
    const Packet packet(payload, 1, 2, 3);

    EXPECT_TRUE(std::ranges::equal(packet.getPayload(), payload));
}

// A reused packet must match a new one, with nothing left from the old payload or header
TEST(Serialize, ReuseMatchesNewPacket) {
    // starts small, to check that room for the largest packet is always reserved
    Packet reused(Bytes{}, 0xFF, 0xFF, 0xFF);
    const std::byte* buffer = reused.getSerializedPacket().data();

    // changes every pass, so each packet has a new header
    uint8_t id = 0;
    for (size_t size : {248, 3, 0, 248}) {
        id++;
        const Bytes payload(size, std::byte{0x22});
        const Packet fresh(payload, id, id + 1, id + 2);

        ASSERT_TRUE(reused.serialize(payload, id, id + 1, id + 2));
        EXPECT_EQ(reused.getSerializedPacket(), fresh.getSerializedPacket());
        // same address, so the buffer was never reallocated
        EXPECT_EQ(reused.getSerializedPacket().data(), buffer);
    }
}

// The old packet must not be sent by mistake after a failed serialize
TEST(Serialize, OversizedPayloadEmptiesPacket) {
    Packet packet(Bytes(10, std::byte{0x11}), 1, 2, 3);

    EXPECT_FALSE(packet.serialize(Bytes(249, std::byte{0x11}), 1, 2, 3));
    EXPECT_TRUE(packet.getSerializedPacket().empty());

    // and it can still be used afterwards
    EXPECT_TRUE(packet.serialize(Bytes(10, std::byte{0x11}), 1, 2, 3));
    EXPECT_EQ(packet.getHeader().length, 10);
}

TEST(PacketCRC, CoversHeaderAndPayload) {
    const Packet packet(Bytes{std::byte{0xAA}, std::byte{0xBB}}, 1, 2, 3);

    const Bytes covered{
        std::byte{0x01}, std::byte{0x02}, std::byte{0x02}, std::byte{0x03},   // header
        std::byte{0xAA}, std::byte{0xBB},                                     // payload
    };
    EXPECT_EQ(packet.getCRC(), CRC::calculate(covered));
}

TEST(SerializePacket, HeaderPayloadThenCRC) {
    const Packet packet(Bytes{std::byte{0xAA}, std::byte{0xBB}}, 1, 2, 3);

    Bytes expected(7, std::byte{0x00});
    expected[0] = std::byte{0x01};    // messageID
    expected[1] = std::byte{0x02};    // length
    expected[2] = std::byte{0x02};    // sequenceNum
    expected[3] = std::byte{0x03};    // flag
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
        const Packet packet(Bytes(size, std::byte{0x11}), 0, 0, 0);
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
    const Packet packet(Bytes(249, std::byte{0x11}), 1, 2, 3);

    EXPECT_TRUE(packet.getSerializedPacket().empty());
    EXPECT_TRUE(packet.getPayload().empty());
    EXPECT_EQ(packet.getHeader().messageID, 0);
    EXPECT_EQ(packet.getHeader().length, 0);
    EXPECT_EQ(packet.getHeader().sequenceNum, 0);
    EXPECT_EQ(packet.getHeader().flag, 0);
    EXPECT_EQ(packet.getCRC(), 0);
}


// One receiving packet is reused for every size, as it would be on a real link
TEST(Deserialize, RoundTripEveryPayloadSize) {
    // starts with a different header, so leftovers would be caught
    Packet received(Bytes{}, 0xFF, 0xFF, 0xFF);
    const std::byte* buffer = received.getSerializedPacket().data();

    for (size_t size = 0; size <= 248; size++) {
        const Bytes payload(size, std::byte{0x11});
        const Packet sent(payload, 1, 2, 3);

        ASSERT_FALSE(received.deserialize(sent.getSerializedPacket()).has_value()) << "payload size " << size;

        const Packet::Header header = received.getHeader();
        ASSERT_EQ(header.messageID, 1);
        ASSERT_EQ(header.length, size);
        ASSERT_EQ(header.sequenceNum, 2);
        ASSERT_EQ(header.flag, 3);
        ASSERT_TRUE(std::ranges::equal(received.getPayload(), payload));
        ASSERT_EQ(received.getCRC(), sent.getCRC());
        // same address, so the buffer was never reallocated
        ASSERT_EQ(received.getSerializedPacket().data(), buffer);
    }
}

TEST(Deserialize, RejectsBadSize) {
    Packet packet(Bytes{}, 0, 0, 0);

    // the smallest packet is 5 bytes and the largest is 253
    for (size_t size : {0, 1, 4, 254}) {
        EXPECT_EQ(packet.deserialize(Bytes(size, std::byte{0x00})), Packet::DESERIALIZE_ERROR::BAD_SIZE) << "size " << size;
    }
}

TEST(Deserialize, RejectsLengthMismatch) {
    Packet packet(Bytes{}, 0, 0, 0);

    // the payload is really 2 bytes
    for (int length : {0, 1, 3, 255}) {
        Bytes data{
            std::byte{0x01}, static_cast<std::byte>(length), std::byte{0x02}, std::byte{0x03},   // header
            std::byte{0xAA}, std::byte{0xBB},                                                    // payload
        };
        // a valid crc, so only the length check can reject it
        data.push_back(static_cast<std::byte>(CRC::calculate(data)));

        EXPECT_EQ(packet.deserialize(data), Packet::DESERIALIZE_ERROR::LENGTH_MISMATCH) << "length " << length;
    }
}

TEST(Deserialize, RejectsEverySingleBitFlip) {
    const Packet sent(Bytes{std::byte{0xAA}, std::byte{0xBB}}, 1, 2, 3);
    Packet received(Bytes{}, 0, 0, 0);
    Bytes data = sent.getSerializedPacket();

    for (size_t i = 0; i < data.size(); i++) {
        // the length field is byte 1, and is checked before the crc
        const auto expected = i == 1 ? Packet::DESERIALIZE_ERROR::LENGTH_MISMATCH : Packet::DESERIALIZE_ERROR::BAD_CRC;

        for (int bit = 0; bit < 8; bit++) {
            const std::byte mask = std::byte{1} << bit;
            data[i] ^= mask;
            EXPECT_EQ(received.deserialize(data), expected) << "byte " << i << " bit " << bit;
            data[i] ^= mask;
        }
    }
}

// The old packet must not be mistaken for a new one after a failed deserialize
TEST(Deserialize, FailureEmptiesPacket) {
    const Packet sent(Bytes(10, std::byte{0x11}), 1, 2, 3);
    const Bytes& good = sent.getSerializedPacket();

    Bytes badLength = good;
    badLength[1] = std::byte{0x09};
    Bytes badCRC = good;
    badCRC.back() ^= std::byte{0x01};

    Packet received(Bytes{}, 0, 0, 0);
    for (const Bytes& bad : {Bytes{}, badLength, badCRC}) {
        // also checks that the packet can still be used after the previous failure
        ASSERT_FALSE(received.deserialize(good).has_value());
        ASSERT_EQ(received.getSerializedPacket(), good);

        EXPECT_TRUE(received.deserialize(bad).has_value());
        EXPECT_TRUE(received.getSerializedPacket().empty());
    }
}
