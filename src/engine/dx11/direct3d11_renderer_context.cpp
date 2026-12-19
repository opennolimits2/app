#include "engine/dx11/direct3d11_renderer_context.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/dx11/direct3d11_dynamic_draw.hpp"
#include "engine/dx11/direct3d11_frame_buffer.hpp"
#include "engine/dx11/direct3d11_index_buffer.hpp"
#include "engine/dx11/direct3d11_render_buffer.hpp"
#include "engine/dx11/direct3d11_render_program.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/dx11/direct3d11_texture.hpp"
#include "engine/dx11/direct3d11_vertex_buffer.hpp"
#include "engine/dx11/shared_direct3d11_input_layout.hpp"
#include "engine/engine.hpp"
#include "engine/entity_message_get_entity_tex.hpp"
#include "engine/entity_message_get_entity_video_tex.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/flags.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/game_object.hpp"
#include "engine/index_list_cursor.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_queue_instance_iterator.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader.hpp"
#include "engine/shader_setup_pass.hpp"
#include "engine/system.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <cstddef>
#include <mutex>
#include <utility>
#include <variant>

namespace engine::dx11 {

bool Direct3D11RendererContext::get_boolean(RendererContextBoolean type) const {
    auto const* const owner = Direct3D11Renderer::instance();
    if (type == RendererContextBoolean::vertical_sync) {
        return owner->vertical_sync;
    }
    if (type != RendererContextBoolean::multisampling) {
        log_warning("D3D11Context: not implemented getBoolean(%d)\n", static_cast<std::uint32_t>(type));
        return false;
    }
    return owner->rasterizer_key.multisample;
}

void Direct3D11RendererContext::set_boolean(RendererContextBoolean type, bool value) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (type == RendererContextBoolean::vertical_sync) {
        if (!owner->head_mounted_display_attached && value != owner->vertical_sync) {
            owner->vertical_sync = value;
        }
        return;
    }
    if (type != RendererContextBoolean::multisampling) {
        log_warning("D3D11Context: not implemented setBoolean(%d)\n", static_cast<std::uint32_t>(type));
        return;
    }
    if (owner->device != nullptr && owner->rasterizer_key.multisample != value) {
        owner->rasterizer_key.multisample = value;
        owner->rasterizer_dirty = true;
    }
}

void Direct3D11RendererContext::apply_settings() {
    auto* const owner = Direct3D11Renderer::instance();
    auto const exclusive = window_fullscreen_mode() == FullscreenMode::exclusive;
    UINT const count = owner->tearing_supported ? (!exclusive ? 3u : (owner->vertical_sync ? 3u : 2u))
                                                : (exclusive ? (owner->vertical_sync ? 3u : 2u) : (owner->vertical_sync ? 2u : 1u));
    if (count == owner->swap_chain_description.BufferCount) {
        return;
    }
    owner->swap_chain_description.BufferCount = count;
    owner->recreate_back_buffer(1, "B");
}

void Direct3D11RendererContext::set_depth_range(float near_depth, float far_depth) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto& viewport = owner->viewport;
    if (near_depth == viewport.MinDepth && far_depth == viewport.MaxDepth) {
        return;
    }
    viewport.MinDepth = near_depth;
    viewport.MaxDepth = far_depth;
    device_context->RSSetViewports(1, &viewport);
}

void Direct3D11RendererContext::set_culling(bool enabled) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto& key = owner->rasterizer_key;
    if (enabled != key.culling_disabled) {
        return;
    }
    key.culling_disabled = !enabled;
    if (enabled) {
        ASSERT((owner->state_flags & Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG) != 0);
        owner->state_flags -= Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG;
        owner->apply_rasterizer_state();
        return;
    }
    owner->state_flags |= Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG;
    owner->apply_rasterizer_state();
}

void Direct3D11RendererContext::set_front_face_clockwise(bool clockwise) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto& stored = front_face_clockwise();
    if (clockwise == stored) {
        return;
    }
    stored = clockwise;
    auto& key = owner->rasterizer_key;
    if (!clockwise) {
        if (!key.front_counter_clockwise) {
            key.front_counter_clockwise = true;
            owner->rasterizer_dirty = true;
        }
        return;
    }
    if (key.front_counter_clockwise) {
        key.front_counter_clockwise = false;
        owner->rasterizer_dirty = true;
    }
}

void Direct3D11RendererContext::set_polygon_offset(bool enabled, float factor, float units) const {
    auto* const owner = Direct3D11Renderer::instance();
    std::int32_t bias = 0;
    auto slope = factor;
    if (!enabled) {
        slope = 0;
    } else if (units < 0) {
        bias = static_cast<std::int32_t>(units - 0.49999988f);
    } else {
        bias = static_cast<std::int32_t>(units + 0.5f);
    }
    owner->state_flags &= ~1u;
    owner->polygon_offset_slope = slope;
    owner->polygon_offset_bias = bias;
    auto& key = owner->rasterizer_key;
    if (bias == key.depth_bias && slope == key.slope_scaled_depth_bias) {
        return;
    }
    key.slope_scaled_depth_bias = slope;
    key.depth_bias = bias;
    owner->apply_rasterizer_state();
}

void Direct3D11RendererContext::set_texture_lod_bias(float bias) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto const states = owner->sampler_states;
    for (auto const& entry : states) {
        auto const sampler = entry.lock();
        if (sampler == nullptr || sampler->state == nullptr) {
            continue;
        }
        auto description = sampler->description;
        description.MipLODBias = sampler->description.MipLODBias + bias;
        sampler->recreate(description);
    }
    unbind_all_shader_resources();
    owner->bound_samplers = {};
}

void Direct3D11RendererContext::set_texture_filtering(std::int32_t level) const {
    auto* const owner = Direct3D11Renderer::instance();
    std::int32_t maximum = 1;
    owner->get_integer(RendererInteger::maximum_anisotropy, &maximum);
    auto const filtering = static_cast<std::int8_t>(std::min(level, maximum));
    auto const states = owner->sampler_states;
    for (auto const& entry : states) {
        auto const sampler = entry.lock();
        if (sampler == nullptr || sampler->state == nullptr || !sampler->global_filtering) {
            continue;
        }
        auto& description = sampler->description;
        auto changed = false;
        if (filtering == 0) {
            if (description.Filter != D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT) {
                description.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
                description.MaxAnisotropy = 1;
                changed = true;
            }
        } else if (filtering == 1) {
            if (description.Filter != D3D11_FILTER_MIN_MAG_MIP_LINEAR) {
                description.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                changed = true;
            }
        } else {
            auto const anisotropy = static_cast<UINT>(std::max<std::int32_t>(filtering, 1));
            if (description.Filter != D3D11_FILTER_ANISOTROPIC || description.MaxAnisotropy != anisotropy) {
                description.Filter = D3D11_FILTER_ANISOTROPIC;
                description.MaxAnisotropy = anisotropy;
                changed = true;
            }
        }
        if (changed) {
            sampler->recreate(description);
        }
    }
    unbind_all_shader_resources();
    owner->bound_samplers = {};
}

void Direct3D11RendererContext::apply_pass_command(DisableDepthWritesCommand const&, std::uint32_t& wanted) const {
    auto* const owner = Direct3D11Renderer::instance();
    wanted |= Direct3D11Renderer::NO_DEPTH_WRITE_FLAG;
    owner->state_flags |= Direct3D11Renderer::NO_DEPTH_WRITE_FLAG;
    if (owner->depth_stencil_key.depth_write) {
        owner->depth_stencil_key.depth_write = false;
        owner->depth_stencil_dirty = true;
    }
}

void Direct3D11RendererContext::apply_pass_command(StencilCommand const& command, std::uint32_t& wanted) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto& key = owner->depth_stencil_key;
    wanted |= Direct3D11Renderer::STENCIL_TEST_FLAG;
    if (!key.stencil_enabled) {
        owner->state_flags |= Direct3D11Renderer::STENCIL_TEST_FLAG;
        key.stencil_enabled = true;
        owner->depth_stencil_dirty = true;
    }
    if (key.stencil_function != static_cast<std::int32_t>(command.function)) {
        key.stencil_function = static_cast<std::int32_t>(command.function);
        owner->depth_stencil_dirty = true;
    }
    auto const reference = static_cast<UINT>(static_cast<std::uint8_t>(command.reference));
    if (owner->stencil_reference != reference) {
        owner->stencil_reference = reference;
        owner->depth_stencil_dirty = true;
    }
    auto const mask = static_cast<std::uint8_t>(command.mask);
    if (key.stencil_read_mask != mask) {
        key.stencil_read_mask = mask;
        owner->depth_stencil_dirty = true;
    }
    if (key.stencil_fail_operation != static_cast<std::int32_t>(command.fail)) {
        key.stencil_fail_operation = static_cast<std::int32_t>(command.fail);
        owner->depth_stencil_dirty = true;
    }
    if (key.stencil_depth_fail_operation != static_cast<std::int32_t>(command.depth_fail)) {
        key.stencil_depth_fail_operation = static_cast<std::int32_t>(command.depth_fail);
        owner->depth_stencil_dirty = true;
    }
    if (key.stencil_pass_operation != static_cast<std::int32_t>(command.depth_pass)) {
        key.stencil_pass_operation = static_cast<std::int32_t>(command.depth_pass);
        owner->depth_stencil_dirty = true;
    }
}

