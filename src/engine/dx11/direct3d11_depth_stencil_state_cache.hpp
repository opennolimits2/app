#pragma once

#include "engine/dx11/direct3d11.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::dx11 {

struct Direct3D11DepthStencilStateCache {
    struct Key {
        std::int32_t depth_function = D3D11_COMPARISON_LESS_EQUAL;
        std::int32_t stencil_function = D3D11_COMPARISON_ALWAYS;
        std::int32_t stencil_fail_operation = D3D11_STENCIL_OP_KEEP;
        std::int32_t stencil_depth_fail_operation = D3D11_STENCIL_OP_KEEP;
        std::int32_t stencil_pass_operation = D3D11_STENCIL_OP_KEEP;
        std::uint8_t stencil_read_mask = 0xff;
        bool depth_write = true;
        bool stencil_enabled = false;

        bool operator==(Key const& other) const = default;
    };

    struct Entry {
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> state;
        Key key;
    };

    static constexpr std::size_t ENTRY_COUNT = 32;

    std::array<Entry, ENTRY_COUNT> entries;
    std::array<Entry*, ENTRY_COUNT> recently_used = {};

    Direct3D11DepthStencilStateCache();
    void reset();
    void apply(ID3D11Device* device, ID3D11DeviceContext* context, Key const& key, UINT stencil_reference);

private:
    void move_to_front(std::size_t index, Entry* entry);
};

}
