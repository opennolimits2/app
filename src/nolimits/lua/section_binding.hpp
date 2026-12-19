#pragma once

#include <sol/sol.hpp>

#include <cstdint>

namespace nolimits {

struct NLCoaster;
enum class SectionNodeKey;

}

namespace nolimits::lua {

struct Section {
    NLCoaster* coaster = nullptr;
    std::uint32_t identifier = 0;

    void write_state(SectionNodeKey key) const;
    std::int32_t read_state(SectionNodeKey key, std::int32_t fallback) const;
};

void bind_section(sol::table types);

}
