#include "engine/opengl/opengl_draw.hpp"

#include "engine/allege.hpp"
#include "engine/engine.hpp"
#include "engine/entity_message_get_entity_tex.hpp"
#include "engine/entity_message_get_entity_video_tex.hpp"
#include "engine/index_list_cursor.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/opengl/gl_dynamic_draw.hpp"
#include "engine/opengl/gl_index_buffer.hpp"
#include "engine/opengl/gl_renderer_context.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/gl_texture.hpp"
#include "engine/opengl/gl_vertex_array.hpp"
#include "engine/opengl/instance_stream_binding.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/opengl/state_uniform_block.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader.hpp"
#include "engine/shadow.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <utility>
#include <variant>
#include <vector>

namespace engine::opengl {
namespace {
using lowlevelshader::ProgramParameterBinding;

std::array<std::uint16_t, 2> scaled_sky_color_stamps{};
constexpr std::uint8_t HIGHEST_ATTRIBUTE_LOCATION = 0xf;
constexpr GLint INSTANCE_ATTRIBUTE_COMPONENTS = 4;
constexpr GLsizei INSTANCE_ATTRIBUTE_STRIDE = 0x60;
constexpr std::uint64_t INSTANCE_ATTRIBUTE_COLUMN_BYTES = 0x10;
constexpr std::uint64_t LARGEST_UPLOADED_LIST = 0x7ffe;
constexpr std::uint64_t LARGEST_MAPPED_LIST_BYTES = 0xfffc;
constexpr std::uint64_t INDICES_PER_TRIANGLE = 3;
constexpr std::uint64_t INDEX_BYTES_PER_TRIANGLE = 6;

struct StateUniformRange {
    std::uint64_t begin = sizeof(StateUniformBlock);
    std::uint64_t end = 0;

