#include "engine/dx11/shared_direct3d11_blob.hpp"

#include "engine/allege.hpp"
#include "engine/dx11/d3d_compiler.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/log_function.hpp"
#include "engine/numbered_source.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/text_format.hpp"

#include <string>

namespace engine::dx11 {

SharedDirect3D11Blob::SharedDirect3D11Blob(ID3DBlob* blob) {
    auto const* const data = static_cast<std::uint8_t const*>(blob->GetBufferPointer());
    bytes.assign(data, data + blob->GetBufferSize());
}

SharedDirect3D11Blob::~SharedDirect3D11Blob() = default;

std::shared_ptr<SharedDirect3D11Blob> SharedDirect3D11Blob::dummy_vertex_shader(std::uint32_t attribute_mask) {
    SharedResourceKey key;
    build_shared_resource_key(key, "SharedDirect3D11Blob", sizeof(attribute_mask), &attribute_mask);
    auto blob = get_shared_resource_as<SharedDirect3D11Blob>(key);
    if (blob != nullptr) {
        return blob;
    }
    std::string source = "float4 main(";
    auto first = true;
    for (std::uint32_t attribute = 0; attribute < Direct3D11Renderer::MAX_VERTEX_ATTRIB_ARRAYS; ++attribute) {
        if (((attribute_mask >> attribute) & 1) == 0) {
            continue;
        }
        if (!first) {
            source.push_back(',');
        }
        first = false;
        source.append("float4 ");
        source.push_back(static_cast<char>('a' + attribute));
        if (attribute == 0) {
            source.append(":POSITION");
        } else {
            std::string semantic;
            format_text(semantic, ":TEXCOORD%d", static_cast<int>(attribute - 1));
            source.append(semantic);
        }
    }
    source.append("):SV_POSITION{return float4(0,0,0,1);}\n");
    auto const& compiler = D3DCompiler::instance();
    Microsoft::WRL::ComPtr<ID3DBlob> code;
    Microsoft::WRL::ComPtr<ID3DBlob> errors;
    auto const result = compiler.compile(source.data(), source.size(), "VertexShader.shader", nullptr, nullptr, "main", "vs_4_0",
                                         D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, code.GetAddressOf(), errors.GetAddressOf());
    if (result < 0) {
        if (errors != nullptr) {
            log_error("Vertex shader error:\n%s\n", D3DCompiler::blob_text(errors.Get()).c_str());
        }
        auto const options = ListingOption{};
        auto const dump = numbered_source(source.c_str(), &options);
        log_detail("ErrorDump...\n%s\n...ErrorDump\n", dump.c_str());
        Direct3D11Result::check(Direct3D11Renderer::instance()->device.Get(), result, "Cannot create dummy shader");
        return {};
    }
    blob = std::make_shared<SharedDirect3D11Blob>(code.Get());
    register_shared_resource(key, blob);
    return blob;
}

}
