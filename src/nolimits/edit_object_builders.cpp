#include "nolimits/edit_object.hpp"

#include "engine/color.hpp"
#include "nolimits/ride.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr engine::Vector3<float> EDIT_LIGHT_DIRECTION = {.x = 0.0f, .y = 0.76604444f, .z = 0.64278764f};
}

std::uint32_t lit_edit_color(std::uint32_t color, engine::Vector3<float> const* normal) {
    auto const y_product = normal->y * EDIT_LIGHT_DIRECTION.y;
    auto dot = normal->x * EDIT_LIGHT_DIRECTION.x + y_product;
    dot = normal->z * EDIT_LIGHT_DIRECTION.z + dot;
    auto const limited = std::fmin(dot, 1.0f);
    auto const intensity = dot > 0.0f ? limited : 0.0f;
    auto const red = color & 0xff;
    auto const green = (color >> 8) & 0xff;
    auto const blue = (color >> 16) & 0xff;
    auto const diffuse_red = intensity * static_cast<float>(static_cast<std::int32_t>((0xffffffffu & 0xff) * red));
    auto const diffuse_green = intensity * static_cast<float>(static_cast<std::int32_t>(((0xffffffffu >> 8) & 0xff) * green));
    auto const diffuse_blue = intensity * static_cast<float>(static_cast<std::int32_t>(((0xffffffffu >> 16) & 0xff) * blue));
    auto const ambient_red = static_cast<float>(static_cast<std::int32_t>((0xff939393u & 0xff) * red));
    auto const ambient_green = static_cast<float>(static_cast<std::int32_t>(((0xff939393u >> 8) & 0xff) * green));
    auto const ambient_blue = static_cast<float>(static_cast<std::int32_t>(((0xff939393u >> 16) & 0xff) * blue));
    auto const total_red = diffuse_red + ambient_red;
    auto const total_green = diffuse_green + ambient_green;
    auto const total_blue = diffuse_blue + ambient_blue;
    engine::PackedColor result;
    result.set_red_fraction(total_red * 0.000015378702f);
    result.set_green_fraction(total_green * 0.000015378702f);
    result.set_blue_fraction(total_blue * 0.000015378702f);
    result.set_alpha(0xff);
    return result.channels;
}
}
