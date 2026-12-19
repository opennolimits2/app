#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ConstantIntExpressionView : ExpressionView {
    ConstantIntExpressionView(SourceLocation const& location, std::int32_t initial_base, Symbol* initial_symbol);

    IntrusivePointer<Symbol> symbol;
    std::int64_t value = 0;
    std::int32_t base = 0;
    bool negated = false;
    bool resolve_failed = false;

    bool check(Compiler* compiler) override;
    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;

private:
    static bool is_long_type(TypeInfo const* type);
    static bool is_suffix(std::uint8_t character);
    static bool parse_octal_literal(char const* text, std::int64_t limit, std::uint64_t& accumulated);
    static bool parse_hexadecimal_literal(char const* text, std::int64_t limit, std::uint64_t& accumulated);
    static bool parse_decimal_literal(char const* text, std::int64_t limit, bool is_negated, std::uint64_t& accumulated);
};
}
