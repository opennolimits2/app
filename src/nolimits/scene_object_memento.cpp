#include "nolimits/scene_object_memento.hpp"

#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
SceneObjectMemento::SceneObjectMemento(std::uint64_t index, bool selected, engine::Vector3<float> const* new_translation,
                                       engine::Vector3<float> const* new_scale, engine::Vector3<float> const* new_rotation,
                                       engine::Matrix4x3rm<float> const* new_local_transform, std::string const* new_name,
                                       bool new_keep_uniform_scale, bool new_dims_in_tunnel, bool new_locked, bool new_hidden,
                                       InstancePlacementMode new_placement_mode, std::array<std::uint32_t, 16> const& new_user_colors,
                                       std::array<std::uint8_t, 16> const& new_user_colors_enabled, ScriptParameterMap const* new_script_parameters,
                                       std::array<engine::FilePath, 16> const* new_user_texture_paths, std::int32_t new_reserved_value,
                                       std::uint64_t argument)
    : NLPickMemento(index, argument, selected),
      translation(*new_translation),
      scale(*new_scale),
      rotation(*new_rotation),
      local_transform(*new_local_transform),
      name(*new_name),
      script_parameters(*new_script_parameters),
      user_texture_paths(*new_user_texture_paths),
      user_colors(new_user_colors),
      user_colors_enabled(new_user_colors_enabled),
      reserved_value(new_reserved_value),
      placement_mode(new_placement_mode),
      keep_uniform_scale(new_keep_uniform_scale),
      dims_in_tunnel(new_dims_in_tunnel),
      locked(new_locked),
      hidden(new_hidden) {}
}
