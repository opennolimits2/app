#pragma once

#include "engine/nlvm/constructor_call_count.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct Statement : ASTObjectWithLocation {
    explicit Statement(SourceLocation const& location_value);

    Statement* parent = nullptr;
    std::uint8_t resolve_passed = 0;
    bool completes_abruptly = false;
    bool contains_break = false;
    bool contains_declaration = false;

    virtual Statement* query_break();
    virtual Statement* query_case_label();
    virtual Statement* query_default_label();
    virtual Statement* query_switch_statement();
    virtual Statement* query_switch_statement_list();
    virtual bool breaks_before_assignment(Compiler const* compiler, Declaration const* variable) const;
    virtual bool resolve(Compiler* compiler) = 0;
    virtual bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) = 0;
    virtual bool resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count);
    virtual bool is_empty() const;
    bool starts_label_group();

protected:
    static std::int32_t next_depth(std::int32_t depth);
};
}
