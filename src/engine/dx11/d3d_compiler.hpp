#pragma once

#include "engine/dx11/direct3d11.hpp"

#include <string>

namespace engine::dx11 {

struct D3DCompiler {
    static D3DCompiler& instance();

    HMODULE module = nullptr;
    pD3DCompile compile = nullptr;
    pD3DDisassemble disassemble = nullptr;
    decltype(&D3DReflect) reflect = nullptr;
    bool loaded = false;

    bool load();
    void unload();
    void log_errors(std::string const& source, ID3DBlob* errors) const;
    void log_warnings(std::string const& source, ID3DBlob* warnings) const;
    void log_disassembly(ID3DBlob* code) const;

    static std::string blob_text(ID3DBlob* blob);
};

}
