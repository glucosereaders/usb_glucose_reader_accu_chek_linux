module;

#include <cstdint>

export module result_handling;

export enum class Result : std::uint8_t {
    OK,
    ERROR,
    NO_DATA_READ,
};

