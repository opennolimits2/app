#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/wear_type.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct Texture;
}

namespace nolimits {

struct MaterialTexturePath {
    engine::FilePath path;
    std::uint32_t color = 0xffffffff;
    std::uint32_t adjusted_color = 0xffffffff;
    std::uint8_t surface_type = 0;
    std::uint8_t wear_index = 0;
    std::uint8_t texture_group = 0;

    void adjust_color();
    void assign(MaterialTexturePath& source);
    engine::IntrusivePointer<engine::RefObject> loaded_file_material(void* material_loader, std::shared_ptr<engine::Texture> fallback,
                                                                 std::uint32_t const& options, std::uint16_t const& flags) const;

private:
    static void bit_insert(std::uint32_t& value, std::uint32_t field, std::uint32_t position, std::uint32_t width);
};

MaterialTexturePath steel_spine_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath steel_box_spine_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath unpainted_tie_texture_path(WearType wear);
MaterialTexturePath steel_x_rail_texture_path(WearType wear, std::int32_t striped, std::uint32_t color);
MaterialTexturePath rollbob_rail_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath steel_rail_texture_path(WearType wear, std::int32_t striped, std::uint32_t color);
MaterialTexturePath ironhorse_rail_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath wooden_rail_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath monorail_rail_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath wooden_tie_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath wooden_catwalk_texture_path(WearType wear, std::uint32_t color);
MaterialTexturePath steel_tie_texture_path(WearType wear, std::uint32_t color);

std::uint32_t adjusted_texture_color(std::uint32_t color, float brightness, bool linear);

}
