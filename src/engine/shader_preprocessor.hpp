#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_program_parser.hpp"

#include <memory>
#include <string>

namespace engine::preprocessor {
struct Impl;
}

namespace engine {
struct ShaderPreprocessor {
    std::unique_ptr<preprocessor::Impl> implementation;

    ShaderPreprocessor();
    virtual ~ShaderPreprocessor();
    void set_defines(ShaderDefines const& defines);
    void add_defines(ShaderDefines const& defines);
    bool process(std::string& input, std::string& output, FilePath const& path);
    std::string const& error_text() const;
    bool process(FilePath const& path, std::string& output);
    bool has_error() const;
    void reset();
    void set_omit_line_directives(bool omit);
    void set_high_level_shader(bool high_level_shader);
    void set_base_path(FilePath const& path);
};
}
