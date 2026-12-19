#pragma once

#include "engine/dx11/direct3d11.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::dx11 {

struct Direct3D11RasterizerStateCache {
    struct Key {
        std::int32_t depth_bias = 0;
        float slope_scaled_depth_bias = 0;
        bool culling_disabled = false;
        bool front_counter_clockwise = true;
        bool multisample = false;

        bool operator==(Key const& other) const = default;
    };

    struct Entry {
        Microsoft::WRL::ComPtr<ID3D11RasterizerState> state;
        Key key;
    };

    static constexpr std::size_t ENTRY_COUNT = 16;

    std::array<Entry, ENTRY_COUNT> entries;
    std::array<Entry*, ENTRY_COUNT> recently_used = {};

    Direct3D11RasterizerStateCache();
    void reset();
    void apply(ID3D11Device* device, ID3D11DeviceContext* context, Key const& key);

private:
    void move_to_front(std::size_t index, Entry* entry);
};

}