    void update_state_uniform(Vector4<float>* destination, void const* source, std::size_t count);
    template <std::size_t count>
    void update_state_uniform(std::array<Vector4<float>, count>& destination, void const* source) {
        update_state_uniform(destination.data(), source, count);
    }
};


void StateUniformRange::update_state_uniform(Vector4<float>* destination, void const* source, std::size_t count) {
    auto const size = count * sizeof(Vector4<float>);
    if (std::memcmp(destination, source, size) == 0) {
        return;
    }
    std::memcpy(destination, source, size);
    auto const offset = static_cast<std::uint64_t>(reinterpret_cast<std::byte*>(destination) - reinterpret_cast<std::byte*>(&StateUniformBlock::instance()));
    begin = begin < offset ? begin : offset;
    auto const range_end = offset + size;
    end = end > range_end ? end : range_end;
}

bool take_state_change(RendererStateBit change) {
    auto& bits = renderer_state_bits();
    if (!has_flag(bits, change)) {
        return false;
    }
    bits &= ~change;
    return true;
}

void bind_array_buffer(GLuint buffer) {
    auto& bound = bound_array_buffer();
    if (bound == buffer) {
        return;
    }
    bound = buffer;
    ++array_buffer_bind_count;
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
}

void const* buffer_offset(std::uint64_t offset) {
    return reinterpret_cast<void const*>(offset);
}

void draw_elements(GLenum mode, std::uint64_t count, std::uint64_t offset, std::int32_t base_vertex) {
    if (base_vertex == 0) {
        glDrawElements(mode, static_cast<GLsizei>(count), GL_UNSIGNED_SHORT, buffer_offset(offset));
    } else {
        glDrawElementsBaseVertex(mode, static_cast<GLsizei>(count), GL_UNSIGNED_SHORT, buffer_offset(offset), base_vertex);
    }
    ++draw_call_count;
}

void bind_vertex_array(GLVertexArray* vertex_array) {
    auto& current = current_vertex_array;
    if (current == vertex_array) {
        return;
    }
    current = vertex_array;
    bound_element_buffer = vertex_array->element_buffer;
    ++vertex_array_bind_count;
    glBindVertexArray(vertex_array->name);
}

void bind_index_buffer(GLIndexBuffer* buffer) {
    if (bound_element_buffer != buffer->buffer_name) {
        bind_element_buffer(buffer->buffer_name);
    }
    if (buffer->upload_pending) {
        buffer->upload(nullptr, false);
    }
}

Vector4<float> const& scaled_sky_color(Vector4<float>& cache, Vector3<float> const& color, float fade, std::size_t stamp) {
    if (cache.w != fade) {
        cache.x = color.x * fade;
        cache.y = color.y * fade;
        cache.z = fade * color.z;
        cache.w = fade;
        scaled_sky_color_stamps[stamp] = 0;
    }
    return cache;
}

void copy_vectors(Vector4<float>* destination, void const* source, std::size_t count) {
    std::memcpy(destination, source, count * sizeof(Vector4<float>));
}

void write_uniform_array_item(UniformArrayItem const& item, Vector4<float>* values, float fade) {
    auto* const destination = values + item.destination;
    auto const parameter = item.parameter;
    auto const* matrices = MatrixState::current();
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
        copy_vectors(destination, &matrices->inverse_model_view_transposed, 4);
        break;
    case ProgramParameterBinding::matrix_inverse_transpose:
        copy_vectors(destination, &matrices->inverse_model_view, 4);
        break;
    case ProgramParameterBinding::matrix_model_view_inverse_transpose_row:
        copy_vectors(destination, &matrices->inverse_model_view.columns[3], 1);
        break;
    case ProgramParameterBinding::light_diffuse:
        ASSERT(parameter == 0);
        copy_vectors(destination, &scaled_sky_color(scaled_sky_color_gain(), sky_lighting().color_gain, fade, 0), 1);
        break;
    case ProgramParameterBinding::light_ambient:
        ASSERT(parameter == 0);
        copy_vectors(destination, &scaled_sky_color(scaled_sky_color_base(), sky_lighting().color_base, fade, 1), 1);
        break;
    case ProgramParameterBinding::material_color:
        copy_vectors(destination, &current_light_direction(), 1);
        break;
    case ProgramParameterBinding::material_workflow:
        copy_vectors(destination, &current_light_color(), 1);
        break;
    case ProgramParameterBinding::shadow_current_light_matrix:
        copy_vectors(destination, current_lights()[0]->transformation.columns.data(), 4);
        break;
    case ProgramParameterBinding::shadow_current_light_hq_offsets:
        copy_vectors(destination, soft_shadow_offsets(), 4);
        break;
    case ProgramParameterBinding::ambient_mask: {
        auto const& mip = reflection_cube_map_mip_parameters();
        *destination = {.x = fade, .y = mip.x, .z = mip.y, .w = 0};
        break;
    }
    default:
        std::abort();
    }
}

}

std::uint64_t GLRendererContext::draw_single_index_list(IndexList const& list, std::int32_t base_vertex) const {
    std::uint64_t drawn = 0;
    auto remaining = std::uint64_t{list.count};
    auto const* indices = list.indices;
    while (remaining != 0) {
        auto const count = remaining < LARGEST_UPLOADED_LIST ? remaining : LARGEST_UPLOADED_LIST;
        std::int64_t offset = 0;
        if (!index_stream_buffer->upload(count * sizeof(std::uint16_t), indices, &offset)) {
            break;
        }
        draw_elements(GL_TRIANGLES, count, static_cast<std::uint64_t>(offset), base_vertex);
        drawn_index_count += count;
        drawn += count;
        indices += count;
        remaining -= count;
    }
    return drawn;
}

