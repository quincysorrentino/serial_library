#include "SerialPort/SerialPort.h"
#include "COBS/COBSEncode.h"
#include "COBS/FrameReader/FrameReader.h"
#include "Packet/Packet.h"
#include <array>
#include <chrono>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>
#include <gtest/gtest.h>

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#include <util.h>

using Bytes = std::vector<std::byte>;

namespace {

// bytes that a terminal would change or act on if the port wasn't in raw mode
const Bytes SPECIAL_BYTES{std::byte{0x00}, std::byte{0x03}, std::byte{0x0A}, std::byte{0x0D}, std::byte{0x11}};

// openpty makes a fake serial port, the slave end is the one SerialPort opens
// and the master end plays the part of the board
class FakePort : public testing::Test {
    protected:
        void SetUp() override {
            ASSERT_EQ(openpty(&master, &slave, path, nullptr, nullptr), 0);
        }

        void TearDown() override {
            close(slave);
            close(master);
        }

        void boardSends(const Bytes& data) {
            ASSERT_EQ(::write(master, data.data(), data.size()), static_cast<ssize_t>(data.size()));
        }

        // stops early if nothing arrives for a second, so a bug can't hang the tests
        Bytes boardReceives(size_t size) {
            Bytes received;
            pollfd waiter{master, POLLIN, 0};
            while (received.size() < size and poll(&waiter, 1, 1000) > 0) {
                std::array<std::byte, 64> chunk;
                const ssize_t count = ::read(master, chunk.data(), chunk.size());
                if (count <= 0) {
                    break;
                }
                received.insert(received.end(), chunk.begin(), chunk.begin() + count);
            }
            return received;
        }

        int master{-1};
        int slave{-1};
        char path[128]{};
        SerialPort port;
};

}

TEST(SerialPort, OpenRejectsMissingPort) {
    SerialPort port;

    EXPECT_EQ(port.open("/dev/fakeport"), SerialPort::ERROR::FAILURE_TO_OPEN_PORT);
}

// A normal file opens, but has no serial settings to change
TEST(SerialPort, OpenRejectsNonSerialDevice) {
    SerialPort port;
    std::array<std::byte, 1> buffer;
    size_t bytesRead = 0;

    EXPECT_EQ(port.open("/dev/null"), SerialPort::ERROR::FAILURE_TO_CONFIGURE_PORT);
    // the failed port must not be left open
    EXPECT_EQ(port.read(buffer, bytesRead), SerialPort::ERROR::PORT_NOT_OPEN);
}

TEST(SerialPort, ClosedPortRejectsReadAndWrite) {
    SerialPort port;
    std::array<std::byte, 1> buffer;
    size_t bytesRead = 5;

    EXPECT_EQ(port.read(buffer, bytesRead), SerialPort::ERROR::PORT_NOT_OPEN);
    EXPECT_EQ(bytesRead, 0u);
    EXPECT_EQ(port.write(SPECIAL_BYTES), SerialPort::ERROR::PORT_NOT_OPEN);
}

TEST_F(FakePort, Opens) {
    EXPECT_EQ(port.open(path), std::nullopt);
    // opening again replaces the first connection
    EXPECT_EQ(port.open(path), std::nullopt);
}

TEST_F(FakePort, AppliesSettings) {
    ASSERT_EQ(port.open(path, B9600), std::nullopt);

    termios settings{};
    ASSERT_EQ(tcgetattr(slave, &settings), 0);
    EXPECT_EQ(settings.c_lflag & (ECHO | ICANON | ISIG), 0u);
    EXPECT_EQ(settings.c_cflag & CSIZE, static_cast<tcflag_t>(CS8));
    EXPECT_EQ(settings.c_cflag & (PARENB | CSTOPB), 0u);
    EXPECT_EQ(cfgetispeed(&settings), static_cast<speed_t>(B9600));
    EXPECT_EQ(cfgetospeed(&settings), static_cast<speed_t>(B9600));
}

// Fails if O_NONBLOCK is left on (an error straight away) or if VTIME is wrong
TEST_F(FakePort, ReadTimesOutWithoutData) {
    ASSERT_EQ(port.open(path), std::nullopt);
    std::array<std::byte, 16> buffer;
    size_t bytesRead = 5;

    const auto start = std::chrono::steady_clock::now();
    EXPECT_EQ(port.read(buffer, bytesRead), std::nullopt);
    const auto elapsed = std::chrono::steady_clock::now() - start;

    EXPECT_EQ(bytesRead, 0u);
    EXPECT_GE(elapsed, std::chrono::milliseconds(50));
}

TEST_F(FakePort, ReadsBytesUnchanged) {
    ASSERT_EQ(port.open(path), std::nullopt);
    boardSends(SPECIAL_BYTES);

    Bytes received;
    std::array<std::byte, 16> buffer;
    // limited so that missing bytes fail the test instead of hanging it
    for (int i = 0; i < 20 and received.size() < SPECIAL_BYTES.size(); i++) {
        size_t bytesRead = 0;
        ASSERT_EQ(port.read(buffer, bytesRead), std::nullopt);
        received.insert(received.end(), buffer.begin(), buffer.begin() + bytesRead);
    }

    EXPECT_EQ(received, SPECIAL_BYTES);
}

TEST_F(FakePort, WritesBytesUnchanged) {
    ASSERT_EQ(port.open(path), std::nullopt);

    ASSERT_EQ(port.write(SPECIAL_BYTES), std::nullopt);
    EXPECT_EQ(boardReceives(SPECIAL_BYTES.size()), SPECIAL_BYTES);
}

TEST_F(FakePort, CloseStopsReadAndWrite) {
    ASSERT_EQ(port.open(path), std::nullopt);
    port.close_port();

    std::array<std::byte, 1> buffer;
    size_t bytesRead = 0;
    EXPECT_EQ(port.read(buffer, bytesRead), SerialPort::ERROR::PORT_NOT_OPEN);
    EXPECT_EQ(port.write(SPECIAL_BYTES), SerialPort::ERROR::PORT_NOT_OPEN);
}

// The whole receive path: board, port, FrameReader, then Packet
TEST_F(FakePort, ReceivesPacket) {
    ASSERT_EQ(port.open(path), std::nullopt);

    const Packet sent(SPECIAL_BYTES, 1, 2, 3);
    Bytes encoded;
    ASSERT_FALSE(COBSEncode::encode(sent.getSerializedPacket(), encoded).has_value());
    boardSends(encoded);

    FrameReader reader;
    Packet received(Bytes{}, 0, 0, 0);
    bool ready = false;
    // smaller than the frame, so it takes several reads
    std::array<std::byte, 4> buffer;
    for (int i = 0; i < 20 and !ready; i++) {
        size_t bytesRead = 0;
        ASSERT_EQ(port.read(buffer, bytesRead), std::nullopt);
        for (std::byte b : std::span(buffer).first(bytesRead)) {
            if (reader.push(b) == FrameReader::COLLECTION_STATUS::FRAME_READY) {
                ASSERT_FALSE(received.deserialize(reader.getFrame()).has_value());
                ready = true;
            }
        }
    }

    ASSERT_TRUE(ready);
    EXPECT_EQ(received.getSerializedPacket(), sent.getSerializedPacket());
}
