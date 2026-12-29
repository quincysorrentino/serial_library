#include "FrameReader.h"
#include <cstddef>
#include <span>

FrameReader::FrameReader(){
    this->encode_buff_.reserve(COBSEncode::MAX_ENCODED_SIZE);
    this->decode_buff_.reserve(COBSEncode::MAX_DECODED_SIZE);
}

FrameReader::COLLECTION_STATUS FrameReader::push(std::byte byte){
    if (byte == std::byte{0}){
        // if skipping stop skipping
        if (this->skippingFlag_){
            this->skippingFlag_ = false;
            this->encode_buff_.clear();
            return COLLECTION_STATUS::COLLECTING;
        }
        else if (this->encode_buff_.empty()) {
            return COLLECTION_STATUS::COLLECTING;
        } 

        // decode expects the end marker to be included
        this->encode_buff_.push_back(byte);
        const bool failed = COBSEncode::decode(this->encode_buff_, this->decode_buff_).has_value();

        // start the next frame fresh, even if this one was corrupt
        this->encode_buff_.clear();

        return failed ? COLLECTION_STATUS::FRAME_DROPPED : COLLECTION_STATUS::FRAME_READY;
    }
    else {
        if (this->skippingFlag_){
            return COLLECTION_STATUS::COLLECTING;
        }

        // the last spot is saved for the end marker
        else if (this->encode_buff_.size() >= COBSEncode::MAX_ENCODED_SIZE - 1){
            this->encode_buff_.clear();
            this->skippingFlag_ = true;
            return COLLECTION_STATUS::FRAME_DROPPED;
        }

        else {
            this->encode_buff_.push_back(byte);
            return COLLECTION_STATUS::COLLECTING;
        }
    }
}

std::span<const std::byte> FrameReader::getFrame() const{
    return this->decode_buff_;
}
