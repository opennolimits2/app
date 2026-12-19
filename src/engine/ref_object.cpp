#include "engine/ref_object.hpp"

#include "engine/allege.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>

namespace engine {
RefObject::~RefObject() = default;

void RefObject::retain() {
    auto previous = std::atomic_ref{reference_count}.fetch_add(1, std::memory_order_relaxed);
    if (previous == std::numeric_limits<std::int32_t>::max()) {
        Tools::intern_error("Too many retainings");
    }
}

void RefObject::release() {
    auto previous = std::atomic_ref{reference_count}.fetch_sub(1, std::memory_order_acq_rel);
    if (previous == 1) {
        delete this;
    }
}

std::int32_t RefObject::release_counting() {
    auto remaining = std::atomic_ref{reference_count}.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (remaining == 0) {
        delete this;
    }
    return remaining;
}
}
