#include "Packet.h"
#include "CRCUtils/CRC.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

Packet::Packet(const std::vector<std::byte>& payload, uint8_t messageID, uint8_t sequenceNum, uint8_t flag){
    this->buffer_.reserve(MAX_PACKET_SIZE);
    serialize(payload, messageID, sequenceNum, flag);
}

Packet::Header Packet::getHeader() const{
    if (this->buffer_.empty()){
        return Header{};
    }

    return Header{
        std::to_integer<uint8_t>(this->buffer_[0]),
        std::to_integer<uint8_t>(this->buffer_[1]),
        std::to_integer<uint8_t>(this->buffer_[2]),
        std::to_integer<uint8_t>(this->buffer_[3]),
    };
}

std::span<const std::byte> Packet::getPayload() const{
    if (this->buffer_.empty()){
        return {};
    }

    // skip the header, and leave off the crc
    return std::span<const std::byte>(this->buffer_).subspan(HEADER_SIZE, this->buffer_.size() - HEADER_SIZE - CRC_SIZE);
}

uint8_t Packet::getCRC() const{
    if (this->buffer_.empty()){
        return 0;
    }

    return std::to_integer<uint8_t>(this->buffer_.back());
}

bool Packet::serialize(const std::vector<std::byte>& payload, uint8_t messageID, uint8_t sequenceNum, uint8_t flag){
    // removes the old packet but keeps the memory
    this->buffer_.clear();

    // too big to fit, leave the packet empty
    if (payload.size() > MAX_PAYLOAD_SIZE){
        return false;
    }

    // header, in the same order as the Header struct
    // messageID
    this->buffer_.push_back(static_cast<std::byte>(messageID));
    // length                 
    this->buffer_.push_back(static_cast<std::byte>(payload.size()));
    // sequenceNum
    this->buffer_.push_back(static_cast<std::byte>(sequenceNum));
    // flag                          
    this->buffer_.push_back(static_cast<std::byte>(flag));         

    // insert the paylaod into the packer
    this->buffer_.insert(this->buffer_.end(), payload.begin(), payload.end());

    // the crc covers the header and payload
    this->buffer_.push_back(static_cast<std::byte>(CRC::calculate(this->buffer_)));

    return true;
}

std::optional<Packet::DESERIALIZE_ERROR> Packet::deserialize(std::span<const std::byte> packet){
    // leaves the packet empty so a failure leaves it empty
    this->buffer_.clear();

    // check overall packet size, the smallest packet has an empty payload
    const size_t packetSize = packet.size();
    if (packetSize > Packet::MAX_PACKET_SIZE or packetSize < HEADER_SIZE + CRC_SIZE){
        return Packet::DESERIALIZE_ERROR::BAD_SIZE;
    }

    // the length field must match the number of payload bytes received
    if (std::to_integer<size_t>(packet[1]) != packetSize - HEADER_SIZE - CRC_SIZE){
        return Packet::DESERIALIZE_ERROR::LENGTH_MISMATCH;
    }

    // the crc is the last byte, and covers everything before it
    const uint8_t packetCRC = std::to_integer<uint8_t>(packet.back());
    if (!CRC::verify(packet.first(packetSize - CRC_SIZE), packetCRC)){
        return Packet::DESERIALIZE_ERROR::BAD_CRC;
    }

    // fits in the reserved memory, so this never allocates
    this->buffer_.insert(this->buffer_.end(), packet.begin(), packet.end());

    return std::nullopt;
}

const std::vector<std::byte>& Packet::getSerializedPacket() const {
    return this->buffer_;
}