void Direct3D11RendererContext::apply_pass_command(PolygonOffsetCommand const&, std::uint32_t& wanted) const {
    if (frame_buffer_usage(render_target_attachment_bits) == FrameBufferUsage::shadow_map) {
        return;
    }
    auto* const owner = Direct3D11Renderer::instance();
    wanted |= Direct3D11Renderer::CUSTOM_POLYGON_OFFSET_FLAG;
    owner->state_flags |= Direct3D11Renderer::CUSTOM_POLYGON_OFFSET_FLAG;
    auto& key = owner->rasterizer_key;
    if (key.depth_bias != -2 || key.slope_scaled_depth_bias != -1.0f) {
        key.depth_bias = -2;
        key.slope_scaled_depth_bias = -1.0f;
        owner->rasterizer_dirty = true;
    }
}

void Direct3D11RendererContext::apply_pass_command(DisableCullingCommand const&, std::uint32_t& wanted) const {
    auto* const owner = Direct3D11Renderer::instance();
    wanted |= Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG;
    if (!owner->rasterizer_key.culling_disabled) {
        owner->state_flags |= Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG;
        owner->rasterizer_key.culling_disabled = true;
        owner->rasterizer_dirty = true;
    }
}

void Direct3D11RendererContext::apply_pass_command(LightCommand const& command, std::uint32_t&) const {
    auto* const owner = Direct3D11Renderer::instance();
    owner->light_direction.x = command.direction.x;
    owner->light_direction.y = command.direction.y;
    owner->light_direction.z = command.direction.z;
    owner->light_color = command.color;
}

void Direct3D11RendererContext::apply_pass_command(SunLightCommand const& command, std::uint32_t&) const {
    auto* const owner = Direct3D11Renderer::instance();
    update_sun_light_colors();
    owner->light_direction.x = command.direction.x;
    owner->light_direction.y = command.direction.y;
    owner->light_direction.z = command.direction.z;
}

void Direct3D11RendererContext::apply_pass_command(TextureCommand const& command, std::uint32_t&) const {
    bind_texture(command.unit, command.texture, command.with_sampler);
}

void Direct3D11RendererContext::apply_pass_command(TextureSlotCommand const& command, std::uint32_t&) const {
    if (command.slot >= GLOBAL_TEXTURE_COUNT) {
        return;
    }
    auto const& texture = RendererLightState::instance().global_textures[command.slot];
    if (texture == nullptr) {
        return;
    }
    bind_texture(command.unit, texture.get(), command.with_sampler);
}

void Direct3D11RendererContext::bind_texture(std::uint32_t unit, Texture const* texture, bool with_sampler) const {
    auto const* const direct3d_texture = static_cast<Direct3D11Texture const*>(texture);
    Direct3D11Renderer::instance()->bind_texture(unit, with_sampler ? unit : UINT32_MAX, direct3d_texture->shader_resource_view.Get(),
                                                 direct3d_texture->sampler.get());
}

void Direct3D11RendererContext::apply_queue_commands(std::vector<QueueCommand> const& commands, RenderQueue const* queue, GameObject const* object) const {
    for (auto const& command : commands) {
        std::visit([&](auto const& typed) { apply_queue_command(typed, queue, object); }, command);
    }
}

void Direct3D11RendererContext::apply_queue_command(EntityParametersCommand const& command, RenderQueue const* queue, GameObject const*) const {
    auto* const owner = Direct3D11Renderer::instance();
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
    auto const vertex_stage = command.array == Direct3D11RenderProgram::VERTEX_STAGE;
    auto& shadow = vertex_stage ? owner->vertex_constant_shadow : owner->pixel_constant_shadow;
    for (std::uint64_t index = 0; index < count; ++index) {
        shadow[static_cast<std::size_t>(command.destination) + index] = source->values[command.first + index];
    }
    (vertex_stage ? owner->vertex_constants_dirty : owner->pixel_constants_dirty) = true;
}

void Direct3D11RendererContext::apply_queue_command(FadeCommand const& command, RenderQueue const* queue, GameObject const*) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (queue->packed_fade != packed_fade_value) {
        set_packed_fade_parameters(queue->packed_fade);
    }
    auto const vertex_stage = command.array == Direct3D11RenderProgram::VERTEX_STAGE;
    auto& shadow = vertex_stage ? owner->vertex_constant_shadow : owner->pixel_constant_shadow;
    shadow[static_cast<std::size_t>(command.destination)] = fade_uniform();
    (vertex_stage ? owner->vertex_constants_dirty : owner->pixel_constants_dirty) = true;
}

void Direct3D11RendererContext::apply_queue_command(EntityTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    if (object == nullptr) {
        return;
    }
    EntityMessageGetEntityTex message{GameObjectMessageType::texture, command.value, command.flags};
    const_cast<GameObject*>(object)->handle_message(&message);
    if (auto const* texture = message.texture.get(); texture != nullptr) {
        bind_texture(command.unit, texture, command.with_sampler);
    }
}

void Direct3D11RendererContext::apply_queue_command(AnimatedTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    auto const count = static_cast<std::uint32_t>(command.textures.size());
    auto const selected = object != nullptr ? object->animation_frame() : 0;
    std::uint32_t frame = 0;
    if (selected != 0) {
        frame = selected - 1 < count ? selected - 1 : (selected - 1) % count;
    } else {
        frame = static_cast<std::uint32_t>(shader_time * command.frequency) % count;
    }
    bind_texture(command.unit, command.textures[frame], command.with_sampler);
}

void Direct3D11RendererContext::apply_queue_command(EntityVideoTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    if (object == nullptr) {
        return;
    }
    EntityMessageGetEntityVideoTex message{GameObjectMessageType::slot_texture, command.value};
    const_cast<GameObject*>(object)->handle_message(&message);
    if (auto const* texture = message.first_texture.get(); texture != nullptr) {
        bind_texture(command.unit, texture, command.with_sampler);
    }
    if (auto const* texture = message.second_texture.get(); texture != nullptr) {
        bind_texture(command.unit + 1, texture, command.with_sampler);
    }
}

void Direct3D11RendererContext::apply_queue_command(ObjectTextureCommand const& command, RenderQueue const*, GameObject const* object) const {
    if (object == nullptr || object->object_texture == nullptr) {
        return;
    }
    bind_texture(command.unit, object->object_texture.get(), command.with_sampler);
}

void Direct3D11RendererContext::upload_environment_constants(std::vector<Vector4<float>> const& shadow, ID3D11Buffer* buffer, std::int32_t count) const {
    auto* const owner = Direct3D11Renderer::instance();
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    auto const result = device_context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (result < 0) {
        Direct3D11Result::check(owner->device.Get(), result, "Cannot map constant buffer");
        return;
    }
    std::copy_n(shadow.begin(), count, static_cast<Vector4<float>*>(mapped.pData));
    device_context->Unmap(buffer, 0);
}

void Direct3D11RendererContext::bind_environment_constants(ID3D11Buffer* vertex_buffer, ID3D11Buffer* pixel_buffer, std::int32_t vertex_count,
                                                           std::int32_t pixel_count) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (owner->vertex_constants_dirty && vertex_count != 0) {
        owner->vertex_constants_dirty = false;
        upload_environment_constants(owner->vertex_constant_shadow, vertex_buffer, vertex_count);
        if (vertex_buffer != owner->bound_vertex_constant_buffer) {
            owner->bound_vertex_constant_buffer = vertex_buffer;
            device_context->VSSetConstantBuffers(1, 1, &vertex_buffer);
        }
    }
    if (owner->pixel_constants_dirty && pixel_count != 0) {
        owner->pixel_constants_dirty = false;
        upload_environment_constants(owner->pixel_constant_shadow, pixel_buffer, pixel_count);
        if (pixel_buffer != owner->bound_pixel_constant_buffer) {
            owner->bound_pixel_constant_buffer = pixel_buffer;
            device_context->PSSetConstantBuffers(1, 1, &pixel_buffer);
        }
    }
}

