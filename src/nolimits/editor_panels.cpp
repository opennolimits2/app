#include "engine/gui/gui_pop_up_menu.hpp"
#include "nolimits/main.hpp"

#include <cmath>

namespace nolimits {
namespace {
constexpr auto WEIGHT_UPPER_LIMIT = 16.0;
constexpr auto WEIGHT_LOWER_LIMIT = 0x1p-12;

}

double limit_vertex_weight(double weight) {
    auto const limited = std::fmin(weight, WEIGHT_UPPER_LIMIT);
    return weight > WEIGHT_LOWER_LIMIT ? limited : WEIGHT_LOWER_LIMIT;
}

double vertex_weight_from_slider_value(double value) {
    return limit_vertex_weight(std::exp((value + (-0.7)) * 4.0));
}

double vertex_weight_slider_value(double weight) {
    auto const limited = std::fmin(weight, WEIGHT_UPPER_LIMIT);
    auto const clamped = weight > WEIGHT_LOWER_LIMIT ? limited : WEIGHT_LOWER_LIMIT;
    auto const scaled = std::log(clamped) * 0.25;
    return scaled + 0.7;
}

}
