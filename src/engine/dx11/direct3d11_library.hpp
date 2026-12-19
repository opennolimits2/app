#pragma once

#include "engine/dx11/direct3d11.hpp"

namespace engine::dx11 {

struct Direct3D11Library {
    using CreateFactoryFunction = HRESULT(WINAPI*)(REFIID identifier, void** factory);

    static Direct3D11Library& instance();

    HMODULE dxgi_module = nullptr;
    HMODULE d3d11_module = nullptr;
    CreateFactoryFunction create_dxgi_factory1 = nullptr;
    CreateFactoryFunction create_dxgi_factory = nullptr;
    PFN_D3D11_CREATE_DEVICE create_device = nullptr;

    bool load();
    void unload();
    bool supports_required_feature_level();
    void create_factory(Microsoft::WRL::ComPtr<IDXGIFactory>& factory, Microsoft::WRL::ComPtr<IDXGIFactory1>& factory1) const;
    bool allows_tearing() const;

    static constexpr D3D_FEATURE_LEVEL FEATURE_LEVELS[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0,
                                                           D3D_FEATURE_LEVEL_9_3, D3D_FEATURE_LEVEL_9_1};
    static constexpr D3D_FEATURE_LEVEL REQUIRED_FEATURE_LEVEL = D3D_FEATURE_LEVEL_10_1;
};

}
