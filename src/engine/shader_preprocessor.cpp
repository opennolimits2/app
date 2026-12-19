#include "engine/shader_preprocessor.hpp"

#include "engine/preprocessor/impl.hpp"

#include <algorithm>
#include <memory>
#include <string>

namespace engine {
ShaderPreprocessor::ShaderPreprocessor() : implementation(std::make_unique<preprocessor::Impl>()) {
}

ShaderPreprocessor::~ShaderPreprocessor() = default;

void ShaderPreprocessor::set_defines(ShaderDefines const& defines) {
    auto& target = implementation->defines;
    if (&target != &defines.values) {
        target = defines.values;
    }
}

void ShaderPreprocessor::add_defines(ShaderDefines const& defines) {
    auto& target = implementation->defines;
    for (auto const& [name, value] : defines.values) {
        target[name] = value;
    }
}

bool ShaderPreprocessor::process(std::string& input, std::string& output, FilePath const& path) {
    implementation->reset();
    return implementation->process(input, output, path);
}

bool ShaderPreprocessor::process(FilePath const& path, std::string& output) {
    implementation->reset();
    return implementation->process_file(path, output);
}

std::string const& ShaderPreprocessor::error_text() const {
    return implementation->error_message;
}

bool ShaderPreprocessor::has_error() const {
    return implementation->has_error;
}

void ShaderPreprocessor::reset() {
    implementation->defines.clear();
    implementation->omit_line_directives = false;
    implementation->high_level_shader = false;
    implementation->reset();
}

void ShaderPreprocessor::set_omit_line_directives(bool omit) {
    implementation->omit_line_directives = omit;
}

void ShaderPreprocessor::set_high_level_shader(bool high_level_shader) {
    implementation->high_level_shader = high_level_shader;
}

void ShaderPreprocessor::set_base_path(FilePath const& path) {
    implementation->base_path.assign(path);
}
}
