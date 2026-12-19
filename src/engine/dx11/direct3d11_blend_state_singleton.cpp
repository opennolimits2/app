#include "engine/dx11/direct3d11_blend_state_singleton.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"

#include <algorithm>
#include <mutex>

namespace engine::dx11 {

Direct3D11BlendStateSingleton::Direct3D11BlendStateSingleton(Description const& blend_description) : description(blend_description) {
    auto* const renderer = Direct3D11Renderer::instance();
    D3D11_BLEND_DESC blend = {
        .AlphaToCoverageEnable = blend_description.alpha_to_coverage,
        .IndependentBlendEnable = FALSE,
        .RenderTarget = {},
    };
    for (std::size_t index = 0; index < blend_description.write_masks.size(); ++index) {
        if (blend_description.write_masks[index] != blend_description.write_masks[0]) {
            blend.IndependentBlendEnable = TRUE;
        }
        blend.RenderTarget[index] = {
            .BlendEnable = blend_description.enabled,
            .SrcBlend = static_cast<D3D11_BLEND>(blend_description.source_color_blend),
            .DestBlend = static_cast<D3D11_BLEND>(blend_description.destination_color_blend),
            .BlendOp = D3D11_BLEND_OP_ADD,
            .SrcBlendAlpha = static_cast<D3D11_BLEND>(blend_description.source_alpha_blend),
            .DestBlendAlpha = static_cast<D3D11_BLEND>(blend_description.destination_alpha_blend),
            .BlendOpAlpha = D3D11_BLEND_OP_ADD,
            .RenderTargetWriteMask = blend_description.write_masks[index],
        };
    }
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = renderer->device->CreateBlendState(&blend, state.GetAddressOf());
    }
    Direct3D11Result::check(renderer->device.Get(), result, "Cannot create blend state");
}

Direct3D11BlendStateSingleton::~Direct3D11BlendStateSingleton() {
    purge_expired();
}

void Direct3D11BlendStateSingleton::purge_expired() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    std::erase_if(renderer->blend_states, [](std::weak_ptr<Direct3D11BlendStateSingleton> const& entry) { return entry.expired(); });
}

std::shared_ptr<Direct3D11BlendStateSingleton> Direct3D11BlendStateSingleton::obtain(Description const& blend_description) {
    auto* const renderer = Direct3D11Renderer::instance();
    auto expired = false;
    std::shared_ptr<Direct3D11BlendStateSingleton> found;
    for (auto const& entry : renderer->blend_states) {
        auto const candidate = entry.lock();
        if (candidate == nullptr) {
            expired = true;
            continue;
        }
        if (candidate->description == blend_description) {
            found = candidate;
        }
    }
    if (expired) {
        purge_expired();
    }
    if (found != nullptr) {
        return found;
    }
    auto created = std::make_shared<Direct3D11BlendStateSingleton>(blend_description);
    renderer->blend_states.emplace_back(created);
    return created;
}

}
