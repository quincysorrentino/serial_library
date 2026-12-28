#include "Packet.h"
#include "CRCUtils/CRC.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

Packet::Packet(const std::vector<std::byte>& payload){
    this->buffer_.reserve(MAX_PACKET_SIZE);
    setPayload(payload);
}

bool Packet::setPayload(const std::vector<std::byte>& payload){
    // removes the old packet but keeps the memory
    this->buffer_.clear();

    // too big to fit, leave the packet empty
    if (payload.size() > MAX_PAYLOAD_SIZE){
        return false;
    }

    // header, in the same order as the Header struct
    // messageID
    this->buffer_.push_back(std::byte{0});
    // length                 
    this->buffer_.push_back(static_cast<std::byte>(payload.size()));
    // sequenceNum
    this->buffer_.push_back(std::byte{0});
    // flag                          
    this->buffer_.push_back(std::byte{0});         

    // insert the paylaod into the packer
    this->buffer_.insert(this->buffer_.end(), payload.begin(), payload.end());

    // the crc covers the header and payload
    this->buffer_.push_back(static_cast<std::byte>(CRC::calculate(this->buffer_)));

    return true;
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

const std::vector<std::byte>& Packet::getSerializedPacket() const {
    return this->buffer_;
}
