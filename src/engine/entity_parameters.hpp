#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct EntityParameters : RefObject {
    EntityParameters(std::uint16_t count, bool from_pool);
    bool release_reference();
    void add_item_references(std::int32_t count);
    bool queued();
    Matrix4x4<float> skin_matrix(Vector4<float> const& weights) const;
    static void resize_shader_parameter_block(IntrusivePointer<EntityParameters>& block, std::uint32_t count);

    std::vector<Vector4<float>> values;
    std::uint16_t requested_count = 0;
    bool pooled = false;

private:
    void release() override;
};

std::array<std::vector<std::unique_ptr<EntityParameters>>, 2>& entity_parameters_free_lists();
IntrusivePointer<EntityParameters> take_entity_parameters(std::uint32_t count);

}
