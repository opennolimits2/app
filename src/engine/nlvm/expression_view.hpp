#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::nlvm {
struct ExpressionListView;

struct ExpressionView : ASTObjectWithLocation {
    explicit ExpressionView(SourceLocation const& location_value);
    ~ExpressionView() override;

    TypeInfo value_type;
    bool resolved = false;
    bool checked = false;
    bool is_value = false;
    bool is_variable = false;
    bool converted = false;
    bool loads_this = false;
    std::uint8_t conversion_mode = 0;
    bool argument_flag = false;
    ExpressionView* conversion = nullptr;

    virtual ExpressionView const* as_method_call() const;
    virtual ExpressionView const* as_symbol_expression() const;
    virtual bool check(Compiler* compiler);
    virtual bool check_type(Compiler* compiler);
    virtual bool check_rvalue(Compiler* compiler);
    virtual bool check_lvalue(Compiler* compiler);
    virtual bool check_method(Compiler* compiler, ExpressionListView const* arguments);
    virtual bool resolve_with_type(Compiler* compiler, TypeInfo const* type);
    virtual void compute_constant_value(Compiler* compiler, ConstantValue* constant) const;
    virtual bool refers_to(Compiler const* compiler, Declaration const* variable) const;
    virtual bool is_this() const;
    virtual bool is_super() const;
    virtual bool requires_this() const;
    virtual bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const;
    virtual bool generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                std::int32_t const* true_label) const;
    virtual bool generate_push_converted_value_code(Compiler* compiler, Assembler* assembler) const;
    virtual bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const;
    virtual bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const;
    virtual bool generate_pre_method_call_code(Compiler* compiler, Assembler* assembler) const;
    virtual bool generate_method_call_code(Compiler* compiler, Assembler* assembler) const;
    virtual StringAppendResult generate_string_append_code(Compiler* compiler, Assembler* assembler) const;
    bool report_not_implemented(Compiler* compiler, char const* suffix) const;
    char const* dynamic_type_name() const;
    char single_character_type() const;
    bool generate_push_constant_code(Compiler* compiler, Assembler* assembler) const;
    bool is_wide_type() const;
    std::int32_t constant_integer(Compiler* compiler) const;
    IntegerOperands classify_integer_operands(ExpressionView const* right, Compiler* compiler) const;
    EqualityOperands equality_operands(ExpressionView const* right) const;
    char const* append_signature(Compiler const* compiler) const;
    bool is_character_in(std::string_view characters) const;
    bool generate_compound_code(ExpressionView const* right, Compiler* compiler, Assembler* assembler, SourceLocation const& location,
                                CompoundFlow flow, IntermediateOpCode operator_opcode) const;
    bool is_text_type(Compiler const* compiler) const;
    char const* builder_append_descriptor(Compiler const* compiler, std::int32_t* argument_words) const;
    bool generate_string_target_append_code(ExpressionView const* right, Compiler* compiler, Assembler* assembler, SourceLocation const& location) const;
    bool generate_object_target_append_code(ExpressionView const* right, Compiler* compiler, Assembler* assembler, SourceLocation const& location) const;
    bool check_increment_operand(ExpressionView* operand, IncrementOperation operation, Compiler* compiler);
    bool generate_constant_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label, std::int32_t const* true_label) const;
    bool generate_logic_push_value_code(ExpressionView const* left, ExpressionView const* right, Compiler* compiler, Assembler* assembler,
                                        IntermediateOpCode short_circuit_jump) const;
    std::int32_t integral_constant_value(ConstantValue const& constant) const;

protected:
    static bool any_requires_this(std::vector<ExpressionView*> const& elements);
};
}
