#include "engine/corner_indices.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/model.hpp"
#include "engine/runtime_exception.hpp"

#include <array>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint64_t MAXIMUM_CORNER_COUNT = 0x7ffffffe;
}

std::uint64_t CornerIndices::index_or_add(std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth,
                                          std::int32_t fifth) {
    std::array<std::int32_t, 5> const key = {first, second, third, fourth, fifth};
    auto const found = lookup.find(key);
    if (found != lookup.end()) {
        return static_cast<std::uint32_t>(found->second);
    }
    std::uint64_t const count = lookup.size();
    if (count > MAXIMUM_CORNER_COUNT) {
        throw_runtime_exception("Too many points");
    }
    lookup.emplace(key, static_cast<std::int32_t>(count));
    return count;
}
}
