#pragma once

#include <cstddef>
#include <optional>
#include <vector>


class COBSEncode {
    public:
        static constexpr size_t MAX_ENCODED_SIZE{256};
        static constexpr size_t MAX_DECODED_SIZE{254};

        enum class ERROR {
            INVALID_ARGUMENTS,   // wrong vector size
            MALFORMED_PACKET,    // decode only: packet is corrupt

        };

        // input should be 253 bytes, output should be 256
        static std::optional<ERROR> encode(const std::vector<std::byte>& input, std::vector<std::byte>& output);

        // input should be 256, output should be 254
        static std::optional<ERROR> decode(const std::vector<std::byte>& input, std::vector<std::byte>& output);

};
