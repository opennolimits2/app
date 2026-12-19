#pragma once

#include <cstddef>
#include <cstdint>

namespace engine::tri_list_opt {
struct TriListAdapter {
    virtual ~TriListAdapter() = default;
    virtual std::int32_t index(std::size_t triangle, std::int32_t corner) const = 0;
    virtual void set_index(std::size_t triangle, std::int32_t corner, std::int32_t vertex) = 0;
};
}
