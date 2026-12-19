#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_import_statement.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/nlvm/symbol_list.hpp"
#include "engine/nlvm/variable_decl_item_list.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine::nlvm {
struct Scanner;
struct Statement;

struct ParserContext {
    std::unique_ptr<Scanner> scanner;
    std::unique_ptr<ParserSource> source;
    std::size_t read_position = 0;
    Compiler* compiler = nullptr;
    ClassDeclaration* result = nullptr;
    MethodDeclaration* current_method = nullptr;
    ImportStmt* first_import = nullptr;
    ImportStmt* last_import = nullptr;
    bool documented = true;

    ParserContext();
    ParserContext(ParserContext const&) = delete;
    ParserContext& operator=(ParserContext const&) = delete;
    ~ParserContext();
    void reset();
    bool open_source(FilePath const& path, std::string const& package_name_text, ClassSourcePath const& base, bool latin1);
    void read_source_text(File* file, bool latin1);
    ClassDeclaration* release_result();
    bool parse_source();
    void scan_documentation();
    std::int32_t run_grammar();
    void add_error(CompilerMessageCode code, char const* text, ParserLocation const* location);
    void set_resource(Symbol* resource);
    void add_import(ParserLocation const* location, Symbol* name, std::uint8_t wildcard);
    void declare_class(ParserLocation const* location, std::int32_t modifiers, bool interface_flag, Symbol* name, Symbol* super_name,
                       SymbolList* implemented_symbols);
    void add_field_declarations(ParserLocation const* location, std::int32_t modifiers, Symbol* type_name, std::int32_t dimensions,
                                VariableDeclItemList* items);
    ExpressionView* name_expression(ParserLocation const* location, Symbol* name);
    void add_initializer_block(ParserLocation const* location, bool static_flag, ASTObject* body);
    void add_method(ParserLocation const* location, std::int32_t modifiers, Symbol* return_type_name, std::int32_t return_dimensions,
                    Symbol* name, FormalParameterList* parameters, ASTObject* body);
    void add_constructor(ParserLocation const* location, std::int32_t modifiers, Symbol* name, FormalParameterList* parameters,
                         ASTObject* body);
    ASTObject* local_variable_declaration(ParserLocation const* location, std::int32_t modifiers, Symbol* type_name, std::int32_t dimensions,
                                          VariableDeclItemList* items);
    ASTObject* empty_statement(ParserLocation const* location);
    ASTObject* compound_statement(ParserLocation const* location, Statement* body);
    ASTObject* return_statement(ParserLocation const* location, ExpressionView* value);
    ASTObject* if_else_statement(ParserLocation const* location, ExpressionView* test, Statement* then_branch, Statement* else_branch);
    ASTObject* while_statement(ParserLocation const* location, ExpressionView* test, Statement* body);
    ASTObject* do_while_statement(ParserLocation const* location, Statement* body, ExpressionView* test);
    ASTObject* for_statement(ParserLocation const* location, Statement* initial, ExpressionView* test, Statement* update, Statement* body);
    ASTObject* break_statement(ParserLocation const* location);
    ASTObject* continue_statement(ParserLocation const* location);
    ASTObject* expression_statement(ParserLocation const* location, ExpressionView* expression);
    ASTObject* switch_statement(ParserLocation const* location, ExpressionView* selector, Statement* body);
    ASTObject* statement_list(ParserLocation const* location);
    StatementList* prepend_statement(Statement* statement, StatementList* list);
    ASTObject* case_label(ParserLocation const* location, ExpressionView* label);
    ASTObject* default_label(ParserLocation const* location);
    ASTObject* assignment_expression(ParserLocation const* location, AssignmentOperation operation, ExpressionView* target, ExpressionView* value);
    ASTObject* logic_or_expression(ParserLocation const* location, ExpressionView* left, ExpressionView* right);
    ASTObject* logic_and_expression(ParserLocation const* location, ExpressionView* left, ExpressionView* right);
    ASTObject* equality_expression(ParserLocation const* location, EqualityOperation operation, ExpressionView* left, ExpressionView* right);
    ASTObject* relational_expression(ParserLocation const* location, RelationalOperation operation, ExpressionView* left, ExpressionView* right);
    ASTObject* additive_expression(ParserLocation const* location, AdditiveOperation operation, ExpressionView* left, ExpressionView* right);
    ASTObject* multiplicative_expression(ParserLocation const* location, MultiplicativeOperation operation, ExpressionView* left, ExpressionView* right);
    ASTObject* unary_expression(ParserLocation const* location, UnaryOperation operation, ExpressionView* operand);
    ASTObject* constant_bool_expression(ParserLocation const* location, std::uint8_t value);
    ASTObject* dot_expression(ParserLocation const* location, ExpressionView* object, Symbol* member_name);
    ASTObject* decimal_constant_expression(ParserLocation const* location, Symbol* text);
    ASTObject* hexadecimal_constant_expression(ParserLocation const* location, Symbol* text);
    ASTObject* octal_constant_expression(ParserLocation const* location, Symbol* text);
    ASTObject* constant_float_expression(ParserLocation const* location, Symbol* text);
    ASTObject* constant_char_expression(ParserLocation const* location, Symbol* text);
    ASTObject* constant_string_expression(ParserLocation const* location, Symbol* text);
    ASTObject* prefix_expression(ParserLocation const* location, IncrementOperation operation, ExpressionView* operand);
    ASTObject* postfix_expression(ParserLocation const* location, ExpressionView* operand, IncrementOperation operation);
    ASTObject* parentheses_expression(ParserLocation const* location, ExpressionView* inner);
    ASTObject* shift_expression(ParserLocation const* location, ExpressionView* left, ShiftOperation operation, ExpressionView* right);
    ASTObject* bitwise_expression(ParserLocation const* location, ExpressionView* left, BitwiseOperation operation, ExpressionView* right);
    ASTObject* conditional_expression(ParserLocation const* location, ExpressionView* condition, ExpressionView* then_value,
                                      ExpressionView* else_value);
    ASTObject* method_call_expression(ParserLocation const* location, ExpressionView* target, ExpressionListView const* arguments);
    ASTObject* cast_expression(ParserLocation const* location, ExpressionView* type, ExpressionView* operand);
    ASTObject* new_expression(ParserLocation const* location, Symbol* type_name, ExpressionListView const* arguments);
    ASTObject* new_array_expression(ParserLocation const* location, Symbol* type_name, ExpressionListView const* dimensions,
                                    std::int32_t extra_dimensions);
    ASTObject* array_access_expression(ParserLocation const* location, ExpressionView* array, ExpressionView* index);
    ASTObject* array_initializer_expression(ParserLocation const* location, ExpressionView* first_element);
    ExpressionView* add_array_initializer_element(ExpressionView* initializer, ExpressionView* element);
    ExpressionView* attach_array_initializer(ExpressionView* new_array, ExpressionView* initializer);
    ASTObject* array_type_expression(ParserLocation const* location, ExpressionView* element_type, std::int32_t dimensions);
    ASTObject* instance_of_expression(ParserLocation const* location, ExpressionView* operand, Symbol* type_name, std::int32_t dimensions);
    ASTObject* variable_declaration_item(ParserLocation const* location, Symbol* name, std::int32_t dimensions, ASTObject* initializer);
    ASTObject* variable_declaration_item_list(ParserLocation const* location);
    VariableDeclItemList* prepend_variable_declaration_item(ASTObject* item, VariableDeclItemList* list);
    ASTObject* argument_list();
    ExpressionListView* prepend_argument(ExpressionView* argument, ExpressionListView* list);
    ASTObject* formal_parameter_list();
    FormalParameterList* prepend_formal_parameter(ASTObject* parameter, FormalParameterList* list);
    ASTObject* formal_parameter_declaration(ParserLocation const* location, std::int32_t modifiers, Symbol* type_name, std::int32_t dimensions,
                                            Symbol* name);
    std::int32_t combine_modifiers(ParserLocation const* location, std::int32_t existing, std::int32_t added);
    Symbol* join_names(ParserLocation const* location, Symbol* first, Symbol* second);
    ASTObject* symbol_list(ParserLocation const* location);
    SymbolList* prepend_symbol(Symbol* symbol, SymbolList* list);
    Symbol* null_name() const;
    Symbol* this_name() const;
    Symbol* class_keyword_name() const;
    Symbol* super_name() const;
    Symbol* void_keyword_name() const;
    Symbol* int_keyword_name() const;
    Symbol* bool_keyword_name() const;
    Symbol* byte_keyword_name() const;
    Symbol* short_keyword_name() const;
    Symbol* float_keyword_name() const;
    Symbol* double_keyword_name() const;
    Symbol* char_keyword_name() const;
    Symbol* long_keyword_name() const;
    void reduce_rule(std::int32_t rule, ParserValue& result, ParserValue const* top, ParserLocation const* locations);
    void append_import(ImportStmt* statement);

private:
    void report_syntax_error(ParserLocation const* location, char const* message);
    template <typename Node, typename... Arguments>
    ASTObject* create_registered(ParserLocation const* location, Arguments... arguments);
};
}
