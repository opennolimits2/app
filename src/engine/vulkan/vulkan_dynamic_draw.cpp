#include "engine/vulkan/vulkan_dynamic_draw.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace engine::vulkan {

VulkanDynamicDraw::VulkanDynamicDraw() {
    auto* const renderer = VulkanRenderer::instance();
    set_storage_limit(std::max(MINIMUM_STORAGE_LIMIT, maximum_primitive_size()));
    write_offset = 0;
    auto const quad_count = vertex_capacity >> 2;
    std::vector<std::uint16_t> quad_indices(static_cast<std::size_t>(quad_count) * 6);
    for (std::uint32_t quad = 0; quad < quad_count; ++quad) {
        auto const first = static_cast<std::uint16_t>(quad * 4);
        auto* const indices = quad_indices.data() + static_cast<std::size_t>(quad) * 6;
        indices[0] = first;
        indices[1] = static_cast<std::uint16_t>(first + 1);
        indices[2] = static_cast<std::uint16_t>(first + 2);
        indices[3] = first;
        indices[4] = static_cast<std::uint16_t>(first + 2);
        indices[5] = static_cast<std::uint16_t>(first + 3);
    }
    std::vector<std::uint16_t> sequential_indices(vertex_capacity);
    for (std::uint32_t index = 0; index < vertex_capacity; ++index) {
        sequential_indices[index] = static_cast<std::uint16_t>(index);
    }
    auto const create_index_buffer = [renderer](std::vector<std::uint16_t> const& indices, VulkanBuffer& buffer) {
        auto const bytes = indices.size() * sizeof(std::uint16_t);
        auto created = VulkanBuffer::create(renderer->allocator_handle(), bytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                            VulkanBuffer::Access::device_preferred_host_write);
        if (!created.has_value()) {
            log_error("Failed to create index buffer\n");
            return;
        }
        renderer->uploader.upload_to_buffer(*created, 0, indices.data(), bytes);
        buffer = std::move(*created);
    };
    create_index_buffer(quad_indices, quad_index_buffer);
    create_index_buffer(sequential_indices, sequential_index_buffer);
}

VulkanDynamicDraw::~VulkanDynamicDraw() {
    auto* const renderer = VulkanRenderer::instance();
    if (renderer == nullptr) {
        return;
    }
    if (quad_index_buffer.valid()) {
        renderer->deletion_queue.retire(std::move(quad_index_buffer));
    }
    if (sequential_index_buffer.valid()) {
        renderer->deletion_queue.retire(std::move(sequential_index_buffer));
    }
}

bool VulkanDynamicDraw::set_primitive_mode(DynamicPrimitiveType primitive) {
    if (primitive_type != DynamicPrimitiveType::none || primitive == DynamicPrimitiveType::none) {
        return false;
    }
    auto const size = static_cast<std::uint32_t>(vertex_size);
    switch (primitive) {
    case DynamicPrimitiveType::triangles:
        primitive_size = size * 3;
        primitive_capacity = triangle_capacity;
        break;
    case DynamicPrimitiveType::quads:
        primitive_size = size << 2;
        primitive_capacity = vertex_capacity >> 2;
        break;
    case DynamicPrimitiveType::lines:
        primitive_size = size * 2;
        primitive_capacity = vertex_capacity >> 1;
        break;
    case DynamicPrimitiveType::points:
        primitive_size = size;
        primitive_capacity = vertex_capacity;
        break;
    default:
        primitive_size = size << 2;
        primitive_capacity = 1;
        break;
    }
    primitive_count = 0;
    vertex_count = 0;
    cursor = storage.data();
    return primitive_size != 0 && primitive_size <= storage_limit;
}

void VulkanDynamicDraw::begin_primitives(DynamicPrimitiveType primitive) {
    ASSERT(context != nullptr);
    if (!set_primitive_mode(primitive)) {
        return;
    }
    auto* const renderer = VulkanRenderer::instance();
    primitive_type = primitive;
    if (renderer->current_commands() == VK_NULL_HANDLE) {
        primitive_capacity = 0;
        return;
    }
    auto& ring = renderer->frame_ring;
    if (block.frame_serial != ring.frame_serial() || (storage_limit - write_offset) / primitive_size == 0) {
        block = {};
        write_offset = 0;
        if (auto const allocation = ring.allocate(storage_limit); allocation.has_value()) {
            block = {
                .buffer = allocation->buffer,
                .offset = allocation->offset,
                .data = reinterpret_cast<std::uint8_t*>(allocation->data),
                .frame_serial = ring.frame_serial(),
            };
        }
    }
    if (block.data == nullptr) {
        primitive_capacity = 0;
        return;
    }
    primitive_capacity = std::min(primitive_capacity, (storage_limit - write_offset) / primitive_size);
    cursor = block.data + write_offset;
}

