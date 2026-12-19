#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/textured_material_request.hpp"

#include <cstdint>
#include <memory>
#include <typeinfo>

namespace engine {

struct JobState;
struct ShaderProgram;
struct Texture;

}

namespace nolimits {

engine::IntrusivePointer<engine::Material> colored_material(void* unused_owner, std::uint32_t index, std::uint32_t color);

engine::IntrusivePointer<engine::Material> flagged_colored_material(void* unused_owner, std::uint32_t index, std::uint32_t color,
                                                            std::uint16_t const* flags);

void apply_material_option_flags(engine::Material& material, std::uint16_t options);

void assign_material_foot_step_sounds(engine::Material& material, engine::FilePath const& directory, char const* file_pattern);

bool find_material_texture_with_extension(engine::JobState& job, engine::FilePath const& base_path, char const* map_name, char const* suffix,
                                          bool directory_layout, bool numbered_variants, bool generate_missing, char const* extension,
                                          engine::FilePath& found_path);


engine::IntrusivePointer<engine::RefObject> textured_material(void* material_loader, std::uint32_t surface_type, TexturedMaterialRequest& request,
                                                      std::shared_ptr<engine::Texture> fallback);

std::shared_ptr<engine::ShaderProgram> load_shader_program(void* material_loader, engine::FilePath const& path, bool extended_options);

std::shared_ptr<engine::ShaderProgram> load_nl2_material_shader_program(engine::JobState& job, engine::FilePath const& path, bool extended_options);


}
