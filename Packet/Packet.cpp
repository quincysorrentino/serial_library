#include "Packet.h"
#include "CRCUtils/CRC.h"

#include <cstddef>
#include <vector>

Packet::Packet(const std::vector<std::byte>& payload){
    // too big to fit, leave the packet empty
    if (payload.size() > MAX_PAYLOAD_SIZE){
        return;
    }

    // create and serialize the header
    this->serialized_header_.reserve(HEADER_SIZE);
    setHeader(payload);
    serializeHeader();

    // set the payload
    this->payload_ = payload;

    // package the header and payload
    this->finalSerialized_.reserve(HEADER_SIZE + this->payload_.size() + CRC_SIZE);
    this->finalSerialized_.insert(this->finalSerialized_.end(), this->serialized_header_.begin(), this->serialized_header_.end());
    this->finalSerialized_.insert(this->finalSerialized_.end(), this->payload_.begin(), this->payload_.end());

    // create the crc from the header and payload, then append it
    setCRC(this->finalSerialized_);
    this->finalSerialized_.push_back(static_cast<std::byte>(this->crc_));
}

void Packet::setHeader(const std::vector<std::byte>& payload){
    if (payload.size() > MAX_PAYLOAD_SIZE){
        return;
    }

    this->header_.messageID = 0;
    this->header_.length = payload.size();
    this->header_.sequenceNum = 0;
    this->header_.flag = 0;
}

Packet::Header Packet::getHeader() const{
    return this->header_;
}

std::vector<std::byte>& Packet::getSerializedHeader(){
    return this->serialized_header_;
}

void Packet::serializeHeader(){
    this->serialized_header_.clear();

    // pushback all the values
    this->serialized_header_.push_back(static_cast<std::byte>(this->header_.messageID));
    this->serialized_header_.push_back(static_cast<std::byte>(this->header_.length));
    this->serialized_header_.push_back(static_cast<std::byte>(this->header_.sequenceNum));
    this->serialized_header_.push_back(static_cast<std::byte>(this->header_.flag));
};

std::vector<std::byte>& Packet::getPayload(){
    return this->payload_;
}

void Packet::setCRC(std::vector<std::byte>& input){
    this->crc_ = CRC::calculate(input);
}

uint8_t Packet::getCRC() const{
    return this->crc_;
}

const std::vector<std::byte>& Packet::getSerializedPacket() const {
    return this->finalSerialized_; 
}
