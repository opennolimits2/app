#include "engine/dx11/direct3d11_depth_stencil_state_cache.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/frame_statistics.hpp"

#include <mutex>

namespace engine::dx11 {

Direct3D11DepthStencilStateCache::Direct3D11DepthStencilStateCache() {
    for (std::size_t index = 0; index < ENTRY_COUNT; ++index) {
        recently_used[index] = &entries[index];
    }
}

void Direct3D11DepthStencilStateCache::reset() {
    for (auto& entry : entries) {
        entry.state.Reset();
        entry.key = {};
    }
}

void Direct3D11DepthStencilStateCache::move_to_front(std::size_t index, Entry* entry) {
    for (auto position = index; position > 0; --position) {
        recently_used[position] = recently_used[position - 1];
    }
    recently_used[0] = entry;
}

void Direct3D11DepthStencilStateCache::apply(ID3D11Device* device, ID3D11DeviceContext* context, Key const& key, UINT stencil_reference) {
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
            context->OMSetDepthStencilState(entry->state.Get(), stencil_reference);
            return;
        }
    }
    if (target == nullptr) {
        target = recently_used[ENTRY_COUNT - 1];
        move_to_front(ENTRY_COUNT - 1, target);
    }
    target->state.Reset();
    target->key = key;
    D3D11_DEPTH_STENCILOP_DESC const face = {
        .StencilFailOp = static_cast<D3D11_STENCIL_OP>(key.stencil_fail_operation),
        .StencilDepthFailOp = static_cast<D3D11_STENCIL_OP>(key.stencil_depth_fail_operation),
        .StencilPassOp = static_cast<D3D11_STENCIL_OP>(key.stencil_pass_operation),
        .StencilFunc = static_cast<D3D11_COMPARISON_FUNC>(key.stencil_function),
    };
    D3D11_DEPTH_STENCIL_DESC const description = {
        .DepthEnable = TRUE,
        .DepthWriteMask = key.depth_write ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO,
        .DepthFunc = static_cast<D3D11_COMPARISON_FUNC>(key.depth_function),
        .StencilEnable = key.stencil_enabled,
        .StencilReadMask = key.stencil_read_mask,
        .StencilWriteMask = 0xff,
        .FrontFace = face,
        .BackFace = face,
    };
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = device->CreateDepthStencilState(&description, target->state.GetAddressOf());
    }
    Direct3D11Result::check(device, result, "Cannot create depth stencil state");
    context->OMSetDepthStencilState(target->state.Get(), stencil_reference);
}

}
