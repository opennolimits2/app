#include "nolimits/material_texture_path.hpp"

#include "engine/bitmap_conversion.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "nolimits/material_cache.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nolimits {
namespace {
constexpr auto MAXIMUM_CHANNEL = 255.0F;

MaterialTexturePath begin_texture_path(std::uint32_t color, std::uint8_t surface_type, std::uint8_t wear_index, std::uint8_t texture_group) {
    MaterialTexturePath result;
    result.texture_group = texture_group;
    result.surface_type = surface_type;
    result.wear_index = wear_index;
    result.color = color;
    result.adjusted_color = 0xffffffff;
    return result;
}

}

void MaterialTexturePath::adjust_color() {
    adjusted_color = adjusted_texture_color(color, 1.0F, true);
}

std::uint32_t adjusted_texture_color(std::uint32_t color, float brightness, bool linear) {
    if (brightness == 1.0F) {
        return color;
    }
    float red;
    float green;
    float blue;
    if (linear) {
        auto const& table = engine::BitmapConversion::srgb_to_linear_table();
        red = table[color & 0xffU];
        green = table[(color >> 8) & 0xffU];
        blue = table[(color >> 16) & 0xffU];
    } else {
        red = static_cast<float>(color & 0xffU) / MAXIMUM_CHANNEL;
        green = static_cast<float>((color >> 8) & 0xffU) / MAXIMUM_CHANNEL;
        blue = static_cast<float>((color >> 16) & 0xffU) / MAXIMUM_CHANNEL;
    }
    auto const alpha = static_cast<float>(color >> 24) / MAXIMUM_CHANNEL;
    auto const scaled_red = red * brightness;
    auto const scaled_green = green * brightness;
    auto const scaled_blue = blue * brightness;
    std::uint32_t const red_byte = engine::BitmapConversion::linear_to_srgb_byte(scaled_red);
    std::uint32_t const green_byte = engine::BitmapConversion::linear_to_srgb_byte(scaled_green);
    std::uint32_t const blue_byte = engine::BitmapConversion::linear_to_srgb_byte(scaled_blue);
    auto const limited_alpha = std::fmin(alpha, 1.0F) * MAXIMUM_CHANNEL;
    auto const alpha_value = alpha > 0.0F ? limited_alpha : 0.0F;
    auto const rounding_offset = !(alpha_value >= 0.0F) ? -0.49999988f : 0.5F;
    auto const rounded_alpha = static_cast<std::int32_t>(alpha_value + rounding_offset);
    auto const alpha_byte = static_cast<std::uint32_t>(std::max(std::min(rounded_alpha, 255), 0));
    return red_byte | (green_byte << 8) | (blue_byte << 16) | (alpha_byte << 24);
}

void MaterialTexturePath::assign(MaterialTexturePath& source) {
    path.assign_moved(source.path);
    color = source.color;
    adjusted_color = source.adjusted_color;
    surface_type = source.surface_type;
    wear_index = source.wear_index;
    texture_group = source.texture_group;
}

MaterialTexturePath steel_spine_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 1);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/steel_spines/round_rusted");
        result.path.assign_moved(text);
        result.wear_index = 4;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/steel_spines/round_new");
        result.path.assign_moved(text);
        result.wear_index = 2;
    } else {
        engine::FilePath text("base:data/coaster/steel_spines/round_worn");
        result.path.assign_moved(text);
        result.wear_index = 3;
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath steel_box_spine_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 1);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/steel_spines/box_rusted");
        result.path.assign_moved(text);
        result.wear_index = 4;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/steel_spines/box_new");
        result.path.assign_moved(text);
        result.wear_index = 2;
    } else {
        engine::FilePath text("base:data/coaster/steel_spines/box_worn");
        result.path.assign_moved(text);
        result.wear_index = 3;
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath unpainted_tie_texture_path(WearType wear) {
    auto result = begin_texture_path(0xffffffff, 0, 0, 3);
    float brightness;
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/unpainted_ties/rusted");
        result.path.assign_moved(text);
        result.wear_index = 4;
        brightness = 0.97f;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/unpainted_ties/new");
        result.path.assign_moved(text);
        result.wear_index = 2;
        brightness = 0.985f;
    } else {
        engine::FilePath text("base:data/coaster/unpainted_ties/worn");
        result.path.assign_moved(text);
        brightness = 1.0F;
        result.wear_index = 3;
    }
    result.adjusted_color = adjusted_texture_color(result.color, brightness, true);
    return result;
}

