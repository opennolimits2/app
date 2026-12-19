#include "engine/dx11/direct3d11_dynamic_draw.hpp"

#include "engine/allege.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/dx11/shared_direct3d11_input_layout.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vertex_elements.hpp"

#include <algorithm>
#include <mutex>
#include <vector>

namespace engine::dx11 {

Direct3D11DynamicDraw::Direct3D11DynamicDraw() {
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device = renderer->device.Get();
    set_storage_limit(std::max(MINIMUM_STORAGE_LIMIT, maximum_primitive_size()));
    write_offset = 0;
    vertex_buffer_index = 0;
    for (auto& buffer : vertex_buffers) {
        D3D11_BUFFER_DESC const description = {
            .ByteWidth = storage_limit,
            .Usage = D3D11_USAGE_DYNAMIC,
            .BindFlags = D3D11_BIND_VERTEX_BUFFER,
            .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
            .MiscFlags = 0,
            .StructureByteStride = 0,
        };
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateBuffer(&description, nullptr, buffer.GetAddressOf());
        }
        Direct3D11Result::check(device, result, nullptr);
    }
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
    auto const create_index_buffer = [device](std::vector<std::uint16_t> const& indices, Microsoft::WRL::ComPtr<ID3D11Buffer>& buffer) {
        D3D11_BUFFER_DESC const description = {
            .ByteWidth = static_cast<UINT>(indices.size() * sizeof(std::uint16_t)),
            .Usage = D3D11_USAGE_IMMUTABLE,
            .BindFlags = D3D11_BIND_INDEX_BUFFER,
            .CPUAccessFlags = 0,
            .MiscFlags = 0,
            .StructureByteStride = 0,
        };
        D3D11_SUBRESOURCE_DATA const data = {.pSysMem = indices.data(), .SysMemPitch = 0, .SysMemSlicePitch = 0};
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateBuffer(&description, &data, buffer.GetAddressOf());
        }
        Direct3D11Result::check(device, result, "Failed to create index buffer");
    };
    create_index_buffer(quad_indices, quad_index_buffer);
    std::vector<std::uint16_t> sequential_indices(vertex_capacity);
    for (std::uint32_t index = 0; index < vertex_capacity; ++index) {
        sequential_indices[index] = static_cast<std::uint16_t>(index);
    }
    create_index_buffer(sequential_indices, sequential_index_buffer);
}

Direct3D11DynamicDraw::~Direct3D11DynamicDraw() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    RendererContextLock const context_lock(renderer);
    renderer->unbind_index_buffer(sequential_index_buffer.Get());
    renderer->unbind_index_buffer(quad_index_buffer.Get());
}

