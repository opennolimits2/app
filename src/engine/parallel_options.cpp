#include "engine/parallel_options.hpp"

#include "engine/parallel.hpp"
#include "engine/scalar_math.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>

namespace engine {
namespace {
constexpr auto MAXIMUM_HELPERS = 15;
}

std::int32_t ParallelOptions::chunk_size(std::int32_t count) const {
    auto const pool = parallel_worker_count;
    auto const requested = thread_count;
    auto const available = pool + 1;
    auto const limited = available >= requested ? requested : available;
    auto const threads = requested >= 1 ? limited : available;
    return static_cast<std::int32_t>(std::ceil(static_cast<float>(count) / (static_cast<float>(threads) * 5.0f)));
}

std::int32_t ParallelOptions::clamped_helpers(std::uint32_t wanted) {
    auto const signed_wanted = static_cast<std::int32_t>(wanted);
    return signed_wanted < MAXIMUM_HELPERS ? signed_wanted : MAXIMUM_HELPERS;
}

std::uint32_t ParallelOptions::helper_limit() const {
    return static_cast<std::uint32_t>(thread_count > 0 ? thread_count - 1 : MAXIMUM_HELPERS);
}
}
