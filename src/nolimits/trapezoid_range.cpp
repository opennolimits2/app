#include "nolimits/trapezoid_range.hpp"

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace nolimits {
void TrapezoidRange::complete(bool inner_points_given, float minimum, float maximum) {
    if (inner_points_given) {
        std::sort(points.begin(), points.end());
    } else if (points[0] > points[3]) {
        std::swap(points[0], points[3]);
    }
    for (auto& point : points) {
        point = point <= minimum ? minimum : (point >= maximum ? maximum : point);
    }
    if (inner_points_given) {
        return;
    }
    auto const lower = points[0];
    auto const upper = points[3];
    points[1] = lower <= maximum ? lower * (1.0f - 1.0f / 3.0f) + upper * (1.0f / 3.0f) : minimum;
    points[2] = upper >= minimum ? lower * (1.0f - 2.0f / 3.0f) + upper * (2.0f / 3.0f) : maximum;
}

float TrapezoidRange::evaluate(float value) const {
    if (value < points[0] || value > points[3]) {
        return 0.0f;
    }
    if (value >= points[1] && value <= points[2]) {
        return 1.0f;
    }
    auto const rising = value <= points[1];
    auto const start = rising ? points[0] : points[2];
    auto const width = rising ? points[1] - points[0] : points[3] - points[2];
    if (width < 0x1p-22f) {
        return 1.0f;
    }
    auto const ratio = (value - start) / width;
    auto const weight = rising ? ratio : 1.0f - ratio;
    return weight > 0.0f ? std::fmin(weight, 1.0f) : 0.0f;
}

void TrapezoidRange::validate_effect(engine::gui::DataExchange* exchange, std::array<char const*, 4> const& fields) {
    if (exchange->direction != engine::gui::DataExchangeDirection::validate || exchange->window == nullptr) {
        return;
    }
    std::array<double, 4> values{};
    for (std::size_t index = 0; index != fields.size(); ++index) {
        exchange->window->get_view_numeric(fields[index], &values[index]);
    }
    std::array const reasons = {"B must be >= A", "C must be >= B", "D must be >= C"};
    for (std::size_t index = 1; index != fields.size(); ++index) {
        auto const view = engine::gui::find_view_to_validate(exchange, fields[index]);
        if (view == nullptr) {
            continue;
        }
        auto const ascending = values[index] >= values[index - 1];
        exchange->report_validation(view.get(), ascending, ascending ? "" : reasons[index - 1]);
    }
}
}
