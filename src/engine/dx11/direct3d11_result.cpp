#include "engine/dx11/direct3d11_result.hpp"

#include "engine/log_function.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cstdio>
#include <string>

namespace engine::dx11 {

std::string Direct3D11Result::text(ID3D11Device* device, HRESULT result) {
    switch (result) {
    case DXGI_ERROR_DRIVER_INTERNAL_ERROR:
        return "DXGI_ERROR_DRIVER_INTERNAL_ERROR";
    case INVALID_CALL:
        return "D3DERR_INVALIDCALL";
    case E_FAIL:
        return "E_FAIL";
    case E_OUTOFMEMORY:
        return "E_OUTOFMEMORY";
    case E_INVALIDARG:
        return "E_INVALIDARG";
    case WAS_STILL_DRAWING:
        return "D3DERR_WASSTILLDRAWING";
    case DXGI_ERROR_INVALID_CALL:
        return "DXGI_ERROR_INVALID_CALL";
    case DXGI_ERROR_DEVICE_REMOVED: {
        if (device != nullptr) {
            auto const reason = device->GetDeviceRemovedReason();
            if (reason != DXGI_ERROR_DEVICE_REMOVED) {
                std::string removed = "DXGI_ERROR_DEVICE_REMOVED (Reason: ";
                removed += text(device, reason);
                removed += ")";
                return removed;
            }
        }
        return "DXGI_ERROR_DEVICE_REMOVED";
    }
    case DXGI_ERROR_DEVICE_HUNG:
        return "DXGI_ERROR_DEVICE_HUNG";
    case DXGI_ERROR_DEVICE_RESET:
        return "DXGI_ERROR_DEVICE_RESET";
    case D3D11_ERROR_DEFERRED_CONTEXT_MAP_WITHOUT_INITIAL_DISCARD:
        return "D3D11_ERROR_DEFERRED_CONTEXT_MAP_WITHOUT_INITIAL_DISCARD";
    case DXGI_ERROR_NOT_CURRENTLY_AVAILABLE:
        return "DXGI_ERROR_NOT_CURRENTLY_AVAILABLE";
    case D3D11_ERROR_TOO_MANY_UNIQUE_STATE_OBJECTS:
        return "D3D11_ERROR_TOO_MANY_UNIQUE_STATE_OBJECTS";
    case D3D11_ERROR_FILE_NOT_FOUND:
        return "D3D11_ERROR_FILE_NOT_FOUND";
    case D3D11_ERROR_TOO_MANY_UNIQUE_VIEW_OBJECTS:
        return "D3D11_ERROR_TOO_MANY_UNIQUE_VIEW_OBJECTS";
    case S_OK:
        return "S_OK";
    case S_FALSE:
        return "S_FALSE";
    case DXGI_STATUS_OCCLUDED:
        return "DXGI_STATUS_OCCLUDED";
    default: {
        std::string unknown;
        format_text(unknown, "Unknown error code 0x%X", static_cast<unsigned int>(result));
        return unknown;
    }
    }
}

std::string Direct3D11Result::feature_level_name(D3D_FEATURE_LEVEL level) {
    auto const code = static_cast<int>(level);
    if (code > D3D_FEATURE_LEVEL_12_1) {
        return "Higher than 12.1";
    }
    if (code == D3D_FEATURE_LEVEL_12_1) {
        return "12.1";
    }
    if (code >= D3D_FEATURE_LEVEL_12_0) {
        return "12.0";
    }
    if (code >= D3D_FEATURE_LEVEL_11_1) {
        return "11.1";
    }
    if (code >= D3D_FEATURE_LEVEL_11_0) {
        return "11.0";
    }
    if (code >= D3D_FEATURE_LEVEL_10_1) {
        return "10.1";
    }
    if (code >= D3D_FEATURE_LEVEL_10_0) {
        return "10.0";
    }
    if (code >= D3D_FEATURE_LEVEL_9_3) {
        return "9.3";
    }
    if (code >= D3D_FEATURE_LEVEL_9_2) {
        return "9.2";
    }
    if (code >= D3D_FEATURE_LEVEL_9_1) {
        return "9.1";
    }
    std::string unknown;
    format_text(unknown, "Unknown Feature Level Code=%d", code);
    return unknown;
}

void Direct3D11Result::log_error(ID3D11Device* device, HRESULT result) {
    if (result >= 0) {
        return;
    }
    engine::log_error("DIRECT3D ERROR: %s\n", text(device, result).c_str());
}

void Direct3D11Result::handle_device_error(ID3D11Device* device, HRESULT result) {
    if (result >= 0) {
        return;
    }
    if (result == DXGI_ERROR_DEVICE_REMOVED) {
        if (device != nullptr) {
            auto const reason = device->GetDeviceRemovedReason();
            if (reason == DXGI_ERROR_DEVICE_HUNG) {
                quit_after_driver_problem("DXGI_ERROR_DEVICE_HUNG");
            }
            if (reason == DXGI_ERROR_DEVICE_RESET) {
                quit_after_driver_problem("DXGI_ERROR_DEVICE_RESET");
            }
            if (reason == DXGI_ERROR_DRIVER_INTERNAL_ERROR) {
                quit_after_driver_problem("DXGI_ERROR_DRIVER_INTERNAL_ERROR");
            }
        }
        quit_after_driver_problem("DXGI_ERROR_DEVICE_REMOVED");
    }
    if (result == DXGI_ERROR_DEVICE_HUNG) {
        quit_after_driver_problem("DXGI_ERROR_DEVICE_HUNG");
    }
    if (result == DXGI_ERROR_DEVICE_RESET) {
        quit_after_driver_problem("DXGI_ERROR_DEVICE_RESET");
    }
    if (result == DXGI_ERROR_DRIVER_INTERNAL_ERROR) {
        quit_after_driver_problem("DXGI_ERROR_DRIVER_INTERNAL_ERROR");
    }
}

void Direct3D11Result::check(ID3D11Device* device, HRESULT result, char const* message) {
    if (result >= 0) {
        return;
    }
    std::string combined;
    if (message != nullptr) {
        combined = message;
        combined += ": ";
    }
    combined += text(device, result);
    if (result == E_OUTOFMEMORY) {
        throw RuntimeException(combined, true);
    }
    leveled_log()(LogLevel::detail, "%s\n", combined.c_str());
    handle_device_error(device, result);
    throw RuntimeException(combined, true);
}

void Direct3D11Result::quit_after_driver_problem(char const* reason) {
    std::string message = "Application had to close because there was a problem with the graphics driver\n";
    if (reason != nullptr) {
        message += "\nReason: ";
        message += reason;
        message += "\n";
    }
    message += "\nTypical causes are:\n* Graphics driver update in progress (1)\n* Overclocked GPU (2)\n* Insufficent cooling\n* Bug in graphics "
               "driver\n* Unstable or weak power supply\n* Defected hardware\n* Bug in the software\n\nTypical solutions to prevent this error:\n* "
               "Update the graphics driver\n* Reduce (GPU) overclocking\n* Improve cooling\n* Replace hardware (power supply, GPU, RAM)\n\n1) Windows "
               "Update may automatically update the graphics driver while in-game\n2) Please note that some GPUs are factory overclocked";
    throw RuntimeException(message, true);
}

}