void VulkanDynamicDraw::end_primitives() {
    if (primitive_type == DynamicPrimitiveType::none) {
        return;
    }
    cursor = storage.data();
    if (block.data != nullptr && primitive_count != 0) {
        auto const used = static_cast<std::uint32_t>(primitive_size * primitive_count);
        static_cast<VulkanRendererContext*>(context)->draw_dynamic_primitives(*this);
        write_offset = std::min((write_offset + 0xf + used) & ~0xfu, storage_limit);
    }
    primitive_type = DynamicPrimitiveType::none;
    primitive_capacity = 0;
    primitive_count = 0;
    vertex_count = 0;
    primitive_size = 0;
}

std::optional<std::uint32_t> VulkanDynamicDraw::input_layout_for(std::shared_ptr<VertexBufferBindSetup> const& bind_setup) {
    for (auto const& entry : input_layouts) {
        if (entry.bind_setup == bind_setup && entry.vertex_flags == vertex_flags) {
            return entry.input_layout;
        }
    }
    auto const created = create_input_layout(*bind_setup);
    if (!created.has_value()) {
        return std::nullopt;
    }
    auto const identifier = VulkanRenderer::instance()->input_layout_cache.identify(*created);
    std::move_backward(input_layouts.begin(), input_layouts.end() - 1, input_layouts.end());
    input_layouts.front() = {.bind_setup = bind_setup, .input_layout = identifier, .vertex_flags = vertex_flags};
    return identifier;
}

std::optional<VulkanInputLayout> VulkanDynamicDraw::create_input_layout(VertexBufferBindSetup const& bind_setup) const {
    auto const count = std::uint32_t{bind_setup.binding_count};
    if (count > MAXIMUM_ATTRIBUTES) {
        log_warning("Incompatible dynamicdraw: requires too many arrays: %d\n", static_cast<int>(count));
        return std::nullopt;
    }
    if (count == 0) {
        log_warning("Incompatible dynamicdraw: requires too few arrays: %d\n", 0);
        return std::nullopt;
    }
    auto const& vertex_elements = shader->setup.vertex_elements;
    VulkanInputLayout layout;
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const& binding = bind_setup.bindings[index];
        auto const attribute = std::uint32_t{binding.attribute};
        if (attribute >= Renderer::MAX_VERTEX_ATTRIB_ARRAYS) {
            log_warning("Incompatible dynamicdraw: unsupported vertex attribute (ArrayType = %d)\n", static_cast<int>(attribute));
            return std::nullopt;
        }
        std::size_t element = 0;
        while (element < vertex_elements.element_count && vertex_elements.elements[element].array != binding.array) {
            ++element;
        }
        if (element == vertex_elements.element_count) {
            log_warning("Incompatible dynamicdraw: requires unknown src: %d\n", 0);
            return std::nullopt;
        }
        auto const semantic = static_cast<Semantic>(vertex_elements.elements[element].semantic);
        switch (semantic) {
        case Semantic::position:
            if (position_components == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires vertex/pos");
                return std::nullopt;
            }
            layout.add_attribute(attribute, VulkanInputLayout::VERTEX_BINDING, position_components == 2 ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R32G32B32_SFLOAT,
                                 0);
            break;
        case Semantic::color:
            if (color_type == VertexColorFormat::none) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires color");
                return std::nullopt;
            }
            layout.add_attribute(attribute, VulkanInputLayout::VERTEX_BINDING,
                                 color_type == VertexColorFormat::floating_point ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM,
                                 static_cast<std::uint32_t>(color_offset));
            break;
        case Semantic::normal:
            if (!has_normal) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires normal");
                return std::nullopt;
            }
            layout.add_attribute(attribute, VulkanInputLayout::VERTEX_BINDING, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(normal_offset));
            break;
        case Semantic::first_texture_coordinate:
        case Semantic::second_texture_coordinate: {
            auto const first = semantic == Semantic::first_texture_coordinate;
            auto const components = first ? first_texcoord_components : second_texcoord_components;
            if (components == 0) {
                log_warning("Incompatible dynamicdraw: requires texcoord %d\n", first ? 0 : 1);
                return std::nullopt;
            }
            auto format = VK_FORMAT_R32G32_SFLOAT;
            if (components == 1) {
                format = VK_FORMAT_R32_SFLOAT;
            } else if (components == 3) {
                format = VK_FORMAT_R32G32B32_SFLOAT;
            } else if (components == 4) {
                format = VK_FORMAT_R32G32B32A32_SFLOAT;
            }
            layout.add_attribute(attribute, VulkanInputLayout::VERTEX_BINDING, format,
                                 static_cast<std::uint32_t>(first ? first_texcoord_offset : second_texcoord_offset));
            break;
        }
        default:
            log_warning("Incompatible dynamicdraw: requires unknown src: %d\n", static_cast<int>(semantic));
            return std::nullopt;
        }
    }
    return layout;
}

}
