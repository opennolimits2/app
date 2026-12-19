#include "engine/vulkan/vulkan_uniform_state.hpp"

#include "engine/allege.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/renderer.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shadow.hpp"
#include "engine/vulkan/vulkan_render_program.hpp"

#include <algorithm>
#include <cstring>

namespace engine::vulkan {

VulkanUniformState::VulkanUniformState() {
    for (auto& values : environment) {
        values.resize(ENVIRONMENT_VECTORS);
    }
}

void VulkanUniformState::invalidate() {
    descriptor_set = VK_NULL_HANDLE;
    offsets = {};
    dirty = {true, true, true, true};
    uploaded_vectors = {};
    range_data = nullptr;
    range_used_vectors = 0;
    for (auto& ranged_stage : ranged) {
        ranged_stage.copied_vectors = 0;
    }
    bases_pushed = false;
}

void VulkanUniformState::update_state_block(VulkanRenderProgram const& program) {
    using lowlevelshader::ProgramParameterBinding;
    if (program.state_matrix_request != MatrixStateBit{}) {
        auto request = program.state_matrix_request;
        update_matrix_state(request);
    }
    for (auto const& parameter : program.state_parameters) {
        switch (parameter.state) {
        case ProgramParameterBinding::matrix_projection:
            store_state(state_block.projection, proj_state());
            break;
        case ProgramParameterBinding::matrix_view_projection:
            store_state(state_block.view_projection, view_proj_state());
            break;
        case ProgramParameterBinding::matrix_previous_frame_view_projection:
            store_state(state_block.previous_frame_view_projection, SceneMatrixState::instance().previous_view_projection_transposed.columns);
            break;
        case ProgramParameterBinding::matrix_view:
            store_state(state_block.view, SceneMatrixState::instance().view_state);
            break;
        case ProgramParameterBinding::eye_to_world3:
            store_state_bytes(state_block.eye_to_world.data(), inverse_model_view_transposed_environment(), sizeof(state_block.eye_to_world));
            break;
        case ProgramParameterBinding::light_position:
            store_state(state_block.light_position, light_position_state());
            break;
        case ProgramParameterBinding::clip_plane:
            store_state(state_block.clip_plane, clip_plane_state());
            break;
        case ProgramParameterBinding::ndc_to_window_coordinate_conversion:
            if (screen_texture_parameters_dirty) {
                update_screen_texture_parameters();
            }
            store_state(state_block.ndc_to_window_coordinates, ScreenTextureParameters::instance().half_size_and_center);
            break;
        case ProgramParameterBinding::shadow_matrices:
            store_state(state_block.shadow_matrices, shadow_matrices_state());
            break;
        case ProgramParameterBinding::shadow_consts:
            store_state(state_block.shadow_consts, shadow_consts_state());
            break;
        case ProgramParameterBinding::shadow_hq_offsets:
            store_state_bytes(state_block.shadow_hq_offsets.data(), shadow_sample_offsets_constant.data(), sizeof(state_block.shadow_hq_offsets));
            break;
        case ProgramParameterBinding::view_world_position:
            store_state(state_block.view_world_position, view_world_pos_state());
            break;
        case ProgramParameterBinding::user_vector: {
            auto const* const values = program_environment_parameters();
            auto const first = static_cast<std::size_t>(parameter.register_index);
            auto const count = std::min<std::size_t>(parameter.register_count, state_block.user_global.size() - std::min(first, state_block.user_global.size()));
            store_state_bytes(state_block.user_global.data() + first, values + first, count * sizeof(Vector4<float>));
            break;
        }
        default:
            log_error("Internal error: unknown static state binding: %d\n", static_cast<int>(parameter.state));
            Tools::intern_error("unknown static state binding in setGlobalStateParams");
        }
    }
}

void VulkanUniformState::store_state_bytes(void* field, void const* value, std::size_t bytes) {
    if (std::memcmp(field, value, bytes) == 0) {
        return;
    }
    std::memcpy(field, value, bytes);
    dirty[0] = true;
}

void VulkanUniformState::write_item(UniformArrayItem const& item, Vector4<float>* values, float fade) {
    using lowlevelshader::ProgramParameterBinding;
    auto* const destination = values + item.destination;
    auto const* const matrices = MatrixState::current();
    auto const scaled_sky_color = [fade](Vector4<float>& cache, Vector3<float> const& color) {
        if (cache.w != fade) {
            cache = {.x = color.x * fade, .y = color.y * fade, .z = color.z * fade, .w = fade};
        }
        return cache;
    };
    switch (item.type) {
    case ProgramParameterBinding::matrix_model_view_projection: {
        Matrix4x4<float> transposed;
        transpose_matrix4x4(matrices->view_projection, transposed);
        std::ranges::copy(transposed.columns, destination);
        break;
    }
    case ProgramParameterBinding::matrix_model_view: {
        Matrix4x4<float> transposed;
        transpose_matrix4x4(matrices->model_view, transposed);
        std::ranges::copy(transposed.columns, destination);
        break;
    }
    case ProgramParameterBinding::matrix_model_view_row: {
        auto const& columns = matrices->model_view.columns;
        *destination = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
        break;
    }
    case ProgramParameterBinding::matrix_model_view_inverse:
        std::ranges::copy(matrices->inverse_model_view_transposed.columns, destination);
        break;
    case ProgramParameterBinding::matrix_inverse_transpose:
        std::ranges::copy(matrices->inverse_model_view.columns, destination);
        break;
    case ProgramParameterBinding::matrix_model_view_inverse_transpose_row:
        *destination = matrices->inverse_model_view.columns[3];
        break;
    case ProgramParameterBinding::light_diffuse:
        *destination = scaled_sky_color(scaled_sky_color_gain(), sky_lighting().color_gain);
        break;
    case ProgramParameterBinding::light_ambient:
        *destination = scaled_sky_color(scaled_sky_color_base(), sky_lighting().color_base);
        break;
    case ProgramParameterBinding::material_color:
        *destination = light_direction;
        break;
    case ProgramParameterBinding::material_workflow:
        *destination = light_color;
        break;
    case ProgramParameterBinding::shadow_current_light_matrix:
        std::ranges::copy(current_lights()[0]->transformation.columns, destination);
        break;
    case ProgramParameterBinding::shadow_current_light_hq_offsets:
        std::memcpy(static_cast<void*>(destination), soft_shadow_offsets(), 4 * sizeof(Vector4<float>));
        break;
    case ProgramParameterBinding::ambient_mask: {
        auto const& mip = reflection_cube_map_mip_parameters();
        *destination = {.x = fade, .y = mip.x, .z = mip.y, .w = 0};
        break;
    }
    default:
        log_error("Internal error: unknown state binding in setLocalStateParams: %d\n", static_cast<int>(item.type));
        Tools::intern_error("unknown state binding in setLocalStateParams");
    }
}

void VulkanUniformState::mark_environment_written(std::uint32_t array) {
    ASSERT_VECTOR_INDEX(array, environment.size());
    dirty[array + 1] = true;
    ranged[array].written = true;
}

void VulkanUniformState::write_group(UniformArrayGroup const& group, GameObject const* object, float fade) {
    if (group.items.empty() && group.states.empty()) {
        return;
    }
    auto* const values = environment[group.array].data();
    for (auto const& item : group.items) {
        write_item(item, values, fade);
    }
    for (auto const& state : group.states) {
        std::int32_t count = 0;
        auto const* const source = program_environment_state(static_cast<std::int32_t>(state.state), state.parameters, object, &count);
        if (count >= 1) {
            auto const available = static_cast<std::int32_t>(ENVIRONMENT_VECTORS) - state.destination;
            std::memcpy(static_cast<void*>(values + state.destination), source, static_cast<std::size_t>(std::min(count, available)) * sizeof(Vector4<float>));
        }
    }
    mark_environment_written(group.array);
}

void VulkanUniformState::write_entity_parameters(EntityParametersCommand const& command, RenderQueue const* queue) {
    auto const* const source = queue->entity_parameters.get();
    if (source == nullptr) {
        leveled_log()(LogLevel::warning, "%s\n", "Missing queue params");
        return;
    }
    auto const end = std::uint64_t{command.first} + command.count;
    if (end > source->values.size()) {
        log_warning("Not enough queue params (%d / %d)\n", static_cast<int>(source->values.size()), static_cast<int>(end));
        return;
    }
    auto count = std::uint64_t{command.count};
    if (source->requested_count < end) {
        count = std::uint64_t{source->requested_count} - command.first;
    }
    auto& shadow = environment[command.array];
    for (std::uint64_t index = 0; index < count; ++index) {
        shadow[static_cast<std::size_t>(command.destination) + index] = source->values[command.first + index];
    }
    mark_environment_written(command.array);
}

void VulkanUniformState::write_fade(FadeCommand const& command, RenderQueue const* queue) {
    if (queue->packed_fade != packed_fade_value) {
        set_packed_fade_parameters(queue->packed_fade);
    }
    environment[command.array][static_cast<std::size_t>(command.destination)] = fade_uniform();
    mark_environment_written(command.array);
}

void VulkanUniformState::apply_light(LightCommand const& command) {
    light_direction.x = command.direction.x;
    light_direction.y = command.direction.y;
    light_direction.z = command.direction.z;
    light_color = command.color;
}

void VulkanUniformState::apply_sun_light(SunLightCommand const& command) {
    update_sun_light_colors();
    light_direction.x = command.direction.x;
    light_direction.y = command.direction.y;
    light_direction.z = command.direction.z;
}

std::uint32_t VulkanUniformState::environment_range_demand(VulkanRenderProgram const& program) const {
    std::uint32_t demand = 0;
    for (auto const& stage : program.stages) {
        demand += stage.environment_range ? static_cast<std::uint32_t>(stage.vector_count) : 0u;
    }
    return demand;
}

bool VulkanUniformState::needs_upload(std::size_t block, VulkanRenderProgram const& program) const {
    if (block == ENVIRONMENT_RANGE_BLOCK) {
        auto const demand = environment_range_demand(program);
        return demand != 0 && (dirty[block] || descriptor_set == VK_NULL_HANDLE || range_data == nullptr || range_used_vectors + demand > range_capacity_vectors);
    }
    if (block != 0 && program.stages[block - 1].environment_range) {
        return false;
    }
    if (dirty[block] || descriptor_set == VK_NULL_HANDLE) {
        return true;
    }
    if (block == 0) {
        return false;
    }
    return program.stages[block - 1].vector_count > uploaded_vectors[block - 1];
}

std::size_t VulkanUniformState::block_bytes(std::size_t block, VulkanRenderProgram const& program) const {
    if (block == 0) {
        return sizeof(VulkanStateBlock);
    }
    auto const vectors = std::clamp<std::int32_t>(program.stages[block - 1].vector_count, 1, static_cast<std::int32_t>(ENVIRONMENT_VECTORS));
    return static_cast<std::size_t>(vectors) * sizeof(Vector4<float>);
}

std::byte const* VulkanUniformState::block_data(std::size_t block) const {
    if (block == 0) {
        return reinterpret_cast<std::byte const*>(&state_block);
    }
    return reinterpret_cast<std::byte const*>(environment[block - 1].data());
}

bool VulkanUniformState::blocks_current(VulkanRenderProgram const& program) const {
    if (descriptor_set == VK_NULL_HANDLE || dirty[0]) {
        return false;
    }
    std::uint32_t range_demand = 0;
    for (std::size_t stage = 0; stage < program.stages.size(); ++stage) {
        auto const& program_stage = program.stages[stage];
        if (program_stage.environment_range) {
            range_demand +=static_cast<std::uint32_t>(program_stage.vector_count);
        } else if (dirty[stage + 1] || program_stage.vector_count > uploaded_vectors[stage]) {
            return false;
        }
    }
    return range_demand == 0 || (!dirty[ENVIRONMENT_RANGE_BLOCK] && range_data != nullptr && range_used_vectors + range_demand <= range_capacity_vectors);
}

bool VulkanUniformState::upload(VulkanFrameRing& ring, VulkanRenderProgram const& program) {
    if (blocks_current(program)) {
        return copy_to_environment_range(program);
    }
    std::size_t block = 0;
    while (block < BLOCK_COUNT) {
        if (!needs_upload(block, program)) {
            ++block;
            continue;
        }
        auto const bytes = block == ENVIRONMENT_RANGE_BLOCK ? ring.environment_range_bytes() : block_bytes(block, program);
        auto const allocation = ring.allocate(bytes);
        if (!allocation.has_value()) {
            return false;
        }
        auto restart = false;
        if (allocation->descriptor_set != descriptor_set) {
            restart = descriptor_set != VK_NULL_HANDLE || block != 0;
            descriptor_set = allocation->descriptor_set;
            if (restart) {
                offsets = {};
                dirty = {true, true, true, true};
                uploaded_vectors = {};
                range_data = nullptr;
            }
        }
        offsets[block] = static_cast<std::uint32_t>(allocation->offset);
        dirty[block] = false;
        if (block == ENVIRONMENT_RANGE_BLOCK) {
            start_environment_range(allocation->data, bytes);
        } else {
            std::memcpy(allocation->data, block_data(block), bytes);
            if (block != 0) {
                uploaded_vectors[block - 1] = static_cast<std::int32_t>(bytes / sizeof(Vector4<float>));
            }
        }
        block = restart ? 0 : block + 1;
    }
    return copy_to_environment_range(program);
}

void VulkanUniformState::start_environment_range(std::byte* data, VkDeviceSize bytes) {
    range_data = data;
    range_used_vectors = 0;
    range_capacity_vectors = static_cast<std::uint32_t>(bytes / sizeof(Vector4<float>));
    ASSERT(range_capacity_vectors <= 1u << FRAGMENT_BASE_SHIFT);
    for (auto& ranged_stage : ranged) {
        ranged_stage.copied_vectors = 0;
    }
}

bool VulkanUniformState::copy_to_environment_range(VulkanRenderProgram const& program) {
    for (std::size_t stage = 0; stage < ranged.size(); ++stage) {
        auto const& program_stage = program.stages[stage];
        auto& ranged_stage = ranged[stage];
        if (!program_stage.environment_range || (!ranged_stage.written && ranged_stage.copied_vectors >= program_stage.vector_count)) {
            continue;
        }
        if (range_data == nullptr) {
            return false;
        }
        auto const vectors = static_cast<std::uint32_t>(program_stage.vector_count);
        ASSERT(range_used_vectors + vectors <= range_capacity_vectors);
        std::memcpy(range_data + std::size_t{range_used_vectors} * sizeof(Vector4<float>), environment[stage].data(), vectors * sizeof(Vector4<float>));
        ranged_stage = {.base = range_used_vectors, .copied_vectors = program_stage.vector_count, .written = false};
        range_used_vectors += vectors;
    }
    return true;
}

std::uint32_t VulkanUniformState::environment_bases() const {
    return ranged[0].base | ranged[1].base << FRAGMENT_BASE_SHIFT;
}

void VulkanUniformState::push_environment_bases(VkCommandBuffer recording, VkPipelineLayout layout, VulkanRenderProgram const& program, bool instanced) {
    if (!program.stages[0].environment_range && !program.stages[1].environment_range) {
        return;
    }
    auto const bases = instanced ? environment_bases() : NOT_INSTANCED_BASES;
    if (bases_pushed && bases == pushed_bases) {
        return;
    }
    vkCmdPushConstants(recording, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(bases), &bases);
    pushed_bases = bases;
    bases_pushed = true;
}

}
