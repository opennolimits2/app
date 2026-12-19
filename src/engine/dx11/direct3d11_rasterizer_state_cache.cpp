#include "engine/dx11/direct3d11_rasterizer_state_cache.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/frame_statistics.hpp"

#include <cfloat>
#include <mutex>

namespace engine::dx11 {

Direct3D11RasterizerStateCache::Direct3D11RasterizerStateCache() {
    for (std::size_t index = 0; index < ENTRY_COUNT; ++index) {
        recently_used[index] = &entries[index];
    }
}

void Direct3D11RasterizerStateCache::reset() {
    for (auto& entry : entries) {
        entry.state.Reset();
        entry.key = {};
    }
}

void Direct3D11RasterizerStateCache::move_to_front(std::size_t index, Entry* entry) {
    for (auto position = index; position > 0; --position) {
        recently_used[position] = recently_used[position - 1];
    }
    recently_used[0] = entry;
}

void Direct3D11RasterizerStateCache::apply(ID3D11Device* device, ID3D11DeviceContext* context, Key const& key) {
    ++render_state_reset_count;
    Entry* target = nullptr;
    for (std::size_t index = 0; index < ENTRY_COUNT; ++index) {
        auto* const entry = recently_used[index];
        if (entry->state == nullptr) {
            move_to_front(index, entry);
            target = entry;
            break;
        }
        if (entry->key == key) {
            move_to_front(index, entry);
            context->RSSetState(entry->state.Get());
            return;
        }
    }
    if (target == nullptr) {
        target = recently_used[ENTRY_COUNT - 1];
        move_to_front(ENTRY_COUNT - 1, target);
    }
    target->state.Reset();
    target->key = key;
    D3D11_RASTERIZER_DESC const description = {
        .FillMode = D3D11_FILL_SOLID,
        .CullMode = key.culling_disabled ? D3D11_CULL_NONE : D3D11_CULL_BACK,
        .FrontCounterClockwise = key.front_counter_clockwise,
        .DepthBias = key.depth_bias,
        .DepthBiasClamp = FLT_MAX,
        .SlopeScaledDepthBias = key.slope_scaled_depth_bias,
        .DepthClipEnable = TRUE,
        .ScissorEnable = FALSE,
        .MultisampleEnable = key.multisample,
        .AntialiasedLineEnable = FALSE,
    };
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = device->CreateRasterizerState(&description, target->state.GetAddressOf());
    }
    Direct3D11Result::check(device, result, "Cannot create rasterizer state");
    context->RSSetState(target->state.Get());
}

}