void Direct3D11RendererContext::set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY topology) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (owner->bound_topology == topology) {
        return;
    }
    owner->bound_topology = topology;
    device_context->IASetPrimitiveTopology(topology);
}

void Direct3D11RendererContext::bind_index_buffer(ID3D11Buffer* buffer) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (owner->bound_index_buffer == buffer) {
        return;
    }
    owner->bound_index_buffer = buffer;
    ++element_buffer_bind_count;
    device_context->IASetIndexBuffer(buffer, DXGI_FORMAT_R16_UINT, 0);
}

void Direct3D11RendererContext::draw_indexed(UINT count, UINT first, INT base_vertex) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (owner->instanced_drawing) {
        device_context->DrawIndexedInstanced(count, static_cast<UINT>(owner->instance_count), first, base_vertex, owner->instance_vertex_position);
    } else {
        device_context->DrawIndexed(count, first, base_vertex);
    }
    ++draw_call_count;
}

std::uint64_t Direct3D11RendererContext::draw_index_lists(RenderQueue const* queue, INT base_vertex) const {
    auto* const owner = Direct3D11Renderer::instance();
    std::uint64_t total = 0;
    for (auto const* list = queue->index_lists.data(); list != queue->index_lists_end; ++list) {
        total += list->count;
    }
    if (total <= 2) {
        return 0;
    }
    drawn_index_count += total;
    auto const drawn = owner->instanced_drawing ? static_cast<std::uint64_t>(owner->instance_count) * total : total;
    set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    auto remaining = total / 3;
    IndexListCursor cursor;
    while (remaining != 0) {
        auto& index = owner->dynamic_index_buffer_index;
        auto& positions = owner->dynamic_index_buffer_positions;
        auto available = (Direct3D11Renderer::DYNAMIC_INDEX_BUFFER_BYTES - positions[static_cast<std::size_t>(index)]) / 6;
        auto discard = false;
        if (available == 0) {
            auto& query = owner->dynamic_index_buffer_queries[static_cast<std::size_t>(index)];
            if (query == nullptr) {
                owner->create_event_query(query);
            }
            device_context->End(query.Get());
            index = (index + 1) % static_cast<std::int32_t>(Direct3D11Renderer::DYNAMIC_INDEX_BUFFER_COUNT);
            available = Direct3D11Renderer::DYNAMIC_INDEX_BUFFER_BYTES / 6;
            positions[static_cast<std::size_t>(index)] = 0;
            auto* const next = owner->dynamic_index_buffer_queries[static_cast<std::size_t>(index)].Get();
            discard = next == nullptr || device_context->GetData(next, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK;
        }
        auto* const buffer = owner->dynamic_index_buffers[static_cast<std::size_t>(index)].Get();
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        auto const result = device_context->Map(buffer, 0, discard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &mapped);
        if (result < 0) {
            log_error("Failed to map index buffer: %s\n", Direct3D11Result::text(owner->device.Get(), result).c_str());
            Direct3D11Result::handle_device_error(owner->device.Get(), result);
            break;
        }
        auto const count = std::min({available, remaining, std::uint64_t{owner->maximum_primitive_count}});
        auto const position = positions[static_cast<std::size_t>(index)];
        queue->copy_index_lists(&cursor, count * 3, static_cast<std::uint16_t*>(mapped.pData) + position / sizeof(std::uint16_t));
        device_context->Unmap(buffer, 0);
        bind_index_buffer(buffer);
        draw_indexed(static_cast<UINT>(count * 3), static_cast<UINT>(position / sizeof(std::uint16_t)), base_vertex);
        positions[static_cast<std::size_t>(index)] = position + count * 6;
        remaining -= count;
    }
    return drawn;
}

std::uint64_t Direct3D11RendererContext::draw_generated_indices(RenderQueue const* queue, INT base_vertex) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto first = queue->generated_first;
    auto const end = queue->generated_end;
    if (end <= first) {
        return 0;
    }
    auto remaining = end - first;
    auto const drawn = owner->instanced_drawing ? static_cast<std::uint64_t>(owner->instance_count) * remaining : remaining;
    auto* const buffer = owner->generated_index_buffer.Get();
    bind_index_buffer(buffer);
    set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    do {
        if (first < generated_index_first() || generated_index_end() < first + 3) {
            D3D11_MAPPED_SUBRESOURCE mapped = {};
            auto const result = device_context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
            if (result < 0) {
                log_error("Failed to map index buffer: %s\n", Direct3D11Result::text(owner->device.Get(), result).c_str());
                Direct3D11Result::handle_device_error(owner->device.Get(), result);
                break;
            }
            generate_transparent_face_indices(first, Direct3D11Renderer::GENERATED_INDEX_COUNT, static_cast<std::uint16_t*>(mapped.pData));
            device_context->Unmap(buffer, 0);
            drawn_index_count += generated_index_end() - first;
        }
        auto const count = std::min(remaining, generated_index_end() - first);
        draw_indexed(static_cast<UINT>(count), static_cast<UINT>(first - generated_index_first()), base_vertex);
        first += count;
        remaining -= count;
    } while (remaining != 0);
    return drawn;
}

std::uint64_t Direct3D11RendererContext::draw_index_ranges(RenderQueue const* queue, INT base_vertex) const {
    auto* const owner = Direct3D11Renderer::instance();
    std::uint64_t drawn = 0;
    for (auto const* range = queue->index_ranges.data(); range != queue->index_ranges_end; ++range) {
        auto const count = std::uint64_t{range->count};
        if (count <= 2) {
            continue;
        }
        set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        drawn += owner->instanced_drawing ? static_cast<std::uint64_t>(owner->instance_count) * count : count;
        auto* const index_buffer = static_cast<Direct3D11IndexBuffer*>(range->buffer);
        index_buffer->upload_if_pending();
        bind_index_buffer(index_buffer->buffer.Get());
        auto first = std::uint64_t{range->first};
        for (auto triangles = count / 3; triangles != 0;) {
            auto const chunk = std::min(triangles, std::uint64_t{owner->maximum_primitive_count});
            draw_indexed(static_cast<UINT>(chunk * 3), static_cast<UINT>(first), base_vertex);
            first += chunk * 3;
            triangles -= chunk;
        }
    }
    return drawn;
}

std::uint64_t Direct3D11RendererContext::draw_strips(RenderQueue const* queue, INT base_vertex) const {
    auto* const owner = Direct3D11Renderer::instance();
    std::uint64_t drawn = 0;
    for (std::uint64_t index = 0; index < queue->strip_count; ++index) {
        auto const& strip = queue->strips[index];
        if (strip.count <= 2) {
            continue;
        }
        set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        auto const triangles = std::uint64_t{strip.count} - 2;
        drawn += (owner->instanced_drawing ? static_cast<std::uint64_t>(owner->instance_count) * triangles : triangles) * 3;
        auto* const index_buffer = static_cast<Direct3D11IndexBuffer*>(strip.buffer);
        index_buffer->upload_if_pending();
        bind_index_buffer(index_buffer->buffer.Get());
        draw_indexed(strip.count, strip.first, base_vertex);
    }
    return drawn;
}

std::uint64_t Direct3D11RendererContext::draw_render_queue(RenderQueue const* queue) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto const* const layout = queue->layout;
    auto* const vertex_buffer = static_cast<Direct3D11VertexBuffer*>(layout->vertex_buffer.get());
    vertex_buffer->upload();
    auto* const buffer = vertex_buffer->buffer.Get();
    if (buffer != owner->bound_vertex_buffers[0]) {
        owner->bound_vertex_buffers[0] = buffer;
        ++array_buffer_bind_count;
        UINT const stride = vertex_buffer->stride;
        UINT const offset = 0;
        device_context->IASetVertexBuffers(0, 1, &buffer, &stride, &offset);
    }
    auto const base_vertex = static_cast<INT>(layout->base_vertex);
    auto drawn = draw_index_lists(queue, base_vertex);
    drawn += draw_generated_indices(queue, base_vertex);
    drawn += draw_index_ranges(queue, base_vertex);
    return drawn + draw_strips(queue, base_vertex);
}

