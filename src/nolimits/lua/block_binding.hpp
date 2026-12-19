#pragma once

#include <sol/sol.hpp>

#include <cstdint>

namespace nolimits {

struct BlockNode;
struct NLCoaster;

}

namespace nolimits::lua {

struct Block {
    NLCoaster* coaster = nullptr;
    std::uint32_t section = 0;

    bool operator==(Block const&) const = default;
    BlockNode* node() const;
    BlockNode* scripted_node() const;
};

void bind_block(sol::table types);

}
