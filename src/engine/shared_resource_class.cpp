#include "engine/shared_resource_class.hpp"

#include <atomic>
#include <cinttypes>
#include <cstdint>
#include <cstdio>

namespace engine {
namespace {
std::uint32_t shared_resource_class_counter = 0;
}

SharedResourceClass::SharedResourceClass() {
    auto const number = std::atomic_ref{shared_resource_class_counter}.fetch_add(1) + 1;
    std::snprintf(name.data(), name.size(), "/%" PRIu32 "/", number);
}
}
