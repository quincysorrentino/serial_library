#include "COBSEncode.h"
#include <cstddef>
#include <optional>

// Encode Method
std::optional<COBSEncode::ERROR> COBSEncode::encode(const std::vector<std::byte>& input, std::vector<std::byte>& output){
    // check input size
    if (input.empty() or input.size() > 254) {
        return COBSEncode::ERROR::INVALID_ARGUMENTS;
    }

    // clear output for caution
    output.clear();
    // one distance byte at the start and one end marker
    output.reserve(input.size() + 2);

    // where we will write the distance entry
    size_t distance_pos = 0;
    // distance to next 0x00
    size_t distance = 1;

    // placeholder for first distance byte
    output.push_back(std::byte{0x00});

    for (size_t i = 0; i < input.size(); i++){
        if (input[i] == std::byte{0x00} or distance == 255){
            output[distance_pos] = static_cast<std::byte>(distance);
            distance_pos = output.size();
            output.push_back(std::byte{0x00});
            distance = 1;

        } else {
            output.push_back(input[i]);
            distance++;
        }

    }

    // Write the final block's distance
    output[distance_pos] = static_cast<std::byte>(distance);

    // signals end of packet
    output.push_back(std::byte{0x00});

    return std::nullopt;
}

std::optional<COBSEncode::ERROR> COBSEncode::decode(const std::vector<std::byte>& input, std::vector<std::byte>& output){
    // check input size
    if (input.size() < 3 or input.size() > 256) {
        return COBSEncode::ERROR::INVALID_ARGUMENTS;
    }

    // last byte is the end of packet marker, not data
    if (input[input.size() - 1] != std::byte{0x00}) {
        return COBSEncode::ERROR::MALFORMED_PACKET;
    }

    // the decoded data is never longer than this
    output.resize(input.size() - 2);

    size_t out = 0;
    size_t i = 0;

    while (i < input.size() - 1){
        size_t distance = std::to_integer<size_t>(input[i]);

        // distance can't be 0 or point past the end of the packet
        if (distance == 0 or i + distance > input.size() - 1) {
            return COBSEncode::ERROR::MALFORMED_PACKET;
        }

        // Copy the next (distance - 1) non-zero bytes
        for (size_t j = i + 1; j < i + distance; j++){
            if (input[j] == std::byte{0x00}) {
                return COBSEncode::ERROR::MALFORMED_PACKET;
            }
            output[out++] = input[j];
        }
        i += distance;

        // A block ends in a zero unless it was full or the last one
        if (distance < 255 and i < input.size() - 1){
            output[out++] = std::byte{0x00};
        }

    }

    // shrink to the number of bytes actually decoded
    output.resize(out);

    return std::nullopt;
}
