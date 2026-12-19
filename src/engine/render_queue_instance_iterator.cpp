#include "engine/render_queue_instance_iterator.hpp"

#include "engine/allege.hpp"
#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/scene_matrix_state.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace engine {
RenderQueueInstanceIterator::RenderQueueInstanceIterator(RenderQueue const& queue)
    : block(queue.entity_blocks.begin()), blocks_end(queue.entity_blocks.end()) {
    if (block == blocks_end) {
        return;
    }
    auto const& first = **block;
    current = first.entities.data();
    end = current + first.count;
}

GameObject const* RenderQueueInstanceIterator::next_instance() {
    if (current >= end) {
        do {
            ASSERT(this->block != blocks_end);
            ++this->block;
            ASSERT(this->block != blocks_end);
        } while (static_cast<std::int64_t>((*this->block)->count) <= 0);
        auto const& next_block = **this->block;
        current = next_block.entities.data();
        end = current + next_block.count;
    }
    auto const* object = *current;
    ASSERT(object != nullptr);
    ++current;
    return object;
}

void RenderQueueInstanceIterator::write_world(GameObject const* object, float* values) {
    std::size_t index = 0;
    for (auto const& row : object->world.rows) {
        for (auto const value : row) {
            values[index++] = value;
        }
    }
}

void RenderQueueInstanceIterator::write_inverse_world(GameObject const* object, float* values) {
    if (!object->inverse_world_valid.load(std::memory_order_acquire)) {
        object->update_inverse_world();
    }
    auto const& inverse = object->inverse_world.rows;
    values[12] = inverse[0][0];
    values[13] = inverse[1][0];
    values[14] = inverse[2][0];
    values[15] = object->sky_light_factor;
    values[16] = inverse[0][1];
    values[17] = inverse[1][1];
    values[18] = inverse[2][1];
    values[19] = 0;
    values[20] = inverse[0][2];
    values[21] = inverse[1][2];
    values[22] = inverse[2][2];
    values[23] = 0;
}

void RenderQueueInstanceIterator::write_fade(GameObject const* object, float* values, bool faded) {
    if (faded) {
        Vector4<float> fade;
        object_fade_environment(object, &fade);
        values[12] = fade.x;
        values[13] = fade.y;
        values[14] = fade.z;
    } else {
        values[12] = 0;
        values[13] = 0;
        values[14] = 0;
    }
    values[15] = object->sky_light_factor;
}

void RenderQueueInstanceIterator::fill_instance_attributes(ShaderFlag shader_flags, void* data, std::uint64_t count) {
    auto cursor = *this;
    auto* values = static_cast<float*>(data);
    auto remaining = static_cast<std::int32_t>(count);
    if (has_flag(shader_flags, ShaderFlag::camera_relative_instances)) {
        MatrixState::current() = &MatrixState::object();
        if (remaining < 1) {
            MatrixState::current() = &SceneMatrixState::instance().matrices;
        } else {
            auto const faded = has_flag(shader_flags, ShaderFlag::faded_instances);
            auto* camera_values = values;
            auto camera_count = remaining;
            do {
                auto const* object = cursor.next_instance();
                write_world(object, camera_values);
                write_fade(object, camera_values, faded);
                MatrixState::object().valid_bits = {};
                MatrixState::object().camera_relative = has_flag(object->flags, GameObjectFlag::uniform_scale);
                convert_to_matrix4x4<float, float>(object->world, MatrixState::object().model);
                std::array<Vector4<float>, 2> axes;
                billboard_axes_environment(object, axes);
                std::size_t index = 16;
                for (auto const& axis : axes) {
                    camera_values[index++] = axis.x;
                    camera_values[index++] = axis.y;
                    camera_values[index++] = axis.z;
                    camera_values[index++] = axis.w;
                }
                camera_values += INSTANCE_ATTRIBUTE_FLOATS;
            } while (--camera_count > 0);
        }
        if (remaining < 1) {
            return;
        }
        *this = cursor;
        MatrixState::current() = &SceneMatrixState::instance().matrices;
        return;
    }
    if (remaining > 0) {
        auto const with_inverse = !has_flag(shader_flags, ShaderFlag::no_inverse_matrix);
        auto const faded = has_flag(shader_flags, ShaderFlag::faded_instances);
        do {
            auto const* object = cursor.next_instance();
            write_world(object, values);
            if (with_inverse) {
                write_inverse_world(object, values);
            } else {
                write_fade(object, values, faded);
            }
            values += INSTANCE_ATTRIBUTE_FLOATS;
        } while (--remaining > 0);
    }
    *this = cursor;
}
}
