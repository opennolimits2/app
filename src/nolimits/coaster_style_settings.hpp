#pragma once

#include "engine/file_path.hpp"
#include "engine/shared_resource_key.hpp"
#include "nolimits/wear_type.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

struct CarSetup;

struct StylePathEntry {
    engine::FilePath path;
    std::int32_t index;
};

struct CoasterStyleSettings {
    std::string text;
    engine::FilePath path;
    std::vector<StylePathEntry> entries;
    std::uint32_t car_color;
    std::uint32_t seat_color;
    std::uint32_t harness_color;
    std::uint32_t gear_color;
    std::uint32_t chassis_color;
    std::uint32_t accent_color;
    std::uint32_t second_accent_color;
    std::uint32_t nylon_color;
    std::uint32_t second_wheel_color;
    std::uint32_t floor_color;
    std::uint32_t color_set_mask;
    std::uint32_t wireframe_color;
    std::uint32_t rail_color;
    std::uint32_t tie_color;
    std::uint32_t main_color;
    std::uint32_t support_color;
    std::uint32_t tunnel_color;
    std::uint32_t handrails_color;
    std::uint32_t catwalk_color;
    std::uint32_t internal_color;
    std::uint32_t light_color;
    std::int32_t spine_color_scheme;
    bool no_paint;
    bool no_paint_metal;
    WearType wear_type;
    std::uint8_t rail_type;

    CoasterStyleSettings();
    void assign(CoasterStyleSettings const& source);
    void reset();
    bool equals(CoasterStyleSettings const& other) const;
    bool cores_equal(CoasterStyleSettings const& other) const;
    void apply_car_colors(CarSetup const& setup);
    void serialize(engine::SharedResourceKey& payload, bool with_entries) const;
    void assign_defaults();
};

}
