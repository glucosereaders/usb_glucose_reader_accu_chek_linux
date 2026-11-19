module;

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <span>

export module helpers;

namespace printing {
    export inline void print_payload(std::span<const std::uint8_t> payload) {
        for (size_t i = 0; i < payload.size(); i++) {
            std::cout << "Byte[" << std::dec << i << "]: " << std::hex << std::uppercase << std::setw(2) <<
                    std::setfill('0')
                    << static_cast<int>(payload[i]) << std::dec << std::flush << '\n';
        }
    }

    export inline void print_payload_as_hexstring(std::span<const uint8_t> payload) {
        const std::ios_base::fmtflags original_flags = std::cout.flags();

        std::cout << std::hex << std::uppercase; // Force lowercase hex output
        for (const auto byte: payload) {
            std::cout << std::setfill('0') << std::setw(2) << static_cast<int>(byte) << ' ';
        }

        // Restore the stream formatting state and output a fresh newline
        std::cout.flags(original_flags);
        std::cout << '\n';
    }
}