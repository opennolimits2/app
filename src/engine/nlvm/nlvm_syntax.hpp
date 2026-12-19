#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::nlvm {
struct Compiler;
struct ClassDeclaration;
struct CodeBlockDeclaration;
struct MethodDeclaration;
struct InitializerBlock;
struct VariableDeclaration;
struct FieldVariableDeclaration;
struct FormalParameterList;
struct ExpressionView;
struct Assembler;
struct ConstantValue;
struct ImportStmt;
struct StatementList;
struct SymbolList;
struct ExpressionListView;

struct SymbolKey {
    char const* text = nullptr;
    std::size_t hash = 0;
    IntrusivePointer<Symbol> symbol;
};

struct SymbolKeyHash {
    std::size_t operator()(SymbolKey const& key) const {
        return key.hash;
    }
};

struct SymbolKeyEqual {
    bool operator()(SymbolKey const& first, SymbolKey const& second) const {
        return first.hash == second.hash && std::strcmp(first.text, second.text) == 0;
    }
};

using SymbolKeySet = std::unordered_set<SymbolKey, SymbolKeyHash, SymbolKeyEqual>;

template <typename Value>
using SymbolKeyMap = std::unordered_map<SymbolKey, Value*, SymbolKeyHash, SymbolKeyEqual>;

template <typename Value>
using SymbolKeyValueMap = std::unordered_map<SymbolKey, Value, SymbolKeyHash, SymbolKeyEqual>;

using NameView = Symbol;

enum class TypeInfoType {
    none,
    class_name,
    package_name,
    descriptor,
    method_descriptor,
};

struct TypeInfo {
    TypeInfoType type = TypeInfoType::none;
    IntrusivePointer<Symbol> descriptor;

    TypeInfo* assign(TypeInfo const& other);
    void set_class_name(Symbol* symbol);
    void set_package_name(Symbol* symbol);
    void set_descriptor(Symbol* symbol);
    void set_method_descriptor(Symbol* symbol);
    bool is_null_type() const;
    bool is_reference_type() const;
    bool is_array_type() const;
    bool equals(TypeInfo const& other) const;
    std::size_t array_dimensions() const;
    std::string to_string(bool verbose) const;
    void assign_type_symbol(Symbol* symbol, TypeInfoType type, char const* null_message, char const* empty_message);
    bool is_boolean_type() const;
    bool is_string_type(Compiler const* compiler) const;
    bool is_numeric_type() const;
    bool is_integral_or_long_type() const;
    bool has_descriptor_character(char character) const;
    bool is_integral_type() const;
    bool is_arithmetic_type() const;
    char computational_type() const;
    std::optional<char> single_descriptor_character() const;
    bool is_reference_descriptor() const;
    bool is_wide_descriptor() const;
    bool is_void_descriptor() const;
};

struct TypeInfoResult {
    TypeInfo info;
};

struct SourceLocation {
    std::int32_t line = 0;
    std::int32_t column = 0;
};

struct Declaration;

struct ASTObjectWithLocation : ASTObject {
    explicit ASTObjectWithLocation(SourceLocation const& location_value) : location(location_value) {
    }

    SourceLocation location;
};

struct Declaration : ASTObjectWithLocation {
    Declaration(SourceLocation const& location, std::int32_t modifiers_value, Symbol* name_value);
    ~Declaration() override;

    TypeInfo type_info;
    std::int32_t modifiers = 0;
    std::uint8_t check_passed = 0;
    std::uint8_t resolve_passed = 0;
    IntrusivePointer<Symbol> name;

    virtual ClassDeclaration const* query_class_declaration() const;
    virtual VariableDeclaration const* query_variable_declaration() const;
    virtual CodeBlockDeclaration const* query_code_block_declaration() const;
    virtual bool check(Compiler* compiler);
    virtual bool resolve(Compiler* compiler);
    bool report_declaration_not_implemented(Compiler* compiler, char const* suffix) const;
    bool generate_member_initializer(Compiler* compiler, Assembler* assembler);
};

using DeclarationView = Declaration;

struct InterfaceReference {
    TypeInfo type;
    ClassDeclaration* declaration = nullptr;
};

enum class CompilerMessageCode : std::int32_t;

enum class VariableFlag {
    use_error_reported = 1u << 0,
    assignment_error_reported = 1u << 1,
    local = 1u << 2,
};
}

template <>
inline constexpr bool is_flag_enum<engine::nlvm::VariableFlag> = true;

namespace engine::nlvm {

inline bool TypeInfo::is_reference_descriptor() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = descriptor->name;
    if (name.empty()) {
        return false;
    }
    if (name.size() == 1) {
        return name[0] == 'L';
    }
    return name[0] == 'L' || name[0] == '[';
}

inline bool TypeInfo::is_wide_descriptor() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = descriptor->name;
    return name.size() == 1 && (name[0] == 'D' || name[0] == 'J');
}

inline bool TypeInfo::is_void_descriptor() const {
    if (type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = descriptor->name;
    return name.size() == 1 && name[0] == 'V';
}

inline std::optional<char> TypeInfo::single_descriptor_character() const {
    if (type != TypeInfoType::descriptor) {
        return std::nullopt;
    }
    auto const& name = descriptor->name;
    if (name.size() != 1) {
        return std::nullopt;
    }
    return name[0];
}

inline bool resolve_declaration(void* declaration, Compiler* compiler) {
    return static_cast<Declaration*>(declaration)->resolve(compiler);
}
}