namespace {

std::uint64_t draw_merged_index_lists(RenderQueue const* queue, std::size_t list_count, std::int32_t base_vertex) {
    std::uint64_t total = 0;
    for (auto index = list_count; index > 0; --index) {
        total += queue->index_lists[index - 1].count;
    }
    if (total == 0) {
        return 0;
    }
    drawn_index_count += total;
    IndexListCursor cursor;
    auto remaining = total;
    while (remaining != 0) {
        auto const wanted = remaining * sizeof(std::uint16_t);
        auto const bytes = wanted < LARGEST_MAPPED_LIST_BYTES ? wanted : LARGEST_MAPPED_LIST_BYTES;
        std::uint64_t mapped_size = 0;
        std::uint64_t offset = 0;
        auto* const mapped = index_stream_buffer->map(bytes, bytes, &mapped_size, &offset);
        if (mapped == nullptr) {
            break;
        }
        auto const capacity = mapped_size / INDEX_BYTES_PER_TRIANGLE * INDICES_PER_TRIANGLE;
        auto const count = capacity < remaining ? capacity : remaining;
        queue->copy_index_lists(&cursor, count, mapped);
        if (!index_stream_buffer->commit(count * sizeof(std::uint16_t))) {
            break;
        }
        remaining -= count;
        draw_elements(GL_TRIANGLES, count, offset, base_vertex);
    }
    return total;
}

void draw_generated_strips(RenderQueue const* queue, std::int32_t base_vertex) {
    auto first = queue->generated_first;
    auto const end = queue->generated_end;
    if (end <= first) {
        return;
    }
    auto remaining = end - first;
    auto const strip_buffer = strip_index_buffer;
    if (bound_element_buffer != strip_buffer) {
        bind_element_buffer(strip_buffer);
    }
    while (true) {
        if (first < generated_index_first() || generated_index_end() < first + INDICES_PER_TRIANGLE) {
            generate_transparent_face_indices(first, LARGEST_UPLOADED_LIST, index_scratch);
            drawn_index_count = generated_index_end() - first + drawn_index_count;
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(LARGEST_MAPPED_LIST_BYTES), nullptr, GL_STREAM_DRAW);
            glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0,
                            static_cast<GLsizeiptr>((generated_index_end() - generated_index_first()) * sizeof(std::uint16_t)),
                            index_scratch);
        }
        auto const offset = (first - generated_index_first()) * sizeof(std::uint16_t);
        auto const available = generated_index_end() - first;
        auto const count = available < remaining ? available : remaining;
        draw_elements(GL_TRIANGLES, count, offset, base_vertex);
        auto const previous = remaining;
        remaining -= count;
        first += count;
        if (previous <= available) {
            return;
        }
    }
}

}

std::uint64_t GLRendererContext::draw_index_ranges(RenderQueue const* queue, std::int32_t base_vertex) const {
    std::uint64_t drawn = 0;
    for (auto const* range = queue->index_ranges.data(); range != queue->index_ranges_end; ++range) {
        auto const count = std::uint64_t{range->count};
        if (count == 0) {
            continue;
        }
        auto* const buffer = static_cast<GLIndexBuffer*>(range->buffer);
        if (bound_element_buffer != buffer->buffer_name) {
            bind_element_buffer(buffer->buffer_name);
        }
        if (buffer->upload_pending) {
            buffer->upload(this, false);
        }
        auto const offset = std::uint64_t{range->first} * sizeof(std::uint16_t);
        if (!instanced_drawing) {
            draw_elements(GL_TRIANGLES, count, offset, base_vertex);
            drawn = count + drawn;
            continue;
        }
        auto const instances = static_cast<std::int64_t>(InstanceStreamBinding::instance().instances);
        if (base_vertex == 0) {
            glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_SHORT, buffer_offset(offset),
                                    static_cast<GLsizei>(instances));
        } else {
            glDrawElementsInstancedBaseVertex(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_SHORT, buffer_offset(offset),
                                              static_cast<GLsizei>(instances), base_vertex);
        }
        drawn = static_cast<std::uint64_t>(instances) * count + drawn;
        ++draw_call_count;
    }
    return drawn;
}