bool Direct3D11DynamicDraw::set_primitive_mode(DynamicPrimitiveType primitive) {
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

void Direct3D11DynamicDraw::begin_primitives(DynamicPrimitiveType primitive) {
    ASSERT(context != nullptr);
    if (!set_primitive_mode(primitive)) {
        return;
    }
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device_context = static_cast<Direct3D11RendererContext*>(context)->device_context.Get();
    auto remaining = (storage_limit - write_offset) / primitive_size;
    auto discard = false;
    if (remaining == 0) {
        write_offset = 0;
        remaining = storage_limit / primitive_size;
        auto& query = event_queries[static_cast<std::size_t>(vertex_buffer_index)];
        if (query == nullptr) {
            renderer->create_event_query(query);
        }
        device_context->End(query.Get());
        ++vertex_buffer_index;
        if (vertex_buffer_index == static_cast<std::int32_t>(VERTEX_BUFFER_COUNT)) {
            vertex_buffer_index = 0;
        }
        auto* const next = event_queries[static_cast<std::size_t>(vertex_buffer_index)].Get();
        if (next == nullptr || device_context->GetData(next, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) {
            discard = true;
        }
    }
    primitive_capacity = std::min(primitive_capacity, remaining);
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    auto* const buffer = vertex_buffers[static_cast<std::size_t>(vertex_buffer_index)].Get();
    Direct3D11Result::check(renderer->device.Get(),
                            device_context->Map(buffer, 0, discard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &mapped), "Cannot map buffer");
    cursor = static_cast<std::uint8_t*>(mapped.pData) + write_offset;
    primitive_type = primitive;
}

void Direct3D11DynamicDraw::end_primitives() {
    if (primitive_type == DynamicPrimitiveType::none) {
        return;
    }
    auto* const device_context = static_cast<Direct3D11RendererContext*>(context)->device_context.Get();
    auto* const buffer = vertex_buffers[static_cast<std::size_t>(vertex_buffer_index)].Get();
    if (buffer != nullptr) {
        device_context->Unmap(buffer, 0);
    }
    cursor = storage.data();
    if (buffer != nullptr && primitive_count != 0) {
        if (shader != nullptr) {
            context->dynamic_draw = this;
            auto const rendered = shader->flush_render_state(context);
            context->dynamic_draw = nullptr;
            rendered_index_count += rendered;
        }
        write_offset = std::min((write_offset + 0xf + primitive_size * primitive_count) & ~0xfu, storage_limit);
    }
    primitive_type = DynamicPrimitiveType::none;
    primitive_capacity = 0;
    primitive_count = 0;
    vertex_count = 0;
    primitive_size = 0;
}

std::shared_ptr<SharedDirect3D11InputLayout> Direct3D11DynamicDraw::create_input_layout(VertexBufferBindSetup const& bind_setup) const {
    auto const count = std::uint32_t{bind_setup.binding_count};
    if (count > MAXIMUM_ATTRIBUTES) {
        log_warning("Incompatible dynamicdraw: requires too many arrays: %d\n", static_cast<int>(count));
        return {};
    }
    if (count == 0) {
        log_warning("Incompatible dynamicdraw: requires too few arrays: %d\n", 0);
        return {};
    }
    auto const& vertex_elements = shader->setup.vertex_elements;
    std::vector<D3D11_INPUT_ELEMENT_DESC> elements;
    std::uint32_t mask = 0;
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const& binding = bind_setup.bindings[index];
        auto const attribute = std::uint32_t{binding.attribute};
        if (attribute >= Direct3D11Renderer::MAX_VERTEX_ATTRIB_ARRAYS) {
            log_warning("Incompatible dynamicdraw: unsupported vertex attribute (ArrayType = %d)\n", static_cast<int>(attribute));
            return {};
        }
        std::size_t element = 0;
        while (element < vertex_elements.element_count && vertex_elements.elements[element].array != binding.array) {
            ++element;
        }
        if (element == vertex_elements.element_count) {
            log_warning("Incompatible dynamicdraw: requires unknown src: %d\n", 0);
            return {};
        }
        auto const semantic = static_cast<Semantic>(vertex_elements.elements[element].semantic);
        switch (semantic) {
        case Semantic::position:
            if (position_components == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires vertex/pos");
                return {};
            }
            if (attribute != 0) {
                log_warning("Incompatible dynamicdraw: position must be v0, it is v%d\n", static_cast<int>(attribute));
                return {};
            }
            elements.push_back(SharedDirect3D11InputLayout::attribute_element(
                attribute, position_components == 2 ? DXGI_FORMAT_R32G32B32A32_FLOAT : DXGI_FORMAT_R32G32B32_FLOAT, 0, 0));
            break;
        case Semantic::color:
            if (color_type == VertexColorFormat::none) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires color");
                return {};
            }
            if (attribute == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: color must not be v0");
                return {};
            }
            elements.push_back(SharedDirect3D11InputLayout::attribute_element(
                attribute, color_type == VertexColorFormat::floating_point ? DXGI_FORMAT_R32G32B32A32_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM, 0,
                static_cast<UINT>(color_offset)));
            break;
        case Semantic::normal:
            if (has_normal == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: requires normal");
                return {};
            }
            if (attribute == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: normal must not be v0");
                return {};
            }
            elements.push_back(SharedDirect3D11InputLayout::attribute_element(attribute, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(normal_offset)));
            break;
        case Semantic::first_texture_coordinate:
        case Semantic::second_texture_coordinate: {
            auto const first = semantic == Semantic::first_texture_coordinate;
            auto const components = first ? first_texcoord_components : second_texcoord_components;
            if (components == 0) {
                log_warning("Incompatible dynamicdraw: requires texcoord %d\n", first ? 0 : 1);
                return {};
            }
            if (attribute == 0) {
                leveled_log()(LogLevel::warning, "%s\n", "Incompatible dynamicdraw: color must not be v0");
                return {};
            }
            auto format = DXGI_FORMAT_R32G32_FLOAT;
            if (components == 1) {
                format = DXGI_FORMAT_R32_FLOAT;
            } else if (components == 3) {
                format = DXGI_FORMAT_R32G32B32_FLOAT;
            } else if (components == 4) {
                format = DXGI_FORMAT_R32G32B32A32_FLOAT;
            }
            elements.push_back(SharedDirect3D11InputLayout::attribute_element(
                attribute, format, 0, static_cast<UINT>(first ? first_texcoord_offset : second_texcoord_offset)));
            break;
        }
        default:
            log_warning("Incompatible dynamicdraw: requires unknown src: %d\n", static_cast<int>(semantic));
            return {};
        }
        mask |= 1u << attribute;
    }
    return SharedDirect3D11InputLayout::obtain(elements, SharedDirect3D11Blob::dummy_vertex_shader(mask));
}

