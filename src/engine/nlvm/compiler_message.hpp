#pragma once

#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
struct CompilerMessage {
    std::string file;
    std::string text;
    SourceLocation location;
    CompilerMessageCode code = {};
    bool is_warning = false;

    CompilerMessage() {
    }
};
}