std::uint64_t GLRendererContext::draw_strips(RenderQueue const* queue, std::int32_t base_vertex, std::uint64_t drawn) const {
    for (std::uint64_t index = 0; index < queue->strip_count; ++index) {
        auto const& strip = queue->strips[index];
        auto const count = std::uint64_t{strip.count};
        if (count < INDICES_PER_TRIANGLE) {
            continue;
        }
        drawn = drawn + count * INDICES_PER_TRIANGLE - 6;
        static_cast<GLIndexBuffer*>(strip.buffer)->bind(this);
        draw_elements(GL_TRIANGLE_STRIP, count, std::uint64_t{strip.first} * sizeof(std::uint16_t), base_vertex);
    }
    return drawn;
}

void write_uniform_array_entries(EnvironmentUniforms const& uniforms, GameObject const* object) {
    auto fade = 1.0f;
    if (!instanced_drawing) {
        fade = object == nullptr ? default_sky_light_factor() : object->sky_light_factor;
    }
    for (auto const& group : uniforms.groups) {
        auto& array = pending_uniform_arrays()[group.array];
        if (array.count != 0) {
            array.pending = true;
        }
        auto* const values = pending_uniform_values()[group.array].data();
        for (auto const& item : group.items) {
            write_uniform_array_item(item, values, fade);
        }
        for (auto const& state : group.states) {
            std::int32_t count = 0;
            auto const* source = program_environment_state(static_cast<std::int32_t>(state.state), state.parameters, object, &count);
            if (count >= 1) {
                copy_vectors(values + state.destination, source, static_cast<std::size_t>(count));
            }
        }
    }
}

void GLVertexBuffer::bind(GLRendererContext const*, std::shared_ptr<VertexBufferBindSetup> const& bind_setup, InstanceStreamBinding const* instances) {
    if (upload_pending) {
        upload_pending = false;
        auto const size = std::uint64_t{stride} * static_cast<std::uint64_t>(std::int64_t{vertex_count});
        bind_array_buffer(buffer_name);
        set_memory_size(size);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(size), vertices.empty() ? nullptr : vertices.data(), draw_usage);
        if (!vertices.empty() && !has_flag(usage, VertexBufferUsage::retain_vertices)) {
            vertices = {};
        }
    }
    for (auto const& entry : bind_setup_vertex_arrays) {
        if (entry.bind_setup.get() != bind_setup.get()) {
            continue;
        }
        auto* const vertex_array = entry.vertex_array.get();
        bind_vertex_array(vertex_array);
        if (instances == nullptr || vertex_array->instance_binding == instances->offset) {
            return;
        }
        bind_array_buffer(instances->buffer);
        auto const offset = std::uint64_t{instances->offset};
        for (std::size_t column = 0; column < bind_setup->instance_attributes.size(); ++column) {
            auto const location = static_cast<GLuint>(static_cast<std::int8_t>(bind_setup->instance_attributes[column]));
            glVertexAttribPointer(location, INSTANCE_ATTRIBUTE_COMPONENTS, GL_FLOAT, 0, INSTANCE_ATTRIBUTE_STRIDE,
                                  buffer_offset(offset + column * INSTANCE_ATTRIBUTE_COLUMN_BYTES));
        }
        vertex_array->instance_binding = instances->offset;
        return;
    }
    auto const mask = bind_setup->attribute_mask;
    auto vertex_array = std::make_unique<GLVertexArray>();
    bind_vertex_array(vertex_array.get());
    set_attribute_pointers(*bind_setup, buffer_name, instances);
    set_vertex_attribute_arrays(mask, mask);
    if (instances != nullptr) {
        vertex_array->instance_binding = instances->offset;
    }
    bind_setup_vertex_arrays.push_back(
        {.bind_setup = bind_setup, .vertex_array = std::move(vertex_array)});
}

