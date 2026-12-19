#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"

namespace engine::nlvm {
struct NestingScope {
    Compiler* compiler = nullptr;

    explicit NestingScope(Compiler* owner);
    ~NestingScope();
    NestingScope(NestingScope const&) = delete;
    NestingScope& operator=(NestingScope const&) = delete;

    bool within_limit(SourceLocation const* location);
};
}
