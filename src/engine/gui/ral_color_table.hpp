#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::gui {
struct RalColor {
    std::int32_t code = 0;
    std::string name;
    std::uint32_t color = 0;
};

struct RalColorTable {
    std::vector<RalColor> colors;

    bool load(JobState& job);
    RalColor const* find_by_color(std::uint32_t color) const;
    RalColor const* find_by_code(std::int32_t code) const;
    static RalColorTable* instance(JobState& job);
};
}