std::uint64_t Direct3D11RendererContext::draw_moveable_queues(Shader const* shader, ShaderSetupPass const* pass, Direct3D11RenderProgram const& program,
                                                              ID3D11Buffer* vertex_buffer, ID3D11Buffer* pixel_buffer) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto const& stages = program.stages;
    std::uint64_t drawn = 0;
    MatrixState::current() = &MatrixState::object();
    for (auto const* queue = shader->first_moveable_queue; queue != nullptr; queue = queue->next_within_state) {
        for (auto const& block : queue->entity_blocks) {
            for (std::uint64_t index = 0; index < block->count; ++index) {
                auto const* const object = block->entities[index];
                MatrixState::object().camera_relative = has_flag(object->flags, GameObjectFlag::uniform_scale);
                MatrixState::object().valid_bits = {};
                convert_to_matrix4x4<float, float>(object->world, MatrixState::object().model);
                owner->write_object_constants(program, object);
                apply_queue_commands(pass->commands.queue_commands, queue, object);
                bind_environment_constants(vertex_buffer, pixel_buffer, stages[Direct3D11RenderProgram::VERTEX_STAGE].vector_count,
                                           stages[Direct3D11RenderProgram::PIXEL_STAGE].vector_count);
                drawn += draw_render_queue(queue);
            }
        }
    }
    MatrixState::current() = &SceneMatrixState::instance().matrices;
    return drawn;
}

std::uint64_t Direct3D11RendererContext::draw_instanced_queues(Shader const* shader, ShaderSetupPass const* pass, Direct3D11RenderProgram const& program,
                                                               ID3D11Buffer* vertex_buffer, ID3D11Buffer* pixel_buffer) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto const& stages = program.stages;
    constexpr auto instance_capacity = Direct3D11Renderer::INSTANCE_VERTEX_BUFFER_BYTES / Direct3D11Renderer::INSTANCE_VERTEX_STRIDE;
    std::uint64_t drawn = 0;
    for (auto const* queue = shader->first_moveable_queue; queue != nullptr; queue = queue->next_within_state) {
        auto remaining = queue->entity_count;
        if (remaining == 0) {
            continue;
        }
        auto const* const first = queue->entity_blocks.front()->entities[0];
        owner->write_object_constants(program, first);
        apply_queue_commands(pass->commands.queue_commands, queue, first);
        bind_environment_constants(vertex_buffer, pixel_buffer, stages[Direct3D11RenderProgram::VERTEX_STAGE].vector_count,
                                   stages[Direct3D11RenderProgram::PIXEL_STAGE].vector_count);
        RenderQueueInstanceIterator iterator(*queue);
        auto* const instances = owner->instance_vertex_buffer.Get();
        do {
            auto available = instance_capacity - owner->instance_vertex_position;
            auto map_type = D3D11_MAP_WRITE_NO_OVERWRITE;
            if (available == 0) {
                available = instance_capacity;
                owner->instance_vertex_position = 0;
                map_type = D3D11_MAP_WRITE_DISCARD;
            }
            auto const count = std::min<std::uint64_t>(remaining, available);
            D3D11_MAPPED_SUBRESOURCE mapped = {};
            auto const result = device_context->Map(instances, 0, map_type, 0, &mapped);
            if (result < 0) {
                Direct3D11Result::check(owner->device.Get(), result, "Cannot map vertex buffer");
                break;
            }
            iterator.fill_instance_attributes(shader->setup.flags,
                                              static_cast<float*>(mapped.pData) +
                                                  std::size_t{owner->instance_vertex_position} * RenderQueueInstanceIterator::INSTANCE_ATTRIBUTE_FLOATS,
                                              count);
            device_context->Unmap(instances, 0);
            owner->instance_count = static_cast<std::int32_t>(count);
            drawn += draw_render_queue(queue);
            owner->instance_vertex_position += static_cast<std::uint32_t>(count);
            remaining -= count;
        } while (remaining != 0);
    }
    return drawn;
}

std::uint64_t Direct3D11RendererContext::render(Shader const* shader, ShaderSetupPass const* pass) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto const& commands = pass->commands;
    auto const* const program = static_cast<Direct3D11RenderProgram const*>(commands.native_draw.program.get());
    owner->instanced_drawing = false;
    if (program == nullptr) {
        return 0;
    }
    if (program->instanced) {
        owner->instanced_drawing = true;
        owner->instance_count = 0;
    }
    std::uint32_t wanted = 0;
    for (auto const& command : commands.pass_commands) {
        std::visit([&](auto const& typed) { apply_pass_command(typed, wanted); }, command);
    }
    for (auto const& binding : program->samplers) {
        auto& bound = owner->bound_samplers[binding.slot];
        if (bound == binding.sampler) {
            continue;
        }
        bound = binding.sampler;
        auto* const state = binding.sampler->state.Get();
        device_context->PSSetSamplers(binding.slot, 1, &state);
    }
    auto& key = owner->depth_stencil_key;
    if (key.depth_function != static_cast<std::int32_t>(program->depth_function)) {
        key.depth_function = static_cast<std::int32_t>(program->depth_function);
        owner->depth_stencil_dirty = true;
    }
    auto* const vertex_shader = program->vertex_shader->acquire();
    if (vertex_shader == nullptr) {
        return 0;
    }
    if (vertex_shader != owner->bound_vertex_shader) {
        ++program_switch_count;
        owner->bound_vertex_shader = vertex_shader;
        device_context->VSSetShader(vertex_shader, nullptr, 0);
    }
    auto* const pixel_shader = program->pixel_shader->acquire();
    if (pixel_shader == nullptr) {
        return 0;
    }
    if (pixel_shader != owner->bound_pixel_shader) {
        ++program_switch_count;
        owner->bound_pixel_shader = pixel_shader;
        device_context->PSSetShader(pixel_shader, nullptr, 0);
    }
    auto const& stages = program->stages;
    auto const& vertex_stage = stages[Direct3D11RenderProgram::VERTEX_STAGE];
    auto const& pixel_stage = stages[Direct3D11RenderProgram::PIXEL_STAGE];
    owner->vertex_constants_dirty = false;
    owner->pixel_constants_dirty = false;
    Direct3D11Renderer::write_environment_constants(vertex_stage.pass_environment, owner->vertex_constant_shadow, nullptr, owner->vertex_constants_dirty);
    Direct3D11Renderer::write_environment_constants(pixel_stage.pass_environment, owner->pixel_constant_shadow, nullptr, owner->pixel_constants_dirty);
    owner->update_state_constants(*program);
    auto* const blend_state = program->blend_state->state.Get();
    if (blend_state != owner->bound_blend_state) {
        owner->bound_blend_state = blend_state;
        device_context->OMSetBlendState(blend_state, nullptr, 0xffffffff);
    }
    owner->apply_unused_state_resets(wanted);
    owner->apply_dirty_states();
    ID3D11Buffer* vertex_buffer = nullptr;
    if (vertex_stage.vector_count > 0) {
        vertex_buffer = owner->vertex_environment_buffers[static_cast<std::size_t>(vertex_stage.buffer_index)].Get();
        if (vertex_buffer != owner->bound_vertex_constant_buffer) {
            owner->vertex_constants_dirty = true;
        }
    }
    ID3D11Buffer* pixel_buffer = nullptr;
    if (pixel_stage.vector_count > 0) {
        pixel_buffer = owner->pixel_environment_buffers[static_cast<std::size_t>(pixel_stage.buffer_index)].Get();
        if (pixel_buffer != owner->bound_pixel_constant_buffer) {
            owner->pixel_constants_dirty = true;
        }
    }
    if (auto* const current_dynamic_draw = static_cast<Direct3D11DynamicDraw*>(dynamic_draw); current_dynamic_draw != nullptr) {
        owner->write_object_constants(*program, nullptr);
        bind_environment_constants(vertex_buffer, pixel_buffer, vertex_stage.vector_count, pixel_stage.vector_count);
        return current_dynamic_draw->draw(this, pass->bind_setup);
    }
    auto* const input_layout = program->input_layout->layout.Get();
    if (input_layout != owner->bound_input_layout) {
        owner->bound_input_layout = input_layout;
        ++vertex_array_bind_count;
        device_context->IASetInputLayout(input_layout);
    }
    std::uint64_t drawn = 0;
    if (shader->first_static_queue != nullptr) {
        owner->write_object_constants(*program, nullptr);
        for (auto const* queue = shader->first_static_queue; queue != nullptr; queue = queue->next_within_state) {
            apply_queue_commands(commands.queue_commands, queue, nullptr);
            bind_environment_constants(vertex_buffer, pixel_buffer, vertex_stage.vector_count, pixel_stage.vector_count);
            drawn += draw_render_queue(queue);
        }
    }
    if (shader->first_moveable_queue != nullptr) {
        drawn += owner->instanced_drawing ? draw_instanced_queues(shader, pass, *program, vertex_buffer, pixel_buffer)
                                          : draw_moveable_queues(shader, pass, *program, vertex_buffer, pixel_buffer);
    }
    return drawn;
}

