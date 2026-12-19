#pragma once

#include "engine/entity.hpp"
#include "nolimits/support_handle_type.hpp"

#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct SupportHandle {
    SupportHandleType type = SupportHandleType::none;
    std::int32_t index = 0;
    std::int32_t sub_index = 0;
    std::int32_t rail_index = 0;

    std::string text() const;
};
}
