#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/declaration_scope.hpp"
#include "engine/nlvm/field_map.hpp"
#include "engine/nlvm/local_declaration_map.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/method_map.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace engine::nlvm {
struct Compiler;
struct ClassDeclaration;
struct MethodDeclaration;
struct InitializerBlock;
struct VariableDeclaration;
struct FieldVariableDeclaration;
struct Assembler;
struct ImportStmt;
struct SymbolList;
struct ExpressionListView;
struct Declaration;

enum class ConstructorCall {
    none,
    this_call,
    super_call,
};

struct ClassDeclaration : Declaration {
    ClassDeclaration(SourceLocation const& location, FilePath const* source_path, ClassSourcePath const* base_path, Symbol* resource,
                     std::string const* package_name_text, ImportStmt* import_list, std::int32_t class_modifiers, bool interface_value,
                     Symbol* declared_name, Symbol* super_name, SymbolList* implemented, MethodExtras const* method_extras);
    ~ClassDeclaration() override;

    bool hierarchy_checked = false;
    bool selected_for_compilation = false;
    bool compiling = false;
    ClassSourcePath first_path;
    FilePath second_path;
    IntrusivePointer<Symbol> package_name;
    std::string class_name;
    ImportStmt* imports = nullptr;
    IntrusivePointer<Symbol> source_symbol;
    SymbolList* implemented_symbols = nullptr;
    std::vector<FieldVariableDeclaration*> field_list;
    std::vector<MethodDeclaration*> method_list;
    std::vector<Declaration*> members;
    IntrusivePointer<ClassFile> class_file;
    std::vector<std::unique_ptr<DeclarationScope>> scopes;
    LocalDeclarationMap local_declarations;
    FieldMap fields;
    MethodMap methods;
    TypeInfo super_type;
    ClassDeclaration* super_class = nullptr;
    std::vector<InterfaceReference> interface_references;
    std::vector<ClassDeclaration*> interfaces;
    std::vector<ClassDeclaration*> referenced_classes;
    MethodExtras extras;
    bool interface_flag = false;
    bool check_class_hierarchy_ok = false;
    bool documented = false;

    ClassDeclaration const* query_class_declaration() const override;
    ClassFile* query_class_file();
    IntrusivePointer<ClassFile> take_class_file();
    std::string dotted_class_name() const;
    bool check_class_hierarchy(Compiler* compiler);
    bool derives_from(ClassDeclaration const* base, std::int32_t* distance) const;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler);
    bool check(Compiler* compiler) override;
    void add_method_declaration(MethodDeclaration* method);
    void set_type_from_class_name(Compiler* compiler);
    void add_field_declaration(FieldVariableDeclaration* field);
    void add_initializer_block(InitializerBlock* block);
    void add_referenced_class(ClassDeclaration* declaration);
    VariableDeclaration* find_field(bool include_inherited, Compiler* compiler, ClassDeclaration const* scope, Symbol* name,
                                    ClassDeclaration const** declared_in, SourceLocation const* location) const;
    MethodDeclaration* find_method(Compiler* compiler, ClassDeclaration const* scope, Symbol* name, ExpressionListView const* arguments,
                                   ClassDeclaration const** declared_in, ConstructorCall* constructor_call, SourceLocation const* location, bool report_missing) const;
    MethodDeclaration* find_method_by_signature(Compiler* compiler, Symbol* name, Symbol* signature, bool ignore_return_type,
                                                ClassDeclaration const** declared_in, std::int32_t flag) const;

private:
    bool report_modifier_error(Compiler* compiler) const;
    void report_class_name_mismatch(Compiler* compiler) const;
    void report_unimplemented_method(Compiler* compiler, CompilerMessageCode code, MethodDeclaration const* method) const;
};
}
