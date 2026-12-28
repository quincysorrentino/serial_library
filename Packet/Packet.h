#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Max packet size can be 253 bytes to fit inside a cobs encoded packet
class Packet{
    public:
        const size_t MAX_PAYLOAD_SIZE{248};
        const size_t HEADER_SIZE{4};
        const size_t CRC_SIZE{1};
        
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

        Packet(const std::vector<std::byte>& payload);

        void setHeader(const std::vector<std::byte>& payload);
        Header getHeader() const;
        std::vector<std::byte>& getSerializedHeader();
        void serializeHeader();

        std::vector<std::byte>& getPayload();

        void setCRC(std::vector<std::byte>& input);
        uint8_t getCRC() const;

        const std::vector<std::byte>& getSerializedPacket() const;

    private:
        Header header_{};
        std::vector<std::byte> serialized_header_;
        std::vector<std::byte> payload_;
        uint8_t crc_{0};
        // header, payload, then crc
        // empty if the payload was larger than MAX_PAYLOAD_SIZE
        std::vector<std::byte> finalSerialized_;

};