void GLVertexBuffer::set_attribute_pointers(VertexBufferBindSetup const& bind_setup, GLuint buffer, InstanceStreamBinding const* instances) const {
    bind_array_buffer(buffer);
    auto const count = bind_setup.binding_count;
    auto const vertex_stride = stride;
    for (std::size_t index = 0; index < count; ++index) {
        auto const& binding = bind_setup.bindings[index];
        ASSERT(binding.attribute <= HIGHEST_ATTRIBUTE_LOCATION);
        auto const& format = attribute_formats.data()[binding.array];
        glVertexAttribPointer(binding.attribute, format.size, format.type, format.normalized, vertex_stride,
                              buffer_offset(array_offsets.data()[binding.array]));
    }
    if (instances == nullptr) {
        return;
    }
    bind_array_buffer(instances->buffer);
    auto const offset = std::uint64_t{instances->offset};
    for (std::size_t column = 0; column < bind_setup.instance_attributes.size(); ++column) {
        auto const location = static_cast<GLuint>(static_cast<std::int8_t>(bind_setup.instance_attributes[column]));
        glVertexAttribPointer(location, INSTANCE_ATTRIBUTE_COMPONENTS, GL_FLOAT, 0, INSTANCE_ATTRIBUTE_STRIDE,
                              buffer_offset(offset + column * INSTANCE_ATTRIBUTE_COLUMN_BYTES));
        glVertexAttribDivisor(location, 1);
    }
}

bool GLDynamicDraw::set_attribute_pointers(VertexBufferBindSetup const& bind_setup) const {
    auto const& vertex_elements = shader->setup.vertex_elements;
    auto const count = std::size_t{bind_setup.binding_count};
    auto const base = vertex_data_offset + stream_offset;
    for (std::size_t index = 0; index < count; ++index) {
        auto const& binding = bind_setup.bindings[index];
        auto const array = binding.array;
        auto const location = binding.attribute;
        auto const element_count = std::size_t{vertex_elements.element_count};
        std::size_t element = 0;
        while (element < element_count && array != vertex_elements.elements.data()[element].array) {
            ++element;
        }
        if (element == element_count) {
            log_at_level(LogLevel::warning)("Incompatible dynamicdraw: requires unknown src: %d\n", 0);
            return false;
        }
        auto const type = static_cast<Semantic>(vertex_elements.elements.data()[element].semantic);
        GLint size = 0;
        GLenum component_type = GL_FLOAT;
        GLboolean normalized = 0;
        std::int64_t offset = 0;
        switch (type) {
        case Semantic::position:
            if (position_components == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires vertex/pos");
                return false;
            }
            size = position_components == 2 ? 4 : 3;
            break;
        case Semantic::color:
            if (color_type == VertexColorFormat::floating_point) {
                size = 4;
                offset = color_offset;
                break;
            }
            if (color_type == VertexColorFormat::none) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires color");
                return false;
            }
            size = 4;
            component_type = GL_UNSIGNED_BYTE;
            normalized = 1;
            offset = color_offset;
            break;
        case Semantic::normal:
            if (!has_normal) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires normal");
                return false;
            }
            size = 3;
            offset = normal_offset;
            break;
        case Semantic::first_texture_coordinate:
        case Semantic::second_texture_coordinate: {
            auto const texcoord = type == Semantic::first_texture_coordinate ? 0 : 1;
            size = texcoord == 0 ? first_texcoord_components : second_texcoord_components;
            if (size == 0) {
                log_at_level(LogLevel::warning)("Incompatible dynamicdraw: requires texcoord %d\n", texcoord);
                return false;
            }
            offset = texcoord == 0 ? first_texcoord_offset : second_texcoord_offset;
            break;
        }
        default:
            log_at_level(LogLevel::warning)("Incompatible dynamicdraw: requires unknown src: %d\n", static_cast<std::int32_t>(type));
            return false;
        }
        if (location > HIGHEST_ATTRIBUTE_LOCATION) {
            log_at_level(LogLevel::warning)("DynamicDraw: unknown array type: %d\n", location);
            return false;
        }
        glVertexAttribPointer(location, size, component_type, normalized, static_cast<GLsizei>(vertex_size),
                              buffer_offset(base + static_cast<std::uint64_t>(offset)));
    }
    return true;
}

