#include "engine/engine_creation_parameters.hpp"

#include "engine/gui/gui_material_pass.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>

namespace engine {
namespace {
constexpr float QUARTER = 0.25f;
constexpr std::array<std::array<Vector2<float>, 4>, 5> SAMPLE_PATTERN_CORNER_QUADS = {{
    {{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}},
    {{{0.0f, 0.0f}, {0.5f, 0.0f}, {0.5f, 0.5f}, {0.0f, 0.5f}}},
    {{{0.0f, 0.5f}, {0.5f, 0.5f}, {0.5f, 1.0f}, {0.0f, 1.0f}}},
    {{{0.5f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.5f}, {0.5f, 0.5f}}},
    {{{0.5f, 0.5f}, {1.0f, 0.5f}, {1.0f, 1.0f}, {0.5f, 1.0f}}},
}};
constexpr std::size_t SHIFTED_QUAD_COUNT = 16;
}

void fill_sample_pattern_table() {
    auto& table = SamplePatternTable::instance();
    std::ranges::copy(SAMPLE_PATTERN_CORNER_QUADS, table.quads.begin());
    auto const& full_quad = table.quads[0];
    for (std::size_t group = 0; group < SHIFTED_QUAD_COUNT; ++group) {
        Vector2<float> const shift{QUARTER * static_cast<float>(group / 4), QUARTER * static_cast<float>(group % 4)};
        auto& shifted = table.quads[SAMPLE_PATTERN_CORNER_QUADS.size() + group];
        for (std::size_t corner = 0; corner < shifted.size(); ++corner) {
            auto const scaled_x = full_quad[corner].x * QUARTER;
            auto const scaled_y = full_quad[corner].y * QUARTER;
            shifted[corner] = {scaled_x + shift.x, scaled_y + shift.y};
        }
    }
}

bool accept_engine_creation_parameters(gui::GuiMaterialPass const*, JobState const*) {
    return true;
}

SamplePatternTable& SamplePatternTable::instance() {
    static SamplePatternTable table = {};
    return table;
}

std::shared_ptr<gui::GuiMaterialPass>& engine_shared_object() {
    static std::shared_ptr<gui::GuiMaterialPass> shared_object;
    return shared_object;
}
}
