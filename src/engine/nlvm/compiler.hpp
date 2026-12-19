#pragma once

#include "engine/nlvm/class_declaration_map.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler_message.hpp"
#include "engine/nlvm/field_variable_declaration.hpp"
#include "engine/nlvm/formal_parameter_declaration.hpp"
#include "engine/nlvm/local_variable_declaration.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/symbol_table.hpp"
#include "engine/nlvm/type_info_map.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::nlvm {
struct ClassFileCache;
struct InternalTypeCastExpressionView;
struct ReferenceCastExpressionView;

struct Compiler {
    bool suppress_warnings = false;
    bool second_flag = false;
    bool report_resource_hints = true;
    std::vector<ClassSourcePath> import_roots;
    std::vector<std::unique_ptr<ASTObject>> objects;
    ClassDeclaration* current_class = nullptr;
    ClassDeclaration* class_definition = nullptr;
    std::vector<CompilerMessage> messages;
    ClassDeclarationMap class_declarations;
    TypeInfoMap class_types;
    TypeInfoMap package_types;
    Declaration* current_field = nullptr;
    CodeBlockDeclaration* current_code_block = nullptr;
    std::vector<std::string> file_stack;
    std::vector<ASTObject*> flow_objects;
    std::vector<ASTObject*> registered_flow_objects;
    std::int32_t loop_depth = 0;
    std::int32_t switch_depth = 0;
    std::int32_t field_initializer_index = 0;
    std::int32_t next_local_index = 0;
    std::map<std::string, ImportedClassCacheEntry> imported_classes;
    std::array<std::map<std::string, bool>, 2> import_caches;
    std::map<std::string, bool> import_directories;
    SymbolTable symbol_table;
    std::array<NameView*, 9> primitive_names;
    NameView* null_name = nullptr;
    NameView* this_name = nullptr;
    NameView* super_name = nullptr;
    NameView* class_keyword_name = nullptr;
    NameView* void_type_name = nullptr;
    NameView* int_type_name = nullptr;
    NameView* boolean_type_name = nullptr;
    NameView* byte_type_name = nullptr;
    NameView* short_type_name = nullptr;
    NameView* float_type_name = nullptr;
    NameView* double_type_name = nullptr;
    NameView* char_type_name = nullptr;
    NameView* long_type_name = nullptr;
    NameView* null_descriptor_name = nullptr;
    NameView* array_class_name = nullptr;
    NameView* object_descriptor_name = nullptr;
    NameView* string_class_name = nullptr;
    std::int32_t nesting_depth = 0;
    bool optimize = true;
    bool latin1_sources = false;