std::uint64_t GLDynamicDraw::draw(GLRendererContext const*, VertexBufferBindSetup const& bind_setup) {
    auto const mask = bind_setup.attribute_mask;
    std::size_t index = 0;
    while (index < vertex_arrays.size() && vertex_arrays[index].attribute_mask != mask) {
        ++index;
    }
    if (index == vertex_arrays.size()) {
        index = 0;
        auto oldest = use_counter - vertex_arrays[0].last_use;
        for (std::size_t candidate = 1; candidate < vertex_arrays.size(); ++candidate) {
            auto const age = use_counter - vertex_arrays[candidate].last_use;
            if (age > oldest) {
                oldest = age;
                index = candidate;
            }
        }
    }
    ++use_counter;
    auto& entry = vertex_arrays[index];
    entry.last_use = use_counter;
    bind_vertex_array(entry.vertex_array.get());
    auto const changed = entry.attribute_mask ^ mask;
    if (changed != 0) {
        set_vertex_attribute_arrays(changed, mask);
        entry.attribute_mask = mask;
    }
    vertex_stream->bind();
    if (!set_attribute_pointers(bind_setup)) {
        leveled_log()(LogLevel::warning, "%s\n", "DynamicDraw: cannot bind");
        return 0;
    }
    std::int32_t count = 0;
    switch (primitive_type) {
    case DynamicPrimitiveType::triangles:
        count = static_cast<std::int32_t>(primitive_count * INDICES_PER_TRIANGLE);
        bind_index_buffer(indices.get());
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr);
        break;
    case DynamicPrimitiveType::quads:
        bind_index_buffer(quad_indices.get());
        count = static_cast<std::int32_t>(primitive_count * INDICES_PER_TRIANGLE * 2);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr);
        break;
    case DynamicPrimitiveType::lines:
        bind_index_buffer(indices.get());
        count = static_cast<std::int32_t>(primitive_count * 2);
        glDrawElements(GL_LINES, count, GL_UNSIGNED_SHORT, nullptr);
        break;
    case DynamicPrimitiveType::points:
        bind_index_buffer(indices.get());
        count = static_cast<std::int32_t>(primitive_count);
        glDrawElements(GL_POINTS, count, GL_UNSIGNED_SHORT, nullptr);
        break;
    case DynamicPrimitiveType::triangle_strip:
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        break;
    default:
        return 0;
    }
    ++draw_call_count;
    return static_cast<std::uint64_t>(std::int64_t{count});
}

std::uint64_t GLRendererContext::draw_render_queue(RenderQueue const* queue, std::shared_ptr<VertexBufferBindSetup> const& bind_setup) const {
    upload_pending_uniform_arrays();
    auto const* layout = queue->layout;
    static_cast<GLVertexBuffer*>(layout->vertex_buffer.get())->bind(this, bind_setup, instanced_drawing ? &InstanceStreamBinding::instance() : nullptr);
    auto const base_vertex = layout->base_vertex;
    auto const list_count = static_cast<std::size_t>(queue->index_lists_end - queue->index_lists.data());
    std::uint64_t drawn = 0;
    if (list_count == 1) {
        drawn = draw_single_index_list(queue->index_lists[0], base_vertex);
    } else if (list_count > 1) {
        drawn = draw_merged_index_lists(queue, list_count, base_vertex);
    }
    draw_generated_strips(queue, base_vertex);
    drawn = draw_index_ranges(queue, base_vertex) + drawn;
    return draw_strips(queue, base_vertex, drawn);
}

