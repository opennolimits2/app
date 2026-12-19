#include "engine/dx11/direct3d11_shared_sampler_state.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace engine::dx11 {

Direct3D11SharedSamplerState::Direct3D11SharedSamplerState(D3D11_SAMPLER_DESC const& sampler_description, bool global_texture_filtering)
    : description(sampler_description), global_filtering(global_texture_filtering) {
}

Direct3D11SharedSamplerState::~Direct3D11SharedSamplerState() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer != nullptr) {
        for (auto& bound : renderer->bound_samplers) {
            if (bound == this) {
                bound = nullptr;
            }
        }
    }
    state.Reset();
    purge_expired();
}

void Direct3D11SharedSamplerState::recreate(D3D11_SAMPLER_DESC const& sampler_description) {
    auto* const renderer = Direct3D11Renderer::instance();
    state.Reset();
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = renderer->device->CreateSamplerState(&sampler_description, state.GetAddressOf());
    }
    Direct3D11Result::check(renderer->device.Get(), result, "Cannot create sampler state");
}

void Direct3D11SharedSamplerState::purge_expired() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    std::erase_if(renderer->sampler_states, [](std::weak_ptr<Direct3D11SharedSamplerState> const& entry) { return entry.expired(); });
}

std::shared_ptr<Direct3D11SharedSamplerState> Direct3D11SharedSamplerState::obtain(D3D11_SAMPLER_DESC const& sampler_description,
                                                                                   bool global_texture_filtering) {
    auto* const renderer = Direct3D11Renderer::instance();
    for (auto const& entry : renderer->sampler_states) {
        auto candidate = entry.lock();
        if (candidate != nullptr && candidate->state != nullptr && candidate->global_filtering == global_texture_filtering &&
            std::memcmp(&sampler_description, &candidate->description, sizeof(D3D11_SAMPLER_DESC)) == 0) {
            return candidate;
        }
    }
    auto created = std::make_shared<Direct3D11SharedSamplerState>(sampler_description, global_texture_filtering);
    created->recreate(sampler_description);
    renderer->sampler_states.emplace_back(created);
    return created;
}

}