    Compiler(std::vector<ClassSourcePath> const* roots, bool sources_in_latin1);
    ~Compiler();
    Compiler(Compiler const&) = delete;
    Compiler& operator=(Compiler const&) = delete;
    void report_messages(JobState& job, FilePath const& base_directory);
    void clear_messages();
    bool has_errors() const;
    void add_internal_error(char const* text, SourceLocation const& location);
    void add_error(CompilerMessageCode code, char const* text, SourceLocation const& location);
    Symbol* intern_name(char const* text);
    Symbol* intern_string(std::string const& text);
    ClassDeclaration* load_class_declaration(std::string const& name);
    ClassDeclaration* parse_class_file(FilePath const* class_path, std::string const& name, ClassSourcePath const* state);
    ClassDeclaration* find_and_load_class_declaration(TypeInfo const& type);
    TypeInfoResult generate_class_name_from_reference_value_type(TypeInfo const& type);
    TypeInfoResult generate_array_element_value_type_from_array_type(TypeInfo const& type, std::int32_t dimensions);
    bool check_type_definition(SourceLocation const& location, TypeInfo const& type);
    bool check_type_access(SourceLocation const& location, TypeInfo const& type, ClassDeclaration const* accessing_class);
    bool check_get_class_declaration(SourceLocation const& location, TypeInfo const& type, ClassDeclaration** declaration_out);
    bool check_get_package_type(SourceLocation const* location, Symbol* name, TypeInfo* type);
    bool check_get_declaration(SourceLocation const* location, Symbol* name, Declaration** declaration, TypeInfo* type);
    bool is_static_context();
    TypeInfoResult generate_reference_value_type_for_class_name(TypeInfo const& type);
    void add_type_mismatch_error(TypeInfo const& required, TypeInfo const& found, SourceLocation const& location);
    void add_boolean_mismatch_error(ExpressionView const* expression);
    void add_cast_required_error(TypeInfo const& required, TypeInfo const& found, SourceLocation const& location);
    std::int32_t compute_auto_cast_conversion_cost(TypeInfo const* from, TypeInfo const* to);
    void add_warning(CompilerMessageCode code, char const* text, SourceLocation const& location);
    bool resolve_declared_type(SourceLocation const* location, TypeInfo const* type, std::int32_t dimensions, TypeInfo* result);
    bool register_field_declaration(SourceLocation const* location, FieldVariableDeclaration* field);
    bool check_variable_use(SourceLocation const* location, VariableDeclaration* variable);
    bool check_variable_assignment(SourceLocation const* location, VariableDeclaration* variable);
    void add_value_required_error(TypeInfo const* found, SourceLocation const& location);
    void enter_method_scope();
    void declare_method_parameters(CodeBlockDeclaration* code_block);
    void leave_method_locals();
    void leave_method_scope();
    void add_error_for_name(CompilerMessageCode code, Symbol const* name, SourceLocation const& location);
    void enter_declaration(Declaration* declaration);
    void leave_declaration();
    void push_file(std::string const& path);
    void pop_file();
    TypeInfoResult generate_array_class_type();
    void push_local_frame_definition();
    void pop_local_frame_definition();
    bool register_method_declaration(SourceLocation const* location, MethodDeclaration* method);
    bool unescape_literal(SourceLocation const& location, char const* text, std::string* unescaped);
    void register_flow_object(ASTObject* object);
    template <typename Node, typename... Arguments>
    Node* create_object(Arguments&&... arguments) {
        auto object = std::make_unique<Node>(std::forward<Arguments>(arguments)...);
        auto* const created = object.get();
        objects.push_back(std::move(object));
        return created;
    }
    bool check_and_define_formal_parameter(SourceLocation const* location, FormalParameterDeclaration* parameter);
    void push_flow_scope();
    void pop_flow_scope();
    void push_registered_flow_scope();
    void pop_registered_flow_scope();
    bool is_in_method() const;
    TypeInfo const* return_type() const;
    bool check_import_package(FilePath const* package_path, ImportCheck kind);
    bool find_import_package(ClassSourcePath const* root, FilePath const* package_path, ImportCheck kind);
    bool check_import_directory(FilePath* checked, FilePath* target, FilePath* component);
    bool find_class_in_root(ClassSourcePath const* root, std::string const& class_name, FilePath* class_path);
    bool check_import_class(std::string const& class_name, FilePath* class_path, ClassSourcePath* state);
    ClassFile* query_compiling_class();
    std::int32_t allocate_local_slot(SourceLocation const* location, TypeInfo const* type);
    bool check_and_define_local_variable(SourceLocation const* location, LocalVariableDeclaration* variable);
    bool generate_class(ClassDeclaration* declaration, std::int32_t target_version);
    bool compile_class(std::string const& name, ClassFileCache* cache, std::vector<IntrusivePointer<ClassFile>>* generated);
    bool convert_for_assignment(SourceLocation const* location, ExpressionView** value, TypeInfo const* target_type);
    bool expand_binary_reference_operands(SourceLocation const* location, ExpressionView** left, ExpressionView** right);
    bool promote_binary_operands(SourceLocation const* location, ExpressionView** left, ExpressionView** right);
    bool convert_for_cast(SourceLocation const* location, ExpressionView** value, TypeInfo const* target_type);
    bool promote_unary_operand(SourceLocation const* location, ExpressionView** operand);
    void generate_pending_classes(ClassFileCache* cache);
    bool check_cast_expression(ExpressionView* cast, ExpressionView** slot);
    NameView* conversion_result_name(NumericConversion conversion) const;

private:
    enum class ConversionKind {
        mismatch,
        cast_required,
        direct,
        checked_constant,
    };

    struct ConversionPlan {
        ConversionKind kind = ConversionKind::mismatch;
        NumericConversion conversion{};
    };

    struct CastPlan {
        std::optional<NumericConversion> via_int;
        NumericConversion last;
    };

    static ConversionPlan direct_conversion(NumericConversion conversion);
    static ConversionPlan checked_conversion(NumericConversion conversion);
    static ConversionPlan cast_required_conversion();
    static ConversionPlan plan_conversion(char target, char source);
    static std::optional<CastPlan> cast_via_int(char source, NumericConversion last);
    static std::optional<CastPlan> cast_directly(NumericConversion conversion);
    static std::optional<CastPlan> plan_cast(char target, char source);
    void sort_messages();
    ClassDeclaration* next_ready_declaration();
    bool generate_declaration(ClassFileCache* cache, ClassDeclaration* declaration);
    static std::int32_t promotion_index(TypeInfo const& type);
    InternalTypeCastExpressionView* create_promotion_cast(SourceLocation const* location, ExpressionView* operand, NumericConversion conversion);
    ReferenceCastExpressionView* create_reference_cast(SourceLocation const* location, ExpressionView* operand, TypeInfo const& type,
                                                       bool is_explicit_cast);
    std::uint64_t error_count() const;
};
}
