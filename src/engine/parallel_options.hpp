#pragma once

#include "engine/parallel.hpp"
#include "engine/thread.hpp"

#include <cstdint>

namespace engine {
struct ParallelOptions {
    std::int32_t thread_count = 0;
    ThreadPriority priority = ThreadPriority::normal;
    void parallel_for(std::int32_t begin, std::int32_t end, ParallelRangeBody const& body) const;
    void parallel_for_chunked(std::int32_t begin, std::int32_t end, std::int32_t chunk, ParallelRangeBody const& body) const;
    void parallel_for_each(std::int32_t begin, std::int32_t end, ParallelIndexBody const& body) const;
    std::uint32_t helper_limit() const;
    std::int32_t chunk_size(std::int32_t count) const;

private:
    static std::int32_t clamped_helpers(std::uint32_t wanted);
    static void run_each_index(std::int32_t begin, std::int32_t end, ParallelIndexBody const& body);
};
}
