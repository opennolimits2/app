#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {

struct CoasterStyleSettings;

engine::FilePath car_texture_file_name(std::int32_t number);

void mark_material_unlit(engine::Material* material);

bool is_automatic_material_name(std::string const& name);

void style_texture_material(engine::IntrusivePointer<engine::RefObject>* output, engine::JobState* context, std::uint8_t option, std::uint32_t index,
                            CoasterStyleSettings const* settings, std::uint32_t color, std::uint16_t* flags);

}
