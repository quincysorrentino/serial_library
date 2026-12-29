#include "COBS/FrameReader/FrameReader.h"
#include "COBS/COBSEncode.h"
#include "Packet/Packet.h"
#include <algorithm>
#include <cstddef>
#include <vector>
#include <gtest/gtest.h>

using Bytes = std::vector<std::byte>;
using Status = FrameReader::COLLECTION_STATUS;

namespace {

// 11 00 22, before and after encoding
const Bytes DECODED{std::byte{0x11}, std::byte{0x00}, std::byte{0x22}};
const Bytes ENCODED{std::byte{0x02}, std::byte{0x11}, std::byte{0x02}, std::byte{0x22}, std::byte{0x00}};

// Pushes every byte and returns the last status. Nothing may be reported before the last byte
Status pushAll(FrameReader& reader, const Bytes& data) {
    Status status = Status::COLLECTING;
    for (size_t i = 0; i < data.size(); i++) {
        EXPECT_EQ(status, Status::COLLECTING) << "reported early, before byte " << i;
        status = reader.push(data[i]);
    }
    return status;
}

// Checks that the reader can read a normal frame, used after something went wrong
void expectReadsGoodFrame(FrameReader& reader) {
    EXPECT_EQ(pushAll(reader, ENCODED), Status::FRAME_READY);
    EXPECT_TRUE(std::ranges::equal(reader.getFrame(), DECODED));
}

}

TEST(FrameReader, DecodesOneFrame) {
    FrameReader reader;
    expectReadsGoodFrame(reader);
}

// Different frames, so leftovers from the previous one would be caught
TEST(FrameReader, BackToBackFrames) {
    FrameReader reader;
    const Bytes other{std::byte{0x02}, std::byte{0x33}, std::byte{0x00}};

    for (int i = 0; i < 3; i++) {
        expectReadsGoodFrame(reader);

        EXPECT_EQ(pushAll(reader, other), Status::FRAME_READY);
        EXPECT_TRUE(std::ranges::equal(reader.getFrame(), Bytes{std::byte{0x33}}));
    }
}

TEST(FrameReader, IgnoresRepeatedEndMarkers) {
    FrameReader reader;

    EXPECT_EQ(pushAll(reader, Bytes(3, std::byte{0x00})), Status::COLLECTING);
    expectReadsGoodFrame(reader);
    EXPECT_EQ(pushAll(reader, Bytes(3, std::byte{0x00})), Status::COLLECTING);
    expectReadsGoodFrame(reader);
}

TEST(FrameReader, RecoversAfterCorruptFrame) {
    FrameReader reader;
    // the distance byte points past the end of the frame
    const Bytes corrupt{std::byte{0x09}, std::byte{0x11}, std::byte{0x00}};

    EXPECT_EQ(pushAll(reader, corrupt), Status::FRAME_DROPPED);
    expectReadsGoodFrame(reader);
}

// 254 decoded bytes is 256 encoded, the most that COBS allows
TEST(FrameReader, AcceptsLargestFrame) {
    FrameReader reader;
    const Bytes data(COBSEncode::MAX_DECODED_SIZE, std::byte{0x11});
    Bytes encoded;
    ASSERT_FALSE(COBSEncode::encode(data, encoded).has_value());
    ASSERT_EQ(encoded.size(), COBSEncode::MAX_ENCODED_SIZE);

    EXPECT_EQ(pushAll(reader, encoded), Status::FRAME_READY);
    EXPECT_TRUE(std::ranges::equal(reader.getFrame(), data));
}

TEST(FrameReader, DropsOversizedFrameOnce) {
    FrameReader reader;

    // the 256th byte leaves no room for the end marker
    EXPECT_EQ(pushAll(reader, Bytes(256, std::byte{0x11})), Status::FRAME_DROPPED);

    // the rest is skipped without being reported again, including its end marker
    EXPECT_EQ(pushAll(reader, Bytes(1000, std::byte{0x11})), Status::COLLECTING);
    EXPECT_EQ(reader.push(std::byte{0x00}), Status::COLLECTING);

    expectReadsGoodFrame(reader);
}

// What a real receiver does, with one reader and one packet reused for everything
TEST(FrameReader, EveryPayloadSizeReachesPacket) {
    FrameReader reader;
    Packet received(Bytes{}, 0, 0, 0);
    Bytes encoded;

    for (size_t size = 0; size <= Packet::MAX_PAYLOAD_SIZE; size++) {
        // zeros are what COBS has to encode
        for (std::byte value : {std::byte{0x00}, std::byte{0x11}}) {
            const Packet sent(Bytes(size, value), 1, 2, 3);
            ASSERT_FALSE(COBSEncode::encode(sent.getSerializedPacket(), encoded).has_value());

            ASSERT_EQ(pushAll(reader, encoded), Status::FRAME_READY) << "payload size " << size;
            ASSERT_FALSE(received.deserialize(reader.getFrame()).has_value()) << "payload size " << size;
            ASSERT_EQ(received.getSerializedPacket(), sent.getSerializedPacket());
        }
    }
}

// Connecting partway through a packet loses that packet, but not the next one
TEST(FrameReader, RecoversWhenStartedMidFrame) {
    const Packet sent(Bytes{std::byte{0xAA}, std::byte{0x00}, std::byte{0xBB}}, 1, 2, 3);
    Bytes encoded;
    ASSERT_FALSE(COBSEncode::encode(sent.getSerializedPacket(), encoded).has_value());

    // starts after the first byte, up to only the end marker being left
    for (size_t start = 1; start < encoded.size(); start++) {
        FrameReader reader;
        Packet received(Bytes{}, 0, 0, 0);

        // the partial frame might still decode, but then the packet must reject it
        if (pushAll(reader, Bytes(encoded.begin() + start, encoded.end())) == Status::FRAME_READY) {
            EXPECT_TRUE(received.deserialize(reader.getFrame()).has_value()) << "started at byte " << start;
        }

        ASSERT_EQ(pushAll(reader, encoded), Status::FRAME_READY) << "started at byte " << start;
        EXPECT_FALSE(received.deserialize(reader.getFrame()).has_value()) << "started at byte " << start;
        EXPECT_EQ(received.getSerializedPacket(), sent.getSerializedPacket());
    }
}
