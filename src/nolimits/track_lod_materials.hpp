#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/wear_type.hpp"

#include <cstdint>
#include <memory>

namespace engine {

struct Texture;

}

namespace nolimits {

struct MaterialTexturePath;

engine::IntrusivePointer<engine::RefObject> cached_textured_material(void* material_cache, void* material_loader, std::uint8_t surface_type,
                                                             bool uses_color_map, std::uint32_t color, char const* first_texture,
                                                             char const* second_texture, char const* third_texture, char const* fourth_texture,
                                                             char const* fifth_texture, std::uint16_t const* flags, float parameter);

engine::IntrusivePointer<engine::RefObject> cached_colored_material(void* material_cache, void* material_loader, std::uint8_t wear_index,
                                                            std::uint32_t color, std::uint16_t const* flags);

engine::IntrusivePointer<engine::RefObject> cached_file_material(void* material_cache, void* material_loader,
                                                         std::shared_ptr<engine::Texture> const& fallback, MaterialTexturePath const* texture,
                                                         std::uint16_t const* flags);

engine::IntrusivePointer<engine::RefObject> cached_autometal_material(void* material_cache, void* material_loader, std::uint16_t const* flags);

engine::IntrusivePointer<engine::RefObject> cached_autometal_color_material(void* material_cache, void* material_loader, std::uint32_t color,
                                                                    std::uint16_t const* flags);

engine::IntrusivePointer<engine::RefObject> cached_unpainted_tie_material(void* material_cache, void* material_loader, std::uint16_t const* flags,
                                                                  WearType wear);

}
