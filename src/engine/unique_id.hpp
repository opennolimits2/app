#pragma once

#include <cstdint>
#include <vector>

namespace engine {
struct UniqueId {
    std::int32_t value = 0;

    UniqueId();
    UniqueId(UniqueId const&) = delete;
    UniqueId& operator=(UniqueId const&) = delete;
    ~UniqueId();
};
}
