#pragma once

#include <array>

namespace engine::gui {
struct DataExchange;
}

namespace nolimits {
struct TrapezoidRange {
    std::array<float, 4> points{};

    void complete(bool inner_points_given, float minimum, float maximum);
    float evaluate(float value) const;
    static void validate_effect(engine::gui::DataExchange* exchange, std::array<char const*, 4> const& fields);
};
}
