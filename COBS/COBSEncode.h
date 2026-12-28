#include <cstddef>
#include <optional>
#include <vector>


class COBSEncode {
    public:
        enum class ERROR {
            INVALID_ARGUMENTS,   // wrong vector size
            MALFORMED_PACKET,    // decode only: packet is corrupt

        };

        // input requires 1 to 254 bytes, output is resized to input size + 2
        static std::optional<ERROR> encode(const std::vector<std::byte>& input, std::vector<std::byte>& output);

        // input requires 3 to 256 bytes including the 0x00 end marker, output is resized to fit the data
        // don't use output if an error is returned
        static std::optional<ERROR> decode(const std::vector<std::byte>& input, std::vector<std::byte>& output);

};