void Direct3D11RendererContext::present_to_head_mounted_display(FrameBuffer* frame_buffer, MirrorMode mode, std::int32_t, std::int32_t,
                                                                gui::Rect const& viewport) {
    auto const* const source = static_cast<Direct3D11FrameBuffer const*>(frame_buffer);
    if (source == nullptr || viewport.width <= 0 || viewport.height <= 0) {
        return;
    }
    ID3D11Texture2D* texture = nullptr;
    if (auto const* render_buffer = static_cast<Direct3D11RenderBuffer const*>(source->render_buffers[0].get()); render_buffer != nullptr) {
        texture = render_buffer->texture.Get();
    } else if (auto const* color = static_cast<Direct3D11Texture const*>(source->textures[0].get()); color != nullptr) {
        texture = color->texture.Get();
    }
    if (texture == nullptr) {
        return;
    }
    if (Direct3D11Renderer::instance()->head_mounted_display_attached) {
        static auto reported = false;
        if (!std::exchange(reported, true)) {
            log_warning("presentToHeadMountedDisplay: head mounted display not implemented in D3D11 yet\n");
        }
        return;
    }
    mirror_to_back_buffer(texture, mode, {.width = source->width, .height = source->height});
}

void Direct3D11RendererContext::mirror_to_back_buffer(ID3D11Texture2D* texture, MirrorMode mode, gui::Size const& content) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto* const back_buffer_view = owner->default_render_target_view.Get();
    if (back_buffer_view == nullptr) {
        return;
    }
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    back_buffer_view->GetResource(resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
    if (resource == nullptr || resource.As(&back_buffer) < 0 || back_buffer == nullptr) {
        return;
    }
    D3D11_TEXTURE2D_DESC back_buffer_description = {};
    back_buffer->GetDesc(&back_buffer_description);
    auto const& window = back_buffer_size();
    auto const fill_black = [&](std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height) {
        render_quad(nullptr, back_buffer.Get(), back_buffer_description, 0, false, 0, {0, 0}, {0, 0}, {x, y}, {width, height}, false);
    };
    gui::Rect rectangle;
    auto draws_borders = false;
    auto half_texel_correction = false;
    if (mode == MirrorMode::left_eye) {
        rectangle = {.x = 0, .y = 0, .width = window.width / 2, .height = window.height};
    } else if (mode == MirrorMode::right_eye) {
        rectangle = {.x = window.width / 2, .y = 0, .width = window.width / 2, .height = window.height};
    } else if (mode == MirrorMode::stretched) {
        window.fit_viewport(&rectangle, &content, true);
    } else if (window.fit_scaled_viewport(&rectangle, &content)) {
        half_texel_correction = true;
    } else {
        window.fit_viewport(&rectangle, &content, false);
        draws_borders = true;
    }
    if (rectangle.width == content.width && rectangle.height == content.height && rectangle.x == 0 && rectangle.y == 0) {
        copy_texture_region(texture, back_buffer.Get(), back_buffer_description, 0, 0, false, 0, {0, 0}, {content.width, content.height}, {0, 0});
    } else {
        render_quad(texture, back_buffer.Get(), back_buffer_description, 0, false, 0, {0, 0}, {content.width, content.height}, {rectangle.x, rectangle.y},
                    {rectangle.width, rectangle.height}, half_texel_correction);
    }
    if (!draws_borders) {
        return;
    }
    if (rectangle.x > 0) {
        fill_black(0, 0, rectangle.x, window.height);
    }
    if (auto const right = rectangle.width + rectangle.x; right < window.width) {
        fill_black(right, 0, window.width - right, window.height);
    }
    if (rectangle.y > 0) {
        fill_black(0, 0, window.width, rectangle.y);
    }
    if (auto const bottom = rectangle.height + rectangle.y; bottom < window.height) {
        fill_black(0, bottom, window.width, window.height - bottom);
    }
}

void Direct3D11RendererContext::clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) {
    auto* const owner = Direct3D11Renderer::instance();
    auto const requested = *buffers;
    auto clear_depth = false;
    if (has_flag(requested, ClearBuffer::depth) && owner->current_depth_bits() != 0) {
        owner->state_flags &= ~2u;
        clear_depth = true;
        if (!owner->depth_stencil_key.depth_write) {
            owner->depth_stencil_key.depth_write = true;
            owner->depth_stencil_dirty = true;
        }
    }
    auto const clear_stencil = has_flag(requested, ClearBuffer::stencil) && owner->current_stencil_bits() != 0;
    owner->apply_dirty_states();
    auto* const target = owner->current_render_target;
    if (has_flag(requested, ClearBuffer::color)) {
        if (color != owner->clear_color) {
            owner->clear_color = color;
            auto const& linear = BitmapConversion::srgb_to_linear_table();
            owner->clear_color_values = {linear[color & 0xff], linear[(color >> 8) & 0xff], linear[(color >> 16) & 0xff],
                                         static_cast<float>(color >> 24) / 255.0f};
        }
        if (target == nullptr) {
            device_context->ClearRenderTargetView(owner->default_render_target_view.Get(), owner->clear_color_values.data());
        } else {
            for (auto const& view : target->render_target_views) {
                if (view != nullptr) {
                    device_context->ClearRenderTargetView(view.Get(), owner->clear_color_values.data());
                }
            }
        }
    }
    if (!clear_depth && !clear_stencil) {
        return;
    }
    auto* const view = target != nullptr ? target->depth_stencil_view.Get() : owner->default_depth_stencil_view.Get();
    if (view == nullptr) {
        return;
    }
    UINT flags = clear_depth ? D3D11_CLEAR_DEPTH : 0u;
    if (clear_stencil) {
        flags |= D3D11_CLEAR_STENCIL;
    }
    device_context->ClearDepthStencilView(view, flags, 1.0f, static_cast<UINT8>(stencil));
}

void Direct3D11RendererContext::set_viewport(ViewportRectangle const* rectangle) const {
    auto* const owner = Direct3D11Renderer::instance();
    BackBufferSize size;
    if (!validate_viewport(rectangle, &size)) {
        return;
    }
    viewport_cache() = *rectangle;
    auto& viewport = owner->viewport;
    viewport.TopLeftX = static_cast<float>(rectangle->x);
    viewport.TopLeftY = static_cast<float>(size.height - rectangle->y - rectangle->height);
    viewport.Width = static_cast<float>(rectangle->width);
    viewport.Height = static_cast<float>(rectangle->height);
    device_context->RSSetViewports(1, &viewport);
    store_viewport_state(&size, rectangle);
}

void Direct3D11RendererContext::set_render_target(FrameBuffer* target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) {
    auto* const frame_buffer = static_cast<Direct3D11FrameBuffer*>(target);
    std::uint8_t pending = 0;
    if (frame_buffer != nullptr) {
        auto const requested = static_cast<std::uint8_t>(*clear_buffers);
        pending = requested & 3;
        if (pending != 0) {
            if ((requested & 1) != 0) {
                auto const has_color = std::any_of(frame_buffer->textures.begin(), frame_buffer->textures.begin() + Direct3D11FrameBuffer::COLOR_ATTACHMENT_COUNT,
                                                   [](std::shared_ptr<Texture> const& texture) { return texture != nullptr; });
                if (!has_color) {
                    pending = requested & 2;
                }
            }
        }
    }
    bind_render_target(frame_buffer, rectangle);
    if (pending == 0) {
        return;
    }
    auto buffers = static_cast<ClearBuffer>(pending < 2 ? (pending & 1) : ((pending & 1) | 6));
    if (static_cast<std::uint8_t>(buffers) != 0) {
        clear(&buffers, 0, 0);
    }
}

FrameBuffer* Direct3D11RendererContext::get_render_target() const {
    return Direct3D11Renderer::instance()->current_render_target;
}

bool Direct3D11RendererContext::is_blue_green_red_format(DXGI_FORMAT format) {
    switch (format) {
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8X8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8X8_TYPELESS:
    case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
        return true;
    default:
        return false;
    }
}

