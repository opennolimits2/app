#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/instance_placement_mode.hpp"
#include "nolimits/pick_memento.hpp"
#include "nolimits/script_parameter_value.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
struct SceneObjectMemento : NLPickMemento {
    engine::Vector3<float> translation;
    engine::Vector3<float> scale;
    engine::Vector3<float> rotation;
    engine::Matrix4x3rm<float> local_transform;
    std::string name;
    ScriptParameterMap script_parameters;
    std::array<engine::FilePath, 16> user_texture_paths;
    std::array<std::uint32_t, 16> user_colors;
    std::array<std::uint8_t, 16> user_colors_enabled;
    std::int32_t reserved_value;
    InstancePlacementMode placement_mode;
    bool keep_uniform_scale;
    bool dims_in_tunnel;
    bool locked;
    bool hidden;

    SceneObjectMemento(std::uint64_t index, bool selected, engine::Vector3<float> const* new_translation, engine::Vector3<float> const* new_scale,
                       engine::Vector3<float> const* new_rotation, engine::Matrix4x3rm<float> const* new_local_transform, std::string const* new_name,
                       bool new_keep_uniform_scale, bool new_dims_in_tunnel, bool new_locked, bool new_hidden, InstancePlacementMode new_placement_mode,
                       std::array<std::uint32_t, 16> const& new_user_colors, std::array<std::uint8_t, 16> const& new_user_colors_enabled,
                       ScriptParameterMap const* new_script_parameters, std::array<engine::FilePath, 16> const* new_user_texture_paths,
                       std::int32_t new_reserved_value, std::uint64_t argument);
};

[[noreturn]] void report_wrong_memento_class();
}
