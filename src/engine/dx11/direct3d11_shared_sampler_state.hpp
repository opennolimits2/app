#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/shared_resource.hpp"

#include <memory>

namespace engine::dx11 {

struct Direct3D11SharedSamplerState : SharedResource {
    Microsoft::WRL::ComPtr<ID3D11SamplerState> state;
    D3D11_SAMPLER_DESC description = {};
    bool global_filtering = false;

    Direct3D11SharedSamplerState(D3D11_SAMPLER_DESC const& sampler_description, bool global_texture_filtering);
    ~Direct3D11SharedSamplerState() override;

    void recreate(D3D11_SAMPLER_DESC const& sampler_description);

    static std::shared_ptr<Direct3D11SharedSamplerState> obtain(D3D11_SAMPLER_DESC const& sampler_description, bool global_texture_filtering);
    static void purge_expired();
};

}