bool Direct3D11RendererContext::is_red_green_blue_format(DXGI_FORMAT format) {
    return format == DXGI_FORMAT_R8G8B8A8_TYPELESS || format == DXGI_FORMAT_R8G8B8A8_UNORM || format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
}

bool Direct3D11RendererContext::is_copy_compatible(DXGI_FORMAT source, DXGI_FORMAT destination) {
    if (is_blue_green_red_format(source) && is_blue_green_red_format(destination)) {
        return true;
    }
    return is_red_green_blue_format(source) && is_red_green_blue_format(destination);
}

bool Direct3D11RendererContext::is_quad_copy_format(DXGI_FORMAT format) {
    switch (format) {
    case DXGI_FORMAT_R32G32B32A32_FLOAT:
    case DXGI_FORMAT_R16G16B16A16_FLOAT:
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
        return true;
    default:
        return false;
    }
}

DXGI_FORMAT Direct3D11RendererContext::typed_view_format(DXGI_FORMAT format, bool srgb) {
    if (!srgb) {
        return format;
    }
    switch (format) {
    case DXGI_FORMAT_R8G8B8A8_TYPELESS:
    case DXGI_FORMAT_R8G8B8A8_UNORM:
        return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
    case DXGI_FORMAT_B8G8R8A8_UNORM:
        return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    case DXGI_FORMAT_B8G8R8X8_TYPELESS:
    case DXGI_FORMAT_B8G8R8X8_UNORM:
        return DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
    default:
        return format;
    }
}

void Direct3D11RendererContext::render_quad(ID3D11Texture2D* source, ID3D11Texture2D* destination, D3D11_TEXTURE2D_DESC const& destination_description,
                                            UINT destination_level, bool destination_cube, UINT destination_face,
                                            std::array<std::int32_t, 2> const& source_position, std::array<std::int32_t, 2> const& source_size,
                                            std::array<std::int32_t, 2> const& destination_position, std::array<std::int32_t, 2> const& destination_size,
                                            bool half_texel_correction) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto* const device = owner->device.Get();
    auto const culling_was_enabled = !owner->rasterizer_key.culling_disabled;
    if (culling_was_enabled) {
        owner->state_flags |= Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG;
        owner->rasterizer_key.culling_disabled = true;
        owner->rasterizer_dirty = true;
    }
    auto* const quad_blend = owner->quad_blend_state->state.Get();
    if (quad_blend != owner->bound_blend_state) {
        owner->bound_blend_state = quad_blend;
        device_context->OMSetBlendState(quad_blend, nullptr, 0xffffffff);
    }
    owner->apply_dirty_states();
    D3D11_TEXTURE2D_DESC source_description = {};
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> source_view;
    auto source_srgb = false;
    HRESULT result = S_OK;
    if (source != nullptr) {
        source->GetDesc(&source_description);
        auto const format = source_description.Format;
        auto const typeless = format == DXGI_FORMAT_R8G8B8A8_TYPELESS || format == DXGI_FORMAT_B8G8R8A8_TYPELESS || format == DXGI_FORMAT_B8G8R8X8_TYPELESS;
        source_srgb = format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            if (typeless) {
                source_srgb = true;
                D3D11_SHADER_RESOURCE_VIEW_DESC const view_description = {
                    .Format = typed_view_format(format, true),
                    .ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D,
                    .Texture2D = {.MostDetailedMip = 0, .MipLevels = 1},
                };
                result = device->CreateShaderResourceView(source, &view_description, source_view.GetAddressOf());
            } else {
                result = device->CreateShaderResourceView(source, nullptr, source_view.GetAddressOf());
            }
        }
        if (result < 0) {
            Direct3D11Result::check(device, result, "Cannot create shader resource view");
            return;
        }
    }
    auto const destination_format = destination_description.Format;
    auto const destination_srgb = destination_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || destination_format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
                                  destination_format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
    auto const multisampled = destination_description.SampleDesc.Count > 1;
    D3D11_RENDER_TARGET_VIEW_DESC target_description = {
        .Format = DXGI_FORMAT_UNKNOWN,
        .ViewDimension = multisampled ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D,
    };
    if (source != nullptr && source_srgb && !destination_srgb) {
        target_description.Format = typed_view_format(destination_format, true);
    }
    if (destination_cube) {
        if (multisampled) {
            target_description.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY;
            target_description.Texture2DMSArray = {.FirstArraySlice = destination_face, .ArraySize = 1};
        } else {
            target_description.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
            target_description.Texture2DArray = {.MipSlice = destination_level, .FirstArraySlice = destination_face, .ArraySize = 1};
        }
    } else if (!multisampled) {
        target_description.Texture2D = {.MipSlice = destination_level};
    }
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target_view;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = device->CreateRenderTargetView(destination, &target_description, target_view.GetAddressOf());
    }
    if (result < 0) {
        Direct3D11Result::check(device, result, "Cannot create render target view");
        return;
    }
    auto const destination_width = static_cast<std::int32_t>(destination_description.Width);
    auto const destination_height = static_cast<std::int32_t>(destination_description.Height);
    auto const width = static_cast<float>(destination_width);
    auto const height = static_cast<float>(destination_height);
    auto const left = static_cast<float>(destination_position[0]) * (1.0f / width) * 2.0f - 1.0f;
    auto const top = static_cast<float>(destination_height - destination_position[1]) * (1.0f / height) * 2.0f - 1.0f;
    auto const right = static_cast<float>(destination_size[0] + destination_position[0]) * (1.0f / width) * 2.0f - 1.0f;
    auto const bottom = static_cast<float>(destination_height - destination_position[1] - destination_size[1]) * (1.0f / height) * 2.0f - 1.0f;
    auto source_left = 0.0f;
    auto source_top = 0.0f;
    auto source_right = 0.0f;
    auto source_bottom = 0.0f;
    if (source != nullptr) {
        auto const source_width = static_cast<std::int32_t>(source_description.Width);
        auto const source_height = static_cast<std::int32_t>(source_description.Height);
        auto const texel_width = 1.0f / static_cast<float>(source_width);
        auto const texel_height = 1.0f / static_cast<float>(source_height);
        source_left = static_cast<float>(source_position[0]) * texel_width;
        source_top = static_cast<float>(source_position[1]) * texel_height;
        source_right = static_cast<float>(source_position[0] + source_size[0]) * texel_width;
        source_bottom = static_cast<float>(source_position[1] + source_size[1]) * texel_height;
        if (half_texel_correction) {
            if ((destination_width & 1) != 0 && source_position[0] == 0 && source_size[0] == source_width && source_size[0] == (destination_width + 1) >> 1) {
                source_right += texel_width * -0.5f;
            }
            if ((destination_height & 1) != 0 && source_position[1] == 0 && source_size[1] == source_height &&
                source_size[1] == (destination_height + 1) >> 1) {
                source_bottom += texel_height * -0.5f;
            }
        }
    }
    auto* const quad_buffer = owner->quad_vertex_buffer.Get();
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    result = device_context->Map(quad_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (result < 0) {
        Direct3D11Result::check(device, result, "renderQuad: Cannot map vertex buffer");
        return;
    }
    std::array<float, 20> const vertices = {left,  top,    0.5f, source_left,  source_top,    left,  bottom, 0.5f, source_left,  source_bottom,
                                            right, top,    0.5f, source_right, source_top,    right, bottom, 0.5f, source_right, source_bottom};
    std::ranges::copy(vertices, static_cast<float*>(mapped.pData));
    device_context->Unmap(quad_buffer, 0);
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> previous_target;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> previous_depth;
    device_context->OMGetRenderTargets(1, previous_target.GetAddressOf(), previous_depth.GetAddressOf());
    UINT viewport_count = 1;
    D3D11_VIEWPORT previous_viewport = {};
    device_context->RSGetViewports(&viewport_count, &previous_viewport);
    D3D11_VIEWPORT const quad_viewport = {.TopLeftX = 0, .TopLeftY = 0, .Width = width, .Height = height, .MinDepth = 0, .MaxDepth = 1.0f};
    unbind_all_shader_resources();
    auto* const target = target_view.Get();
    device_context->OMSetRenderTargets(1, &target, nullptr);
    device_context->RSSetViewports(1, &quad_viewport);
    owner->bound_shader_resources[0] = nullptr;
    owner->bound_samplers[0] = nullptr;
    ++texture_bind_count;
    ++array_buffer_bind_count;
    if (source != nullptr) {
        auto* const view = source_view.Get();
        device_context->PSSetShaderResources(0, 1, &view);
        auto const scaled = source_size[0] != destination_size[0] || source_size[1] != destination_size[1];
        auto* const sampler = scaled ? owner->linear_clamp_sampler.Get() : owner->point_clamp_sampler.Get();
        device_context->PSSetSamplers(0, 1, &sampler);
    }
    program_switch_count += 2;
    device_context->VSSetShader(owner->quad_vertex_shader.Get(), nullptr, 0);
    device_context->PSSetShader(source != nullptr ? owner->quad_texture_pixel_shader.Get() : owner->quad_black_pixel_shader.Get(), nullptr, 0);
    if (owner->quad_input_layout.Get() != owner->bound_input_layout) {
        owner->bound_input_layout = owner->quad_input_layout.Get();
        ++vertex_array_bind_count;
        device_context->IASetInputLayout(owner->bound_input_layout);
    }
    if (owner->bound_vertex_buffers[0] != quad_buffer) {
        UINT const stride = 0x14;
        UINT const offset = 0;
        device_context->IASetVertexBuffers(0, 1, &quad_buffer, &stride, &offset);
        owner->bound_vertex_buffers[0] = quad_buffer;
    }
    owner->bound_vertex_shader = nullptr;
    owner->bound_pixel_shader = nullptr;
    set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    device_context->Draw(4, 0);
    ID3D11ShaderResourceView* const empty = nullptr;
    device_context->PSSetShaderResources(0, 1, &empty);
    auto* const restored = previous_target.Get();
    device_context->OMSetRenderTargets(1, &restored, previous_depth.Get());
    device_context->RSSetViewports(1, &previous_viewport);
    if (culling_was_enabled && owner->rasterizer_key.culling_disabled) {
        ASSERT((owner->state_flags & Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG) != 0);
        owner->state_flags -= Direct3D11Renderer::NO_BACK_FACE_CULL_FLAG;
        owner->rasterizer_key.culling_disabled = false;
        owner->rasterizer_dirty = true;
    }
}

