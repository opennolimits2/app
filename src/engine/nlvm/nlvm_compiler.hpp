#pragma once

#include "engine/nlvm/class_source_path.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_import_statement.hpp"

#include <array>
#include <cstddef>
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
struct ExpressionListView;
struct ClassFile;
struct ClassFileCache;
struct InternalTypeCastExpressionView;
struct ReferenceCastExpressionView;
enum class NumericConversion;

struct ImportedClassCacheEntry {
    FilePath path;
    ClassSourcePath state;
    bool found = false;
};

enum class ImportCheck {
    directory_exists,
    contains_classes,
};

enum class CompilerMessageCode : std::int32_t {
    internal_error = 1,
    internal_warning,
    reserved_keyword_not_implemented,
    feature_not_implemented,
    unsupported_feature,
    file_not_found,
    class_not_found,
    cannot_open_file,
    syntax_error,
    syntax_error_with_text,
    multiple_class_definitions,
    invalid_file_extension,
    invalid_class_name,
    type_not_allowed,
    already_defined,
    unknown_symbol,
    member_and_method_same_identifier,
    incompatible_types,
    possible_loss_of_precision,
    unknown_error,
    unknown_type,
    constant_too_large,
    constant_too_small,
    missing_return,
    not_a_valid_method,
    cannot_apply,
    break_outside_loop,
    continue_outside_loop,
    unreachable_statement,
    unreachable_case_label,
    default_outside_switch,
    case_outside_switch,
    constant_expression_required,
    multiple_default_labels,
    duplicate_case_constant,
    division_by_zero_in_constant,
    invalid_unicode_escape,
    invalid_escape_sequence,
    ambiguous_method_call,
    ambiguous_constructor_call,
    variable_might_not_be_initialized,
    variable_might_already_be_initialized,
    variable_might_be_initialized_in_loop,
    repeated_modifier,
    modifier_not_allowed,
    invalid_modifier_combination,
    invalid_forward_reference,
    class_too_large,
    method_too_large,
    code_too_large,
    too_many_local_variables,
    cannot_be_dereferenced,
    not_a_statement,
    non_static_variable_from_static_context,
    non_static_method_from_static_context,
    abstract_method_accessed_directly,
    not_a_class,
    not_a_package,
    method_has_constructor_name,
    constructor_with_wrong_name,
    unknown_method,
    unknown_constructor,
    private_method_access,
    private_constructor_access,
    private_field_access,
    missing_array_dimension,
    final_variable_assignment,
    too_many_array_dimensions,
    non_public_class_access,
    non_public_constructor_access,
    non_public_method_access,
    non_public_field_access,
    final_class_extended,
    cyclic_class_hierarchy,
    no_default_constructor,
    protected_field_access,
    protected_constructor_access,
    protected_method_access,
    override_incompatible_return_type,
    override_final_method,
    override_weaker_access,
    override_non_static_with_static,
    override_static_with_non_static,
    native_method_body,
    native_constructor,
    this_call_outside_constructor,
    this_call_not_first,
    super_call_outside_constructor,
    super_call_not_first,
    this_before_super_constructor,
    super_in_object,
    abstract_instantiation,
    missing_method_body,
    abstract_method_has_body,
    abstract_method_in_concrete_class,
    abstract_method_not_implemented,
    constructor_in_interface,
    interface_expected_after_extends,
    class_expected,
    implements_in_interface,
    duplicate_interface,
    interface_expected_after_implements,
    initializer_in_interface,
    return_outside_method,
    deprecated_method,
    unknown_doc_comment_parameter,
    resource_argument_not_constant,
    base_class_error,
    nested_too_deeply,
};

std::string call_signature_text(TypeInfo const* owner, Symbol* name, ExpressionListView const* arguments);
std::string method_signature_text(TypeInfo const* owner, Symbol* name, FormalParameterList const* parameters);

}