std::shared_ptr<SharedDirect3D11InputLayout> Direct3D11DynamicDraw::input_layout_for(std::shared_ptr<VertexBufferBindSetup> const& bind_setup) {
    for (auto const& entry : input_layouts) {
        if (entry.bind_setup == bind_setup && entry.vertex_flags == vertex_flags && entry.input_layout != nullptr) {
            return entry.input_layout;
        }
    }
    auto created = create_input_layout(*bind_setup);
    if (created == nullptr) {
        return created;
    }
    std::move_backward(input_layouts.begin(), input_layouts.end() - 1, input_layouts.end());
    input_layouts.front() = {.bind_setup = bind_setup, .input_layout = created, .vertex_flags = vertex_flags};
    return created;
}

std::uint64_t Direct3D11DynamicDraw::draw_indexed_chunks(Direct3D11RendererContext const* draw_context, std::uint64_t primitives,
                                                         std::uint64_t indices_per_primitive) const {
    auto const maximum = std::uint64_t{Direct3D11Renderer::instance()->maximum_primitive_count};
    std::uint64_t first = 0;
    for (auto remaining = primitives; remaining != 0;) {
        auto const chunk = std::min(remaining, maximum);
        auto const indices = chunk * indices_per_primitive;
        draw_context->device_context->DrawIndexed(static_cast<UINT>(indices), static_cast<UINT>(first), 0);
        ++draw_call_count;
        remaining -= chunk;
        first += indices;
    }
    return first;
}

std::uint64_t Direct3D11DynamicDraw::draw(Direct3D11RendererContext const* draw_context, std::shared_ptr<VertexBufferBindSetup> const& bind_setup) {
    auto const input_layout = input_layout_for(bind_setup);
    if (input_layout == nullptr) {
        return 0;
    }
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device_context = draw_context->device_context.Get();
    renderer->bound_vertex_buffers[0] = nullptr;
    ++array_buffer_bind_count;
    auto* const buffer = vertex_buffers[static_cast<std::size_t>(vertex_buffer_index)].Get();
    UINT const stride = static_cast<UINT>(vertex_size);
    UINT const offset = write_offset;
    device_context->IASetVertexBuffers(0, 1, &buffer, &stride, &offset);
    auto* const layout = input_layout->layout.Get();
    if (layout != renderer->bound_input_layout) {
        renderer->bound_input_layout = layout;
        ++vertex_array_bind_count;
        device_context->IASetInputLayout(layout);
    }
    switch (primitive_type) {
    case DynamicPrimitiveType::triangles:
        draw_context->bind_index_buffer(sequential_index_buffer.Get());
        draw_context->set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        return draw_indexed_chunks(draw_context, primitive_count, 3);
    case DynamicPrimitiveType::quads:
        draw_context->bind_index_buffer(quad_index_buffer.Get());
        draw_context->set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        return draw_indexed_chunks(draw_context, std::uint64_t{primitive_count} * 2, 3);
    case DynamicPrimitiveType::lines:
        draw_context->bind_index_buffer(sequential_index_buffer.Get());
        draw_context->set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        return draw_indexed_chunks(draw_context, primitive_count, 2);
    case DynamicPrimitiveType::points:
        draw_context->bind_index_buffer(sequential_index_buffer.Get());
        draw_context->set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
        return draw_indexed_chunks(draw_context, primitive_count, 1);
    case DynamicPrimitiveType::triangle_strip:
        if (primitive_count == 0) {
            return 0;
        }
        draw_context->set_primitive_topology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        device_context->Draw(4, 0);
        ++draw_call_count;
        return 6;
    default:
        throw RuntimeException("invalid draw mode", true);
    }
}

}