void Direct3D11RendererContext::copy_texture_region(ID3D11Texture2D* source, ID3D11Texture2D* destination, D3D11_TEXTURE2D_DESC const& destination_description,
                                                    UINT destination_subresource, UINT destination_level, bool destination_cube, UINT destination_face,
                                                    std::array<std::int32_t, 2> const& source_position, std::array<std::int32_t, 2> const& size,
                                                    std::array<std::int32_t, 2> const& destination_position) const {
    auto* const owner = Direct3D11Renderer::instance();
    D3D11_TEXTURE2D_DESC source_description = {};
    source->GetDesc(&source_description);
    auto const source_width = static_cast<std::int32_t>(source_description.Width);
    auto const source_height = static_cast<std::int32_t>(source_description.Height);
    auto const destination_width = static_cast<std::int32_t>(destination_description.Width);
    auto const destination_height = static_cast<std::int32_t>(destination_description.Height);
    if (source_position[0] < 0 || size[0] < 0 || source_width < source_position[0] + size[0] || source_position[1] < 0 || size[1] < 0 ||
        source_height < source_position[1] + size[1] || destination_position[0] < 0 || destination_width < destination_position[0] + size[0] ||
        destination_position[1] < 0 || destination_height < destination_position[1] + size[1]) {
        log_warning("Invalid blit rect (sx=%d sy=%d w=%d h=%d sdw=%d sdh=%d dx=%d dy=%d ddw=%d ddh=%d)\n", source_position[0], source_position[1], size[0],
                    size[1], source_width, source_height, destination_position[0], destination_position[1], destination_width, destination_height);
    }
    auto const source_samples = source_description.SampleDesc.Count;
    auto const destination_samples = destination_description.SampleDesc.Count;
    auto const copy_with_quad = [&] {
        if ((destination_description.BindFlags & D3D11_BIND_RENDER_TARGET) == 0) {
            leveled_log()(LogLevel::error, "%s\n", "copyTexToTex not allowed for dst");
            return;
        }
        if ((source_description.BindFlags & D3D11_BIND_SHADER_RESOURCE) == 0) {
            leveled_log()(LogLevel::error, "%s\n", "copyTexToTex not allowed for src");
            return;
        }
        render_quad(source, destination, destination_description, destination_level, destination_cube, destination_face, source_position, size,
                    destination_position, size, false);
    };
    if (source_description.Format != destination_description.Format && !is_copy_compatible(source_description.Format, destination_description.Format)) {
        if (source_samples == 1 && is_quad_copy_format(source_description.Format)) {
            copy_with_quad();
            return;
        }
        log_detail("Cannot copy tex: Src Format: %d Dst Format: %d\n", static_cast<int>(source_description.Format),
                   static_cast<int>(destination_description.Format));
        ASSERT(false);
    }
    D3D11_BOX const box = {.left = static_cast<UINT>(source_position[0]),
                           .top = static_cast<UINT>(source_position[1]),
                           .front = 0,
                           .right = static_cast<UINT>(source_position[0] + size[0]),
                           .bottom = static_cast<UINT>(source_position[1] + size[1]),
                           .back = 1};
    if (source_samples == destination_samples) {
        ASSERT(source_samples == 1);
        device_context->CopySubresourceRegion(destination, destination_subresource, static_cast<UINT>(destination_position[0]),
                                              static_cast<UINT>(destination_position[1]), 0, source, 0, &box);
        return;
    }
    if (source_samples > 1 && destination_samples == 1) {
        auto const whole = source_position[0] == 0 && source_position[1] == 0 && size[0] == source_width && size[1] == source_height &&
                           destination_position[0] == 0 && destination_position[1] == 0 && size[0] == destination_width &&
                           size[1] == destination_height && source_description.Format == destination_description.Format;
        if (whole) {
            device_context->ResolveSubresource(destination, destination_subresource, source, 0, destination_description.Format);
            return;
        }
        auto resolve_description = source_description;
        resolve_description.SampleDesc = {.Count = 1, .Quality = 0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> resolved;
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = owner->device->CreateTexture2D(&resolve_description, nullptr, resolved.GetAddressOf());
        }
        if (result < 0) {
            leveled_log()(LogLevel::error, "%s\n", "Cannot create resolve texture");
            return;
        }
        device_context->ResolveSubresource(resolved.Get(), 0, source, 0, source_description.Format);
        device_context->CopySubresourceRegion(destination, destination_subresource, static_cast<UINT>(destination_position[0]),
                                              static_cast<UINT>(destination_position[1]), 0, resolved.Get(), 0, &box);
        return;
    }
    ASSERT(source_samples == 1 && destination_samples > 1);
    copy_with_quad();
}

void Direct3D11RendererContext::copy_frame_buffer_to_texture(FrameBuffer const* source_frame_buffer, ViewportRectangle const* rectangle, std::int32_t x_offset,
                                                            std::int32_t y_offset, Texture const* target_texture, std::int32_t level,
                                                            std::uint32_t cube_face) const {
    auto* const owner = Direct3D11Renderer::instance();
    auto const* const texture = static_cast<Direct3D11Texture const*>(target_texture);
    if (!has_flag(texture->flags, TextureFlag::render_target)) {
        log_error("D3D11: copyFrameBufferToTexture: tex is not rendertarget\n");
    }
    auto const* const source = static_cast<Direct3D11FrameBuffer const*>(source_frame_buffer);
    ID3D11RenderTargetView* view = nullptr;
    std::int32_t source_height = 0;
    if (source == nullptr) {
        view = owner->default_render_target_view.Get();
        source_height = back_buffer_size().height;
    } else {
        view = source->render_target_views[0].Get();
        source_height = source->height;
    }
    if (view == nullptr) {
        return;
    }
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source_texture;
    if (resource == nullptr || resource.As(&source_texture) < 0 || source_texture == nullptr) {
        return;
    }
    auto const& description = texture->description;
    auto const subresource = description.MipLevels * cube_face + static_cast<UINT>(level);
    std::array<std::int32_t, 2> const source_position = {rectangle->x, source_height - rectangle->y - rectangle->height};
    std::array<std::int32_t, 2> const size = {rectangle->width, rectangle->height};
    std::array<std::int32_t, 2> const destination_position = {x_offset, y_offset};
    copy_texture_region(source_texture.Get(), texture->texture.Get(), description, subresource, static_cast<UINT>(level),
                        has_flag(texture->flags, TextureFlag::cube_map), cube_face, source_position, size, destination_position);
}

