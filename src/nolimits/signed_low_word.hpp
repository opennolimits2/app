#pragma once

#include <cstdint>

namespace nolimits {

inline std::int64_t signed_low_word(std::uint64_t value) {
    return static_cast<std::int64_t>(static_cast<std::int32_t>(value));
}

}
