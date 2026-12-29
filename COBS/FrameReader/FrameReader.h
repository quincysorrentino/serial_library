#pragma once

#include "COBS/COBSEncode.h"
#include <cstddef>
#include <span>
#include <vector>

class FrameReader {
    public:
        enum class COLLECTION_STATUS{
            COLLECTING,
            FRAME_READY,
            FRAME_DROPPED,
        };

        FrameReader();

        // takes the next received byte, an oversized or corrupt frame is dropped
        COLLECTION_STATUS push(std::byte byte);

        // the last decoded frame, only valid after FRAME_READY and until the next push
        std::span<const std::byte> getFrame() const;

    private:
        std::vector<std::byte> encode_buff_;
        std::vector<std::byte> decode_buff_;
        // true while ignoring the rest of an oversized frame
        bool skippingFlag_{false};
};
