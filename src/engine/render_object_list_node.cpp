#include "engine/render_object.hpp"

#include "engine/allege.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/index_buffer.hpp"
#include "engine/log_function.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_submission.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t UNASSIGNED_SLOT = -1;
constexpr std::uint32_t VECTOR_COUNT_LIMIT = 0x10000;
constexpr std::uint32_t VECTORS_PER_BONE = 3;

struct BoneSlotLess {
    bool operator()(RenderObjectListBoneSlot const& left, RenderObjectListBoneSlot const& right) const {
        if (left.bone < right.bone) {
            return true;
        }
        if (left.bone != right.bone) {
            return false;
        }
        return left.slot < right.slot;
    }
};
}

RenderObjectListNode::RenderObjectListNode(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader) : enabled_stages(0xffff) {
    assign_layout(vertex_buffer, shader);
}

void RenderObjectListNode::assign_layout(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader) {
    entry.reset();
    enabled_stages = shader->setup.enabled_stages;
    entry = shader->find_or_create_vertex_input_layout(vertex_buffer, 0);
    has_depth_pass = has_flag(shader->setup.flags, ShaderFlag::depth_pass);
}

void RenderObjectListNode::set_triangle_range(IndexBuffer* buffer, std::int32_t first_index, std::int32_t count) {
    if (count < 1) {
        return;
    }
    triangle_indices = {.buffer = buffer,
                        .count = static_cast<std::uint32_t>(count),
                        .first = static_cast<std::uint32_t>(first_index)};
}

void RenderObjectListNode::set_strip_range(IndexBuffer* buffer, std::int32_t first_index, std::int32_t count) {
    if (count < 1) {
        return;
    }
    strip_indices = {.buffer = buffer,
                     .count = static_cast<std::uint32_t>(count),
                     .first = static_cast<std::uint32_t>(first_index)};
}

void RenderObjectListNode::assign_bone_table(std::vector<std::int32_t> const& bone_table) {
    std::uint64_t used = 0;
    for (auto const slot : bone_table) {
        if (slot != UNASSIGNED_SLOT) {
            ++used;
        }
    }
    bone_count = used;
    bone_slots.assign(used, {});
    auto* const slots = bone_slots.data();
    auto const table_count = bone_table.size();
    ASSERT(table_count <= INT32_MAX);
    std::uint64_t written = 0;
    for (std::size_t bone = 0; bone < bone_table.size(); ++bone) {
        if (bone_table[bone] != UNASSIGNED_SLOT) {
            slots[written] = {.bone = static_cast<std::int32_t>(bone), .slot = bone_table[bone]};
            ++written;
        }
    }
    std::sort(bone_slots.begin(), bone_slots.end(), BoneSlotLess{});
    log_verbose("%d bones used (%d)\n", static_cast<std::int32_t>(used), static_cast<std::int32_t>(table_count));
}

void RenderObjectListNode::submit(EntityParameters* parameters, std::uint32_t type) const {
    auto* const layout = entry.get();
    submit_strip_slice(layout, &strip_indices, parameters, type);
    submit_index_slice(layout, &triangle_indices, parameters, type);
}

void RenderObjectListNode::submit_with_bones(MovingMeshObject const* owner, std::uint32_t maximum_bone_count, std::uint32_t type) const {
    auto const* const mesh = owner->collision_geometry.get();
    if (bone_count == 0 || mesh == nullptr) {
        return;
    }
    ASSERT(bone_count <= maximum_bone_count);
    auto const maximum_vector_count = maximum_bone_count * VECTORS_PER_BONE;
    ASSERT(maximum_vector_count < VECTOR_COUNT_LIMIT);
    auto const mesh_bone_count = static_cast<std::uint32_t>(mesh->part_count);
    auto const parameters = take_entity_parameters(maximum_vector_count);
    auto const used_vector_count = static_cast<std::uint32_t>(bone_count) * VECTORS_PER_BONE;
    parameters->requested_count = static_cast<std::uint16_t>(used_vector_count);
    auto& values = parameters->values;
    for (std::uint64_t index = 0; index != bone_count; ++index) {
        auto const mesh_bone = bone_slots[index].bone;
        ASSERT(mesh_bone >= 0 && static_cast<std::uint32_t>(mesh_bone) < mesh_bone_count);
        auto const render_bone = bone_slots[index].slot;
        ASSERT(render_bone >= 0 && bone_count > static_cast<std::uint64_t>(static_cast<std::uint32_t>(render_bone)));
        auto const& bones = owner->bone_matrices;
        ASSERT(bones.size() > static_cast<std::uint32_t>(mesh_bone));
        auto const vector_offset = static_cast<std::uint32_t>(render_bone) * VECTORS_PER_BONE;
        ASSERT(static_cast<std::int32_t>(vector_offset + 2) < static_cast<std::int32_t>(used_vector_count));
        auto const& skin = bones[static_cast<std::uint32_t>(mesh_bone)].skin;
        for (std::uint32_t row = 0; row != VECTORS_PER_BONE; ++row) {
            auto const& source = skin.rows[row];
            values[vector_offset + row] = {.x = source[0], .y = source[1], .z = source[2], .w = source[3]};
        }
    }
    auto* const layout = entry.get();
    submit_strip_slice(layout, &strip_indices, parameters.get(), type);
    submit_index_slice(layout, &triangle_indices, parameters.get(), type);
}
}
