#pragma once

#include "engine/dx11/direct3d11.hpp"

#include <string>

namespace engine::dx11 {

struct Direct3D11Result {
    static constexpr HRESULT INVALID_CALL = static_cast<HRESULT>(0x8876086C);
    static constexpr HRESULT WAS_STILL_DRAWING = static_cast<HRESULT>(0x8876021C);

    static std::string text(ID3D11Device* device, HRESULT result);
    static std::string feature_level_name(D3D_FEATURE_LEVEL level);
    static void log_error(ID3D11Device* device, HRESULT result);
    static void handle_device_error(ID3D11Device* device, HRESULT result);
    static void check(ID3D11Device* device, HRESULT result, char const* message);
    [[noreturn]] static void quit_after_driver_problem(char const* reason);
};

}
