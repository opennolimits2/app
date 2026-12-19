#pragma once

namespace engine::nlvm {
struct Compiler;
struct Declaration;

struct ASTObject {
    virtual ~ASTObject() = default;

    virtual bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const;
    virtual bool assigns_possibly(Compiler const* compiler, Declaration const* variable) const;
};
}
