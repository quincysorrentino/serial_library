#include <cstddef>
#include <optional>
#include <vector>


class COBSEncode {
    public:
        enum class ERROR {
            INVALID_ARGUMENTS,   // wrong vector size
            MALFORMED_PACKET,    // decode only: packet is corrupt

        };

        // input requires vector of size 254, output requires vector of size 256
        static std::optional<ERROR> encode(const std::vector<std::byte>& input, std::vector<std::byte>& output);
        
        // input requires vector of size 256, output requires vecotr of size 254
        static std::optional<ERROR> decode(const std::vector<std::byte>& input, std::vector<std::byte>& output);

};