void apply_state_uniform_group(DrawCommand const& draw) {
    if (draw.state_parameters.empty()) {
        return;
    }
    if (auto request = draw.state_matrix_request; request != MatrixStateBit{}) {
        update_matrix_state(request);
    }
    auto& block = StateUniformBlock::instance();
    StateUniformRange range;
    for (auto const& current : draw.state_parameters) {
        switch (current.state) {
        case ProgramParameterBinding::matrix_projection:
            if (take_state_change(RendererStateBit::projection)) {
                range.update_state_uniform(block.proj, &proj_state());
            }
            break;
        case ProgramParameterBinding::matrix_view_projection:
            range.update_state_uniform(block.view_proj, &view_proj_state());
            break;
        case ProgramParameterBinding::matrix_previous_frame_view_projection:
            range.update_state_uniform(block.prev_frame_view_proj, &SceneMatrixState::instance().previous_view_projection_transposed);
            break;
        case ProgramParameterBinding::matrix_view:
            range.update_state_uniform(block.view, &SceneMatrixState::instance().view_state);
            break;
        case ProgramParameterBinding::eye_to_world3:
            range.update_state_uniform(block.eye_to_world3, inverse_model_view_transposed_environment());
            break;
        case ProgramParameterBinding::light_position:
            range.update_state_uniform(&block.light_position, &light_position_state(), 1);
            break;
        case ProgramParameterBinding::clip_plane:
            if (take_state_change(RendererStateBit::clip_plane)) {
                range.update_state_uniform(&block.clip_plane, &clip_plane_state(), 1);
            }
            break;
        case ProgramParameterBinding::ndc_to_window_coordinate_conversion:
            if (screen_texture_parameters_dirty) {
                update_screen_texture_parameters();
            } else if (!has_flag(renderer_state_bits(), RendererStateBit::ndc_to_wincoord)) {
                break;
            }
            renderer_state_bits() &= ~RendererStateBit::ndc_to_wincoord;
            range.update_state_uniform(&block.ndc_to_wincoord, &ScreenTextureParameters::instance().half_size_and_center, 1);
            break;
        case ProgramParameterBinding::shadow_matrices:
            if (take_state_change(RendererStateBit::shadow_matrices)) {
                range.update_state_uniform(block.shadow_matrices, &shadow_matrices_state());
            }
            break;
        case ProgramParameterBinding::shadow_consts:
            if (take_state_change(RendererStateBit::shadow_constants)) {
                range.update_state_uniform(block.shadow_consts, &shadow_consts_state());
            }
            break;
        case ProgramParameterBinding::shadow_hq_offsets:
            if (take_state_change(RendererStateBit::shadow_sample_offsets)) {
                range.update_state_uniform(block.shadow_hq_offsets, shadow_sample_offsets_constant.data());
            }
            break;
        case ProgramParameterBinding::view_world_position:
            if (take_state_change(RendererStateBit::view_world_position)) {
                range.update_state_uniform(&block.view_world_pos, &view_world_pos_state(), 1);
            }
            break;
        case ProgramParameterBinding::user_vector: {
            auto const vectors = static_cast<std::int32_t>(current.register_count);
            if (vectors < 1) {
                break;
            }
            auto const index = static_cast<std::int32_t>(current.register_index);
            range.update_state_uniform(block.user_global.data() + index, program_environment_parameters() + index,
                                 static_cast<std::size_t>(vectors));
            break;
        }
        default:
            std::abort();
        }
    }
    if (range.begin < range.end) {
        upload_uniform_buffer();
    }
}

void upload_uniform_entries(EnvironmentUniforms const& uniforms, GameObject const* object) {
    for (auto const& entry : uniforms.locations) {
        std::int32_t count = 0;
        auto const* values = engine::program_environment_state(static_cast<std::int32_t>(entry.state), entry.parameters, object, &count);
        glUniform4fv(entry.location, count, values);
    }
}

void apply_object_uniforms(DrawCommand const& draw, GameObject const* object) {
    auto request = draw.object_matrix_request;
    if (request != MatrixStateBit{}) {
        engine::update_matrix_state(request);
    }
    write_uniform_array_entries(draw.object_uniforms, object);
    upload_uniform_entries(draw.object_uniforms, object);
}