void Direct3D11RendererContext::blit(FrameBuffer* source_frame_buffer, FrameBuffer* target_frame_buffer, std::array<std::int32_t, 2> const* position,
                                     std::array<std::int32_t, 2> const* size, std::array<std::int32_t, 2> const* destination) {
    auto* const owner = Direct3D11Renderer::instance();
    auto* const source = static_cast<Direct3D11FrameBuffer*>(source_frame_buffer);
    auto* const target = static_cast<Direct3D11FrameBuffer*>(target_frame_buffer);
    auto* const source_view = source != nullptr ? source->render_target_views[0].Get() : owner->default_render_target_view.Get();
    auto* target_view = owner->default_render_target_view.Get();
    if (target != nullptr) {
        target_view = target->render_target_views[0].Get();
        if (owner->alternate_frame_rendering) {
            target->clear_attachments_per_frame(owner->alternate_frame_rendering_frame);
        }
    }
    ASSERT(source_view != nullptr && target_view != nullptr);
    Microsoft::WRL::ComPtr<ID3D11Resource> source_resource;
    Microsoft::WRL::ComPtr<ID3D11Resource> target_resource;
    source_view->GetResource(source_resource.GetAddressOf());
    target_view->GetResource(target_resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source_texture;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> target_texture;
    if (source_resource == nullptr || target_resource == nullptr || source_resource.As(&source_texture) < 0 || target_resource.As(&target_texture) < 0) {
        return;
    }
    D3D11_TEXTURE2D_DESC target_description = {};
    target_texture->GetDesc(&target_description);
    copy_texture_region(source_texture.Get(), target_texture.Get(), target_description, 0, 0, false, 0, *position, *size, *destination);
}

void Direct3D11RendererContext::wait_for_event_query(ID3D11Query* query, bool flush) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (device_context->GetData(query, nullptr, 0, flush ? 0u : static_cast<UINT>(D3D11_ASYNC_GETDATA_DONOTFLUSH)) == S_OK) {
        return;
    }
    auto const start = System::milliseconds();
    auto result = device_context->GetData(query, nullptr, 0, 0);
    while (result != S_OK) {
        if (result != S_FALSE) {
            log_warning("Sync Error: %s\n", Direct3D11Result::text(owner->device.Get(), result).c_str());
            Direct3D11Result::handle_device_error(owner->device.Get(), result);
            return;
        }
        System::sleep(2);
        if (System::milliseconds() - start > 500) {
            return;
        }
        result = device_context->GetData(query, nullptr, 0, 0);
    }
}

void Direct3D11RendererContext::finish_frame() const {
    auto* const owner = Direct3D11Renderer::instance();
    if (owner->dxgi_device != nullptr) {
        return;
    }
    auto& queries = owner->frame_latency_queries;
    auto mode = frame_latency_mode();
    if (mode == FrameLatencyMode::triple_buffered && (queries[0] == nullptr || queries[1] == nullptr || queries[2] == nullptr)) {
        mode = FrameLatencyMode::double_buffered;
    }
    if (mode == FrameLatencyMode::double_buffered && (queries[0] == nullptr || queries[1] == nullptr)) {
        mode = FrameLatencyMode::single_buffered;
    }
    if (mode == FrameLatencyMode::single_buffered && queries[0] == nullptr) {
        mode = FrameLatencyMode::none;
    }
    if (mode == FrameLatencyMode::single_buffered) {
        device_context->End(queries[0].Get());
        device_context->Flush();
        wait_for_event_query(queries[0].Get(), false);
        return;
    }
    if (mode != FrameLatencyMode::double_buffered && mode != FrameLatencyMode::triple_buffered) {
        return;
    }
    auto& index = owner->frame_latency_index;
    auto const position = static_cast<std::size_t>(index);
    if (owner->frame_latency_pending[position] != 0) {
        wait_for_event_query(queries[position].Get(), false);
        owner->frame_latency_pending[position] = 0;
    }
    device_context->End(queries[position].Get());
    device_context->Flush();
    owner->frame_latency_pending[position] = 1;
    if (mode == FrameLatencyMode::double_buffered) {
        index ^= 1;
        return;
    }
    ++index;
    if (index > 2) {
        index = 0;
    }
}

void Direct3D11RendererContext::flush_commands() {
    device_context->Flush();
}

void Direct3D11RendererContext::make_current() {}

void Direct3D11RendererContext::unused_slot_twenty_three() {}

void Direct3D11RendererContext::unused_slot_twenty_four() {}

void Direct3D11RendererContext::done_current() {}

void Direct3D11RendererContext::relock(std::uint32_t count) {
    RendererContext::relock(count);
}

void Direct3D11RendererContext::lock() {
    mutex.lock();
    ++lock_count;
}

void Direct3D11RendererContext::unlock() {
    --lock_count;
    mutex.unlock();
}

void Direct3D11RendererContext::unbind_all_shader_resources() const {
    auto* const owner = Direct3D11Renderer::instance();
    if (device_context == nullptr) {
        return;
    }
    for (std::size_t slot = 0; slot < Direct3D11Renderer::SHADER_RESOURCE_SLOT_COUNT; ++slot) {
        auto& bound = owner->bound_shader_resources[slot];
        if (bound == nullptr) {
            continue;
        }
        bound = nullptr;
        ID3D11ShaderResourceView* const empty = nullptr;
        device_context->PSSetShaderResources(static_cast<UINT>(slot), 1, &empty);
    }
}

void Direct3D11RendererContext::unbind_shader_resource(ID3D11ShaderResourceView const* view) const {
    auto* const owner = Direct3D11Renderer::instance();
    if (device_context == nullptr || view == nullptr) {
        return;
    }
    for (std::size_t slot = 0; slot < Direct3D11Renderer::SHADER_RESOURCE_SLOT_COUNT; ++slot) {
        auto& bound = owner->bound_shader_resources[slot];
        if (bound != view) {
            continue;
        }
        bound = nullptr;
        ID3D11ShaderResourceView* const empty = nullptr;
        device_context->PSSetShaderResources(static_cast<UINT>(slot), 1, &empty);
    }
}

void Direct3D11RendererContext::bind_render_target(Direct3D11FrameBuffer* target, ViewportRectangle const* rectangle) {
    auto* const owner = Direct3D11Renderer::instance();
    auto const target_changes = target != owner->current_render_target && (target == nullptr || target->views_valid);
    auto const& cached = viewport_cache();
    auto const rectangle_changes = rectangle->x != cached.x || rectangle->y != cached.y || rectangle->width != cached.width || rectangle->height != cached.height;
    if (!target_changes && !rectangle_changes) {
        return;
    }
    ++framebuffer_bind_count;
    unbind_render_target_textures(target);
    if (target_changes) {
        owner->current_render_target = target;
        unbind_all_shader_resources();
        std::array<ID3D11RenderTargetView*, Direct3D11FrameBuffer::COLOR_ATTACHMENT_COUNT> views = {};
        UINT count = 0;
        ID3D11DepthStencilView* depth_stencil = nullptr;
        auto const attachment_mask = RenderTargetAttachmentBit::frame_buffer_usage;
        if (target == nullptr) {
            render_target_attachment_bits &= ~attachment_mask;
            views[0] = owner->default_render_target_view.Get();
            count = 1;
            depth_stencil = owner->default_depth_stencil_view.Get();
        } else {
            render_target_attachment_bits =
                (render_target_attachment_bits & ~attachment_mask) | (static_cast<RenderTargetAttachmentBit>(target->attachment_bits) & attachment_mask);
            if (owner->alternate_frame_rendering) {
                target->clear_attachments_per_frame(owner->alternate_frame_rendering_frame);
            }
            for (auto const& view : target->render_target_views) {
                if (view != nullptr) {
                    views[count] = view.Get();
                    ++count;
                }
            }
            depth_stencil = target->depth_stencil_view.Get();
        }
        device_context->OMSetRenderTargets(count, views.data(), depth_stencil);
    }
    set_viewport(rectangle);
    auto const* const current = get_render_target();
    BackBufferSize const size = current != nullptr ? BackBufferSize{.width = current->width, .height = current->height} : back_buffer_size();
    store_viewport_state(&size, rectangle);
}

void Direct3D11RendererContext::bind_default_render_target() {
    auto const& size = back_buffer_size();
    ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    bind_render_target(nullptr, &rectangle);
}

void Direct3D11RendererContext::unbind_frame_buffer(Direct3D11FrameBuffer const* frame_buffer) {
    if (Direct3D11Renderer::instance()->current_render_target != frame_buffer) {
        return;
    }
    bind_default_render_target();
}

}
