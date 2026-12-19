#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::lowlevelshader {
struct LowLevelShaderParser;
}

namespace engine::lowlevelshader::parser {

struct ParserLocation {
    std::int32_t line = 0;
    std::int32_t source_index = 0;
};

struct ConstantEvaluationContext {
    LowLevelShaderParser* parser = nullptr;

    void report_evaluation_error(ParserLocation const* location, char const* message);
};

struct ASTBaseObject {
    virtual ~ASTBaseObject() = default;
};

struct ASTBaseObjectWithLocation : ASTBaseObject {
    ParserLocation location;
};

struct ASTExpr : ASTBaseObjectWithLocation {
    virtual bool evaluate(ConstantEvaluationContext* context, double* value) const = 0;
};

struct ASTTwoArgExpr : ASTExpr {
    ASTExpr const* left = nullptr;
    ASTExpr const* right = nullptr;
};

}
