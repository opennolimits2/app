#include "engine/standard_mesh.hpp"

#include "engine/foot_step_sound_setup.hpp"
#include "engine/intrusive_pointer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace engine {
void MeshAttribute::initialize(MeshAttributeType new_type, std::int32_t new_attribute, std::int32_t new_count) {
    values = {};
    type = MeshAttributeType::none;
    attribute = -1;
    count = 0;
    if (!valid_mesh_attribute_type(new_type)) {
        return;
    }
    attribute = new_attribute;
    count = new_count;
    type = new_type;
    if (new_count < 1) {
        return;
    }
    values.resize(static_cast<std::size_t>(static_cast<std::uint32_t>(new_count)) * mesh_attribute_element_size(new_type));
}

void MeshAttribute::resize(std::int32_t new_count) {
    if (count == new_count) {
        return;
    }
    if (!valid_mesh_attribute_type(type)) {
        return;
    }
    values.resize(new_count >= 1 ? static_cast<std::size_t>(static_cast<std::uint32_t>(new_count)) * mesh_attribute_element_size(type) : 0);
    count = new_count;
}
}
