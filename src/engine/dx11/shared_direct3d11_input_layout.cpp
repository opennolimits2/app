#include "engine/dx11/shared_direct3d11_input_layout.hpp"

#include "engine/allege.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vertex_format.hpp"

#include <mutex>
#include <utility>

namespace engine::dx11 {

SharedDirect3D11InputLayout::SharedDirect3D11InputLayout(ID3D11InputLayout* input_layout, std::shared_ptr<SharedDirect3D11Blob> shader_signature)
    : layout(input_layout), signature(std::move(shader_signature)) {
}

SharedDirect3D11InputLayout::~SharedDirect3D11InputLayout() = default;

D3D11_INPUT_ELEMENT_DESC SharedDirect3D11InputLayout::attribute_element(std::uint32_t attribute, DXGI_FORMAT format, UINT slot, UINT offset) {
    auto const instanced = slot != 0;
    return {.SemanticName = attribute == 0 ? "POSITION" : "TEXCOORD",
            .SemanticIndex = attribute == 0 ? 0 : attribute - 1,
            .Format = format,
            .InputSlot = slot,
            .AlignedByteOffset = offset,
            .InputSlotClass = instanced ? D3D11_INPUT_PER_INSTANCE_DATA : D3D11_INPUT_PER_VERTEX_DATA,
            .InstanceDataStepRate = instanced ? 1u : 0u};
}

std::shared_ptr<SharedDirect3D11InputLayout> SharedDirect3D11InputLayout::obtain(std::vector<D3D11_INPUT_ELEMENT_DESC> const& elements,
                                                                                 std::shared_ptr<SharedDirect3D11Blob> const& shader_signature) {
    SharedResourceKey key;
    build_shared_resource_key(key, "SharedDirect3D11InputLayout", 0, nullptr);
    for (auto const& element : elements) {
        key.append_text(element.SemanticName, true);
        auto const values = shared_resource_key_data(element.SemanticIndex, static_cast<std::uint32_t>(element.Format), element.InputSlot,
                                                     element.AlignedByteOffset, static_cast<std::uint32_t>(element.InputSlotClass),
                                                     element.InstanceDataStepRate);
        key.append(values.size(), values.data(), true);
    }
    auto shared = get_shared_resource_as<SharedDirect3D11InputLayout>(key);
    if (shared != nullptr) {
        return shared;
    }
    auto* const device = Direct3D11Renderer::instance()->device.Get();
    Microsoft::WRL::ComPtr<ID3D11InputLayout> created;
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = device->CreateInputLayout(elements.data(), static_cast<UINT>(elements.size()), shader_signature->bytes.data(),
                                           shader_signature->bytes.size(), created.GetAddressOf());
    }
    if (result < 0) {
        Direct3D11Result::check(device, result, "Cannot create input layout");
        return {};
    }
    shared = std::make_shared<SharedDirect3D11InputLayout>(created.Get(), shader_signature);
    register_shared_resource(key, shared);
    return shared;
}

std::shared_ptr<SharedDirect3D11InputLayout> SharedDirect3D11InputLayout::for_bind_setup(VertexBufferBindSetup const& bind_setup, VertexFormat const& format,
                                                                                         std::uint32_t attribute_mask) {
    std::vector<D3D11_INPUT_ELEMENT_DESC> elements;
    std::uint32_t mask = 0;
    for (std::size_t index = 0; index < bind_setup.binding_count; ++index) {
        auto const& binding = bind_setup.bindings[index];
        auto const attribute = std::uint32_t{binding.attribute};
        if (attribute >= Direct3D11Renderer::MAX_VERTEX_ATTRIB_ARRAYS) {
            Tools::intern_error("Unsupported vertex buffer binding");
        }
        auto const array_format = format.array_formats[binding.array];
        if (array_format == VertexArrayFormat::none) {
            continue;
        }
        ASSERT(elements.size() < MAX_ELEMENTS);
        mask |= 1u << attribute;
        auto element_format = DXGI_FORMAT_UNKNOWN;
        switch (array_format) {
        case VertexArrayFormat::one_float:
            element_format = DXGI_FORMAT_R32_FLOAT;
            break;
        case VertexArrayFormat::two_floats:
            element_format = DXGI_FORMAT_R32G32_FLOAT;
            break;
        case VertexArrayFormat::three_floats:
            element_format = DXGI_FORMAT_R32G32B32_FLOAT;
            break;
        case VertexArrayFormat::four_floats:
            element_format = DXGI_FORMAT_R32G32B32A32_FLOAT;
            break;
        case VertexArrayFormat::four_normalized_bytes:
            element_format = DXGI_FORMAT_R8G8B8A8_UNORM;
            break;
        default:
            continue;
        }
        elements.push_back(attribute_element(attribute, element_format, 0, format.array_offset(binding.array)));
    }
    for (std::size_t column = 0; column < bind_setup.instance_attributes.size(); ++column) {
        auto const attribute = std::uint32_t{bind_setup.instance_attributes[column]};
        if (attribute == UINT8_MAX) {
            continue;
        }
        ASSERT(elements.size() < MAX_ELEMENTS);
        ASSERT(attribute < Direct3D11Renderer::MAX_VERTEX_ATTRIB_ARRAYS);
        elements.push_back(attribute_element(attribute, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, static_cast<UINT>(column * 0x10)));
        mask |= 1u << attribute;
    }
    if (mask != attribute_mask) {
        Tools::intern_error("Unexpected semantic interface");
    }
    return obtain(elements, SharedDirect3D11Blob::dummy_vertex_shader(mask));
}

}