MaterialTexturePath steel_x_rail_texture_path(WearType wear, std::int32_t striped, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 1);
    if (striped == 1) {
        if (wear == WearType::heavy) {
            engine::FilePath text("base:data/coaster/steel_rails/striped_rusted/x_rail");
            result.path.assign_moved(text);
            result.wear_index = 4;
        } else if (wear == WearType::light) {
            engine::FilePath text("base:data/coaster/steel_rails/striped_new/x_rail");
            result.path.assign_moved(text);
            result.wear_index = 2;
        } else {
            engine::FilePath text("base:data/coaster/steel_rails/striped_worn/x_rail");
            result.path.assign_moved(text);
            result.wear_index = 3;
        }
    } else if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/steel_rails/standard_rusted/x_rail");
        result.path.assign_moved(text);
        result.wear_index = 4;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/steel_rails/standard_new/x_rail");
        result.path.assign_moved(text);
        result.wear_index = 2;
    } else {
        engine::FilePath text("base:data/coaster/steel_rails/standard_worn/x_rail");
        result.path.assign_moved(text);
        result.wear_index = 3;
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath rollbob_rail_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 3);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coasterstyles/mi_rollbob/rails/rusted");
        result.path.assign_moved(text);
        result.wear_index = 4;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coasterstyles/mi_rollbob/rails/new");
        result.path.assign_moved(text);
        result.wear_index = 2;
    } else {
        engine::FilePath text("base:data/coasterstyles/mi_rollbob/rails/worn");
        result.path.assign_moved(text);
        result.wear_index = 3;
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath steel_rail_texture_path(WearType wear, std::int32_t striped, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 1);
    if (striped == 1) {
        if (wear == WearType::heavy) {
            engine::FilePath text("base:data/coaster/steel_rails/striped_rusted/rail");
            result.path.assign_moved(text);
            result.wear_index = 4;
        } else if (wear == WearType::light) {
            engine::FilePath text("base:data/coaster/steel_rails/striped_new/rail");
            result.path.assign_moved(text);
            result.wear_index = 2;
        } else {
            engine::FilePath text("base:data/coaster/steel_rails/striped_worn/rail");
            result.path.assign_moved(text);
            result.wear_index = 3;
        }
    } else if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/steel_rails/standard_rusted/rail");
        result.path.assign_moved(text);
        result.wear_index = 4;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/steel_rails/standard_new/rail");
        result.path.assign_moved(text);
        result.wear_index = 2;
    } else {
        engine::FilePath text("base:data/coaster/steel_rails/standard_worn/rail");
        result.path.assign_moved(text);
        result.wear_index = 3;
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath ironhorse_rail_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 7);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/rmc_ironhorse/heavyworn/rail");
        result.path.assign_moved(text);
        result.wear_index = 4;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/rmc_ironhorse/lightworn/rail");
        result.path.assign_moved(text);
        result.wear_index = 2;
    } else {
        engine::FilePath text("base:data/coaster/rmc_ironhorse/middleworn/rail");
        result.path.assign_moved(text);
        result.wear_index = 3;
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath wooden_rail_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0x05, 0x06, 1);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/wooden_rails/heavyworn/rail");
        result.path.assign_moved(text);
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/wooden_rails/lightworn/rail");
        result.path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/wooden_rails/middleworn/rail");
        result.path.assign_moved(text);
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath monorail_rail_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0x0e, 0x0e, 7);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/monorail/small/rail_new");
        result.path.assign_moved(text);
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/monorail/small/rail_new");
        result.path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/monorail/small/rail_new");
        result.path.assign_moved(text);
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath wooden_tie_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 5, 6, 1);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/wooden_ties/heavyworn");
        result.path.assign_moved(text);
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/wooden_ties/lightworn");
        result.path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/wooden_ties/middleworn");
        result.path.assign_moved(text);
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath wooden_catwalk_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 5, 6, 1);
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/wooden_catwalks/heavyworn");
        result.path.assign_moved(text);
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/wooden_catwalks/lightworn");
        result.path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/wooden_catwalks/middleworn");
        result.path.assign_moved(text);
    }
    result.adjust_color();
    return result;
}

MaterialTexturePath steel_tie_texture_path(WearType wear, std::uint32_t color) {
    auto result = begin_texture_path(color, 0, 0, 1);
    float brightness;
    if (wear == WearType::heavy) {
        engine::FilePath text("base:data/coaster/steel_ties/rusted");
        result.path.assign_moved(text);
        result.wear_index = 4;
        brightness = 0.97f;
    } else if (wear == WearType::light) {
        engine::FilePath text("base:data/coaster/steel_ties/new");
        result.path.assign_moved(text);
        result.wear_index = 2;
        brightness = 1.0F;
    } else {
        engine::FilePath text("base:data/coaster/steel_ties/worn");
        result.path.assign_moved(text);
        result.wear_index = 3;
        brightness = 0.985f;
    }
    result.adjusted_color = adjusted_texture_color(result.color, brightness, true);
    return result;
}

void MaterialTexturePath::bit_insert(std::uint32_t& value, std::uint32_t field, std::uint32_t position, std::uint32_t width) {
    auto const mask = ((1u << width) - 1u) << position;
    value = (value & ~mask) | ((field << position) & mask);
}
}
