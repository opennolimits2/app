#include "engine/dx11/d3d_compiler.hpp"

#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/log_function.hpp"
#include "engine/numbered_source.hpp"

namespace engine::dx11 {

D3DCompiler& D3DCompiler::instance() {
    static D3DCompiler compiler;
    return compiler;
}

bool D3DCompiler::load() {
    if (loaded) {
        return loaded;
    }
    if (module == nullptr) {
        log_system("D3D Compiler: %s\n", "d3dcompiler_47.dll");
        module = LoadLibraryA("d3dcompiler_47.dll");
        if (module == nullptr) {
            auto path = application_directory();
            path.append_component("directx");
            path.append_component("d3dcompiler_47.dll");
            module = LoadLibraryW(path.native_path().c_str());
            if (module == nullptr) {
                log_error("Cannot load %s\n", "d3dcompiler_47.dll");
                return false;
            }
        }
    }
    compile = reinterpret_cast<pD3DCompile>(GetProcAddress(module, "D3DCompile"));
    disassemble = reinterpret_cast<pD3DDisassemble>(GetProcAddress(module, "D3DDisassemble"));
    reflect = reinterpret_cast<decltype(&D3DReflect)>(GetProcAddress(module, "D3DReflect"));
    if (compile != nullptr && disassemble != nullptr && reflect != nullptr) {
        loaded = true;
        return true;
    }
    leveled_log()(LogLevel::error, "%s\n", "Invalid D3DCompile DLL");
    return false;
}

std::string D3DCompiler::blob_text(ID3DBlob* blob) {
    std::string text;
    auto const size = blob->GetBufferSize();
    auto const* const bytes = static_cast<char const*>(blob->GetBufferPointer());
    for (SIZE_T index = 0; index < size; ++index) {
        text.push_back(bytes[index]);
    }
    return text;
}

void D3DCompiler::log_errors(std::string const& source, ID3DBlob* errors) const {
    if (errors != nullptr) {
        log_error("Shader error:\n%s\n", blob_text(errors).c_str());
    }
    auto const options = ListingOption{};
    auto const dump = numbered_source(source.c_str(), &options);
    log_detail("ErrorDump...\n%s\n...ErrorDump\n", dump.c_str());
}

void D3DCompiler::log_warnings(std::string const& source, ID3DBlob* warnings) const {
    if (warnings == nullptr) {
        return;
    }
    log_warning("Shader warning:\n%s\n", blob_text(warnings).c_str());
    auto const options = ListingOption{};
    auto const dump = numbered_source(source.c_str(), &options);
    log_detail("WarningDump...\n%s\n..WarningDump\n", dump.c_str());
}

void D3DCompiler::log_disassembly(ID3DBlob* code) const {
    if (code == nullptr) {
        return;
    }
    Microsoft::WRL::ComPtr<ID3DBlob> listing;
    if (disassemble(code->GetBufferPointer(), code->GetBufferSize(), 0, nullptr, listing.GetAddressOf()) < 0 || listing == nullptr) {
        return;
    }
    log_detail("Disassembly...\n%s\n", blob_text(listing.Get()).c_str());
}

void D3DCompiler::unload() {
    compile = nullptr;
    disassemble = nullptr;
    reflect = nullptr;
    if (module != nullptr) {
        FreeLibrary(module);
        module = nullptr;
    }
    loaded = false;
}

}