namespace {

void mark_uniform_array_pending(std::int32_t array) {
    auto& pending = pending_uniform_arrays()[static_cast<std::size_t>(array)];
    if (pending.count != 0) {
        pending.pending = true;
    }
}

Vector4<float>* uniform_destination(std::int32_t array, std::int32_t destination) {
    return pending_uniform_values()[static_cast<std::size_t>(array)].data() + destination;
}

struct QueueCommandApplier {
    RenderQueue const* queue;
    GameObject const* object;

    void operator()(EntityParametersCommand const& command) const {
        auto const* source = queue->entity_parameters.get();
        if (source == nullptr) {
            return;
        }
        auto const first = command.first;
        auto const count = command.count;
        if (first + count > source->values.size()) {
            return;
        }
        auto const array = static_cast<std::int32_t>(command.array);
        if (static_cast<std::int32_t>(count) >= 1) {
            auto* destination = uniform_destination(array, command.destination);
            auto const* values = source->values.data() + first;
            for (std::uint64_t index = 0; index < count; ++index) {
                destination[index] = values[index];
            }
        }
        mark_uniform_array_pending(array);
    }

    void operator()(FadeCommand const& command) const {
        auto const array = static_cast<std::int32_t>(command.array);
        auto const packed = queue->packed_fade;
        if (packed_fade_value != packed) {
            set_packed_fade_parameters(packed);
        }
        *uniform_destination(array, command.destination) = fade_uniform();
        mark_uniform_array_pending(array);
    }

    void operator()(EntityTextureCommand const& command) const {
        if (object == nullptr) {
            return;
        }
        EntityMessageGetEntityTex message{GameObjectMessageType::texture, command.value, command.flags};
        const_cast<GameObject*>(object)->handle_message(&message);
        if (auto const* texture = message.texture.get(); texture != nullptr) {
            static_cast<GLTexture const*>(texture)->bind_to_unit(static_cast<std::int32_t>(command.unit), command.with_sampler);
        }
    }

    void operator()(AnimatedTextureCommand const& command) const {
        auto const count = static_cast<std::uint32_t>(command.textures.size());
        auto const selected = object != nullptr ? object->animation_frame() : 0;
        std::uint32_t frame = 0;
        if (selected != 0) {
            frame = selected - 1 < count ? selected - 1 : (selected - 1) % count;
        } else {
            frame = static_cast<std::uint32_t>(shader_time * command.frequency) % count;
        }
        static_cast<GLTexture const*>(command.textures[frame])->bind_to_unit(static_cast<std::int32_t>(command.unit), command.with_sampler);
    }

    void operator()(EntityVideoTextureCommand const& command) const {
        if (object == nullptr) {
            return;
        }
        auto const unit = static_cast<std::int32_t>(command.unit);
        EntityMessageGetEntityVideoTex message{GameObjectMessageType::slot_texture, command.value};
        const_cast<GameObject*>(object)->handle_message(&message);
        if (auto const* texture = message.first_texture.get(); texture != nullptr) {
            static_cast<GLTexture const*>(texture)->bind_to_unit(unit, command.with_sampler);
        }
        if (auto const* texture = message.second_texture.get(); texture != nullptr) {
            static_cast<GLTexture const*>(texture)->bind_to_unit(unit + 1, command.with_sampler);
        }
    }

    void operator()(ObjectTextureCommand const& command) const {
        if (object == nullptr) {
            return;
        }
        auto const* texture = object->object_texture.get();
        if (texture == nullptr) {
            return;
        }
        static_cast<GLTexture const*>(texture)->bind_to_unit(static_cast<std::int32_t>(command.unit), command.with_sampler);
    }
};
}

void apply_material_parameters(void const*, RenderQueue const* queue, std::vector<QueueCommand> const& commands, GameObject const* object) {
    QueueCommandApplier const applier{.queue = queue, .object = object};
    for (auto const& command : commands) {
        std::visit(applier, command);
    }
}
}
