#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Max packet size can be 253 bytes to fit inside a cobs encoded packet
//
// All memory is allocated in the constructor. Create packets at startup, then reuse them with serialize.
class Packet{
    public:
        static constexpr size_t MAX_PAYLOAD_SIZE{248};
        static constexpr size_t HEADER_SIZE{4};
        static constexpr size_t CRC_SIZE{1};
        static constexpr size_t MAX_PACKET_SIZE{253};

        enum class DESERIALIZE_ERROR{
            BAD_SIZE,
            LENGTH_MISMATCH,
            BAD_CRC,
        };
        
        // header size is 4 bytes
        struct Header{
            // describes which parser to use
            uint8_t messageID;
            // length of the payload
            uint8_t length;
            // sequence number of the payload will stretch multiple packets
            uint8_t sequenceNum;
            // random flags
            uint8_t flag;
        };

        // calls serialize
        Packet(const std::vector<std::byte>& payload, uint8_t messageID, uint8_t sequenceNum, uint8_t flag);

        // copying would allocate, and moving would leave a packet without its buffer
        // copy constructor
        Packet(const Packet&) = delete;
        // copy assignment
        Packet& operator=(const Packet&) = delete;

        // all zeros in the header field if the packet is empty
        Header getHeader() const;

        // points into this packet (be careful of changed packets)
        std::span<const std::byte> getPayload() const;

        // 0 if the packet is empty
        uint8_t getCRC() const;

        // builds the whole packet around a new payload, replacing the old one
        // returns false and leaves the packet empty if the payload is larger than MAX_PAYLOAD_SIZE
        bool serialize(const std::vector<std::byte>& payload, uint8_t messageID, uint8_t sequenceNum, uint8_t flag);

        // takes in bytes from a COBS decoded packet
        std::optional<DESERIALIZE_ERROR> deserialize(std::span<const std::byte> packet);

        // header, payload, then crc
        const std::vector<std::byte>& getSerializedPacket() const;

    private:
        // the serialized packet, or empty if there is no payload set
        std::vector<std::byte> buffer_;

};
