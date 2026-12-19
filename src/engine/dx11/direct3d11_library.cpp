#include "engine/dx11/direct3d11_library.hpp"

#include "engine/dx11/d3d_compiler.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/log_function.hpp"

#include <VersionHelpers.h>

#include <iterator>

namespace engine::dx11 {

Direct3D11Library& Direct3D11Library::instance() {
    static Direct3D11Library library;
    return library;
}

bool Direct3D11Library::load() {
    if (!IsWindowsVistaOrGreater()) {
        return false;
    }
    auto const failed = [this](char const* message) {
        if (message != nullptr) {
            leveled_log()(LogLevel::error, "%s\n", message);
        }
        unload();
        return false;
    };
    if (dxgi_module == nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Loading DXGI.DLL");
        dxgi_module = LoadLibraryA("dxgi.dll");
        if (dxgi_module == nullptr) {
            leveled_log()(LogLevel::detail, "%s", "DXGI.DLL not available on this system\n");
            return failed(nullptr);
        }
    }
    if (create_dxgi_factory1 == nullptr) {
        create_dxgi_factory1 = reinterpret_cast<CreateFactoryFunction>(GetProcAddress(dxgi_module, "CreateDXGIFactory1"));
        if (create_dxgi_factory1 != nullptr) {
            leveled_log()(LogLevel::detail, "%s\n", "CreateDXGIFactory1 installed");
        } else if (create_dxgi_factory == nullptr) {
            create_dxgi_factory = reinterpret_cast<CreateFactoryFunction>(GetProcAddress(dxgi_module, "CreateDXGIFactory"));
            if (create_dxgi_factory == nullptr) {
                return failed("Invalid DXGI.DLL");
            }
        }
    }
    if (d3d11_module == nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Loading D3D11.DLL");
        d3d11_module = LoadLibraryA("d3d11.dll");
        if (d3d11_module == nullptr) {
            return failed("D3D11.DLL not available on system");
        }
    }
    if (!D3DCompiler::instance().load()) {
        return failed(nullptr);
    }
    create_device = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(GetProcAddress(d3d11_module, "D3D11CreateDevice"));
    if (create_device != nullptr) {
        return true;
    }
    return failed("Invalid D3D11.DLL");
}

void Direct3D11Library::unload() {
    create_device = nullptr;
    if (d3d11_module != nullptr) {
        FreeLibrary(d3d11_module);
        d3d11_module = nullptr;
    }
    D3DCompiler::instance().unload();
    create_dxgi_factory = nullptr;
    create_dxgi_factory1 = nullptr;
    if (dxgi_module != nullptr) {
        FreeLibrary(dxgi_module);
        dxgi_module = nullptr;
    }
}

bool Direct3D11Library::supports_required_feature_level() {
    if (load()) {
        D3D_FEATURE_LEVEL level{};
        leveled_log()(LogLevel::detail, "%s", "Creating feature level test device...\n");
        auto const result = create_device(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, FEATURE_LEVELS, static_cast<UINT>(std::size(FEATURE_LEVELS)),
                                          D3D11_SDK_VERSION, nullptr, &level, nullptr);
        if (result < 0) {
            log_detail("...Failed with error: %s\n", Direct3D11Result::text(nullptr, result).c_str());
        } else {
            leveled_log()(LogLevel::detail, "%s", "...Success\n");
            log_detail("Available Feature level is: %s (Code: 0x%x)\n", Direct3D11Result::feature_level_name(level).c_str(), static_cast<int>(level));
            if (level >= REQUIRED_FEATURE_LEVEL) {
                return true;
            }
            log_detail("Required Feature Level %d is not supported\n", static_cast<int>(REQUIRED_FEATURE_LEVEL));
        }
    }
    unload();
    return false;
}

void Direct3D11Library::create_factory(Microsoft::WRL::ComPtr<IDXGIFactory>& factory, Microsoft::WRL::ComPtr<IDXGIFactory1>& factory1) const {
    factory.Reset();
    factory1.Reset();
    leveled_log()(LogLevel::detail, "%s\n", "Creating DXGI factory...");
    if (create_dxgi_factory1 == nullptr) {
        if (create_dxgi_factory == nullptr) {
            return;
        }
        if (create_dxgi_factory(IID_PPV_ARGS(factory.ReleaseAndGetAddressOf())) < 0) {
            leveled_log()(LogLevel::error, "%s\n", "Failed to create DXGI 1.0 factory");
            factory.Reset();
            return;
        }
        leveled_log()(LogLevel::detail, "%s\n", "DXGI 1.0 factory created");
        return;
    }
    if (create_dxgi_factory1(IID_PPV_ARGS(factory1.ReleaseAndGetAddressOf())) < 0) {
        leveled_log()(LogLevel::error, "%s\n", "Failed to create DXGI 1.1 factory");
        factory1.Reset();
        return;
    }
    leveled_log()(LogLevel::detail, "%s\n", "DXGI 1.1 factory created");
}

bool Direct3D11Library::allows_tearing() const {
    if (create_dxgi_factory1 == nullptr) {
        return false;
    }
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (create_dxgi_factory1(IID_PPV_ARGS(factory.GetAddressOf())) < 0) {
        return false;
    }
    Microsoft::WRL::ComPtr<IDXGIFactory5> factory5;
    if (factory.As(&factory5) < 0) {
        return false;
    }
    BOOL allowed = FALSE;
    if (factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowed, sizeof(allowed)) < 0) {
        return false;
    }
    return allowed != FALSE;
}

}
