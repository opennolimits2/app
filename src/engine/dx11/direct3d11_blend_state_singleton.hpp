#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/shared_resource.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine::dx11 {

struct Direct3D11BlendStateSingleton : SharedResource {
    struct Description {
        std::int32_t source_color_blend = D3D11_BLEND_ONE;
        std::int32_t source_alpha_blend = D3D11_BLEND_ONE;
        std::int32_t destination_color_blend = D3D11_BLEND_ZERO;
        std::int32_t destination_alpha_blend = D3D11_BLEND_ZERO;
        bool enabled = false;
        bool alpha_to_coverage = false;
        std::array<std::uint8_t, 8> write_masks = {0xf, 0xf, 0xf, 0xf, 0xf, 0xf, 0xf, 0xf};

        bool operator==(Description const& other) const = default;
    };

    Description description;
    Microsoft::WRL::ComPtr<ID3D11BlendState> state;

    explicit Direct3D11BlendStateSingleton(Description const& blend_description);
    ~Direct3D11BlendStateSingleton() override;

    static std::shared_ptr<Direct3D11BlendStateSingleton> obtain(Description const& blend_description);
    static void purge_expired();
};

}
