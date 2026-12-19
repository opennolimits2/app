#pragma once

#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/final_command.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/vm_opcode.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine::nlvm {
enum class IntermediateOpCode : std::int32_t {
    removed = 0x0,
    push_null = 0x1,
    load_int_array = 0x2e,
    load_long_array = 0x2f,
    load_float_array = 0x30,
    load_double_array = 0x31,
    load_reference_array = 0x32,
    load_byte_array = 0x33,
    load_char_array = 0x34,
    load_short_array = 0x35,
    store_int_array = 0x4f,
    store_long_array = 0x50,
    store_float_array = 0x51,
    store_double_array = 0x52,
    store_reference_array = 0x53,
    store_byte_array = 0x54,
    store_char_array = 0x55,
    store_short_array = 0x56,
    pop = 0x57,
    pop_wide = 0x58,
    duplicate = 0x59,
    duplicate_below_one = 0x5a,
    duplicate_below_two = 0x5b,
    duplicate_wide = 0x5c,
    duplicate_wide_below_one = 0x5d,
    duplicate_wide_below_two = 0x5e,
    swap = 0x5f,
    add_int = 0x60,
    add_long = 0x61,
    add_float = 0x62,
    add_double = 0x63,
    subtract_int = 0x64,
    subtract_long = 0x65,
    subtract_float = 0x66,
    subtract_double = 0x67,
    multiply_int = 0x68,
    multiply_long = 0x69,
    multiply_float = 0x6a,
    multiply_double = 0x6b,
    divide_int = 0x6c,
    divide_long = 0x6d,
    divide_float = 0x6e,
    divide_double = 0x6f,
    remainder_int = 0x70,
    remainder_long = 0x71,
    remainder_float = 0x72,
    remainder_double = 0x73,
    negate_int = 0x74,
    negate_long = 0x75,
    negate_float = 0x76,
    negate_double = 0x77,
    shift_left_int = 0x78,
    shift_left_long = 0x79,
    shift_right_int = 0x7a,
    shift_right_long = 0x7b,
    unsigned_shift_right_int = 0x7c,
    unsigned_shift_right_long = 0x7d,
    and_int = 0x7e,
    and_long = 0x7f,
    or_int = 0x80,
    or_long = 0x81,
    exclusive_or_int = 0x82,
    exclusive_or_long = 0x83,
    convert_int_to_long = 0x85,
    convert_int_to_float = 0x86,
    convert_int_to_double = 0x87,
    convert_long_to_int = 0x88,
    convert_long_to_float = 0x89,
    convert_long_to_double = 0x8a,
    convert_float_to_int = 0x8b,
    convert_float_to_long = 0x8c,
    convert_float_to_double = 0x8d,
    convert_double_to_int = 0x8e,
    convert_double_to_long = 0x8f,
    convert_double_to_float = 0x90,
    int_to_byte = 0x91,
    int_to_char = 0x92,
    int_to_short = 0x93,
    compare_long = 0x94,
    compare_float_less = 0x95,
    compare_float_greater = 0x96,
    compare_double_less = 0x97,
    compare_double_greater = 0x98,
    return_int = 0xac,
    return_long = 0xad,
    return_float = 0xae,
    return_double = 0xaf,
    return_reference = 0xb0,
    return_void = 0xb1,
    comment = 0xf9,
    push_int = 0x100,
    push_long = 0x101,
    push_float = 0x102,
    push_double = 0x103,
    push_string = 0x104,
    load_int = 0x105,
    load_long = 0x106,
    load_float = 0x107,
    load_double = 0x108,
    load_reference = 0x109,
    store_int = 0x10a,
    store_long = 0x10b,
    store_float = 0x10c,
    store_double = 0x10d,
    store_reference = 0x10e,
    increment_local = 0x10f,
    if_zero = 0x110,
    if_not_zero = 0x111,
    if_less_than_zero = 0x112,
    if_greater_equal_zero = 0x113,
    if_greater_than_zero = 0x114,
    if_less_equal_zero = 0x115,
    if_less = 0x112,
    if_greater_equal = 0x113,
    if_greater = 0x114,
    if_less_equal = 0x115,
    if_int_equal = 0x116,
    if_int_not_equal = 0x117,
    if_int_less = 0x118,
    if_int_greater_equal = 0x119,
    if_int_greater = 0x11a,
    if_int_less_equal = 0x11b,
    if_reference_equal = 0x11c,
    if_reference_not_equal = 0x11d,
    jump = 0x11e,
    get_static = 0x11f,
    put_static = 0x120,
    get_field = 0x121,
    put_field = 0x122,
    invoke_virtual = 0x123,
    invoke_special = 0x124,
    invoke_static = 0x125,
    invoke_interface = 0x126,
    new_object = 0x127,
    new_array = 0x128,
    new_reference_array = 0x129,
    check_cast = 0x12a,
    instanceof = 0x12b,
    if_null = 0x12d,
    array_length = 0xbe,
    if_non_null = 0x12e,
    multi_new_array = 0x12c,
    if_not_null = 0x12e,
    lookup_switch = 0x12f,
    lookup_switch_entry = 0x130,
    table_switch = 0x131,
    table_switch_entry = 0x132,
    intrinsic_push_reference = 0x133,
    intrinsic_yield = 0x134,
    intrinsic_yield_second_form = 0x135,
    intrinsic_yield_third_form = 0x136,
    intrinsic_sin = 0x137,
    intrinsic_cos = 0x138,
    intrinsic_tan = 0x139,
    intrinsic_sqrt = 0x13a,
    intrinsic_to_radians = 0x13b,
    intrinsic_to_degrees = 0x13c,
    intrinsic_acos = 0x13d,
    intrinsic_asin = 0x13e,
    intrinsic_atan = 0x13f,
    intrinsic_exp = 0x140,
    intrinsic_log = 0x141,
    intrinsic_floor = 0x142,
    intrinsic_ceil = 0x143,
    intrinsic_pow = 0x144,
    intrinsic_atan2 = 0x145,
    intrinsic_abs_int = 0x146,
    intrinsic_abs_float = 0x147,
    intrinsic_abs_double = 0x148,
    intrinsic_abs_long = 0x149,
    intrinsic_min_int = 0x14a,
    intrinsic_max_int = 0x14b,
    intrinsic_min_float = 0x14c,
    intrinsic_max_float = 0x14d,
    intrinsic_min_double = 0x14e,
    intrinsic_max_double = 0x14f,
    intrinsic_min_long = 0x150,
    intrinsic_max_long = 0x151,
    intrinsic_random = 0x152,
    label = 0x153,
};

enum class Intrinsic : std::uint8_t {
    yield = 0,
    initialize_string_class = 1,
    push_reference = 2,
    sin = 3,
    cos = 4,
    tan = 5,
    sqrt = 6,
    to_radians = 7,
    to_degrees = 8,
    acos = 9,
    asin = 10,
    atan = 11,
    exp = 12,
    log = 13,
    floor = 14,
    ceil = 15,
    pow = 16,
    atan2 = 17,
    abs_int = 18,
    abs_float = 19,
    abs_double = 20,
    abs_long = 21,
    min_int = 22,
    max_int = 23,
    min_float = 24,
    max_float = 25,
    min_double = 26,
    max_double = 27,
    min_long = 28,
    max_long = 29,
    random = 30,
};

struct FieldOperand {
    std::uint16_t constant_pool_index;
    std::uint8_t wide;
    std::uint8_t type;
};

struct RangeOperand {
    std::int32_t low;
    std::int32_t high;
};

struct IncrementOperand {
    std::uint16_t local;
    std::int16_t delta;
};

struct ClassDimensionsOperand {
    std::uint16_t constant_pool_index;
    std::int32_t dimensions;
};

struct MethodOperand {
    std::int32_t argument_words;
    std::int32_t return_words;
    std::uint16_t constant_pool_index;
};

struct IntermediateOperand {
    std::int32_t value = 0;
    std::int64_t long_value = 0;
    float float_value = 0;
    double double_value = 0;
    std::uint16_t constant_pool_index = 0;
    std::uint8_t byte = 0;
    FieldOperand field{};
    RangeOperand range{};
    IncrementOperand increment{};
    ClassDimensionsOperand class_dimensions{};
    MethodOperand method{};
};

struct IntermediateCommand {
    IntermediateOperand operand;
    std::string comment;
    std::int32_t line = 0;
    IntermediateOpCode opcode = IntermediateOpCode::removed;
    std::int32_t label = 0;

    IntermediateCommand() {}

    bool refers_to_label(std::int32_t target_label) const;
};

struct FinalFields;

enum class NlvmArrayElementType : std::uint8_t {
    boolean_value = 4,
    char_value = 5,
    float_value = 6,
    double_value = 7,
    byte_value = 8,
    short_value = 9,
    int_value = 10,
    long_value = 11,
};

enum class AssemblerMessageType {
    text,
    class_too_large,
    method_too_large,
    code_too_large,
};

struct StaticMethodTarget {
    ConstantInfo* method_reference = nullptr;
    ConstantInfo* class_name = nullptr;
};

struct AssemblerMessage {
    std::string text;
    AssemblerMessageType type = AssemblerMessageType::text;
    SourceLocation location;

    AssemblerMessage(AssemblerMessageType message_type, char const* message_text, SourceLocation const& message_location);
};

struct FinalFields {
    std::int32_t operand = 0;
    std::int32_t constant_type = 0;
    std::int32_t second_operand = 0;
    std::int32_t third_operand = 0;
};

struct ComparisonLabels {
    std::int32_t true_label;
    std::int32_t end_label;
};

struct ComparisonJump {
    std::optional<IntermediateOpCode> compare;
    IntermediateOpCode true_jump;
    IntermediateOpCode false_jump;
    IntermediateOpCode pop;
    std::int32_t pop_count;
};

struct Assembler {
    ClassFile* class_file = nullptr;
    std::vector<IntermediateCommand> intermediate_commands;
    std::vector<FinalCommand> final_commands;
    std::vector<AssemblerMessage> messages;
    std::string method_description;
    std::unique_ptr<MethodInfo> method;
    std::int32_t label_count = 0;
    std::int32_t target_version = 0;
    std::array<std::uint32_t, 0x102> opcode_counts;
    bool optimize = false;
    bool debug = false;
    bool inline_check = false;
    bool changed = false;
    bool has_this = false;

    void add_error(char const* text, SourceLocation const& location);
    void add_message(AssemblerMessageType type, char const* text, SourceLocation const& location);

    void add_command(IntermediateOpCode opcode, char const* comment, SourceLocation const& location);
    void add_field_command(IntermediateOpCode opcode, std::uint16_t constant_pool_index, bool wide, std::uint8_t type,
                           SourceLocation const& location, char const* comment);
    void add_lookup_switch(std::int32_t const& default_label, std::int32_t pair_count, SourceLocation const& location, char const* comment);
    void add_table_switch(std::int32_t const& default_label, std::int32_t low, std::int32_t high, SourceLocation const& location, char const* comment);
    void add_lookup_switch_entry(std::int32_t key, std::int32_t const& label, SourceLocation const& location, char const* comment);
    void add_new_array(NlvmArrayElementType array_type, SourceLocation const& location, char const* comment);
    void add_multi_new_array(std::uint16_t constant_pool_index, std::int32_t dimensions, SourceLocation const& location, char const* comment);
    IntermediateCommand* append_command(IntermediateOpCode opcode, char const* comment, SourceLocation const& location);
    void add_index_command(std::uint16_t constant_pool_index, IntermediateOpCode opcode, char const* comment, SourceLocation const& location);
    void add_method_command(IntermediateOpCode opcode, std::uint16_t constant_pool_index, std::int32_t argument_words, std::int32_t result_words,
                            SourceLocation const& location, char const* comment);
    std::uint16_t static_field_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& name,
                                              std::string const& descriptor);
    std::uint16_t instance_field_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& name,
                                                std::string const& descriptor);
    std::uint16_t class_constant_index(SourceLocation const& location, std::string const& class_name);
    std::uint16_t static_method_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& name,
                                               std::string const& descriptor);
    std::uint16_t interface_method_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& name,
                                                  std::string const& descriptor);
    bool find_static_method_reference(std::uint16_t constant_pool_index, char const* class_name, StaticMethodTarget* target);
    bool static_method_matches(StaticMethodTarget const* target, char const* name, char const* descriptor);
    void add_static_method_command(std::uint16_t constant_pool_index, std::int32_t argument_words, std::int32_t result_words,
                                   SourceLocation const& location, char const* comment);
    std::uint16_t special_method_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& name,
                                                std::string const& descriptor);
    std::uint16_t virtual_method_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& name,
                                                std::string const& descriptor);
    void add_local_command(std::int32_t variable, IntermediateOpCode opcode, char const* comment, SourceLocation const& location);
    void add_jump_command(std::int32_t const& label, IntermediateOpCode opcode, char const* comment, SourceLocation const& location);
    bool add_push_int(std::int32_t value, SourceLocation const& location);
    bool add_push_long(std::int64_t value, SourceLocation const& location);
    bool add_push_float(float value, SourceLocation const& location);
    bool add_push_double(double value, SourceLocation const& location);
    bool add_push_string(std::string const& text, SourceLocation const& location);
    std::uint16_t add_string_constant(SourceLocation const& location, std::string const& text);

    void add_final_command(Opcode opcode, SourceLocation const& location, std::string& comment);
    bool generate_final_commands();
    std::int32_t analyze_operand_stack(bool remove_unreached_tail, bool* has_unreached_tail, std::int32_t* max_local_words);
    bool assign_code_offsets(std::int32_t* code_size, std::vector<std::int32_t>& label_offsets);
    void report_method_too_large();

    void add_final_load_constant(std::uint16_t constant_pool_index, std::int32_t value, SourceLocation const& location);
    void add_final_load_float_constant(std::uint16_t constant_pool_index, float value, SourceLocation const& location);
    void add_final_load_string_constant(std::uint16_t constant_pool_index, SourceLocation const& location, std::string& comment);
    bool add_final_push_int(std::int32_t value, SourceLocation const& location);
    bool add_final_push_long(std::int64_t value, SourceLocation const& location);
    void add_final_load_long_constant(std::uint16_t constant_pool_index, std::int64_t value, SourceLocation const& location);
    void add_final_load_double_constant(std::uint16_t constant_pool_index, double value, SourceLocation const& location);
    bool add_final_push_float(float value, SourceLocation const& location);
    bool add_final_push_double(double value, SourceLocation const& location);

    bool is_target_with_16_bit_reachable(std::int32_t label, IntermediateCommand const* source, IntermediateCommand const* first,
                                         std::size_t count);

    std::int32_t remove_unused_labels();
    bool thread_jumps();
    std::int32_t replace_reloads_with_duplicates(IntermediateCommand* commands, std::int32_t count);
    std::int32_t optimize_second_window(IntermediateCommand* commands, std::int32_t count);
    std::int32_t optimize_third_window(IntermediateCommand* commands, std::int32_t count);
    std::int32_t optimize_fourth_window(IntermediateCommand* commands, std::int32_t count);
    bool run_peephole_passes(std::int32_t first_pass, std::int32_t pass);
    bool remove_unused_stores();
    bool emit_method_code(bool succeeded);
    bool begin_class();
    void end_class();
    bool add_field(std::string const& name, std::string const& descriptor, std::int32_t modifiers, MethodExtras const* extras);
    bool begin_method(std::string const& name, std::string const& descriptor, std::int32_t modifiers,
                      std::vector<std::string> const* parameter_names, MethodExtras const* extras);
    bool add_native_method(std::string const& name, std::string const& descriptor, std::int32_t modifiers,
                           std::vector<std::string> const* parameter_names, MethodExtras const* extras);
    bool add_abstract_method(std::string const& name, std::string const& descriptor, std::int32_t modifiers,
                             std::vector<std::string> const* parameter_names, MethodExtras const* extras);
    void add_comment_text(std::string const* text);
    bool dump_final_commands();
    std::int32_t collapse_bit_test_boolean(IntermediateCommand* commands);
    std::int32_t simplify_window_default(IntermediateCommand* commands);
    std::int32_t increment_after_duplicated_load(IntermediateCommand* commands);
    std::int32_t increment_after_pushed_constant(IntermediateCommand* commands);
    std::int32_t increment_after_loaded_local(IntermediateCommand* commands);
    std::int32_t simplify_pushed_constant_first(IntermediateCommand* commands, std::int32_t count);
    std::int32_t simplify_adjacent_pair(IntermediateCommand* commands);
    std::int32_t simplify_duplicate_store(IntermediateCommand* commands, bool& wide_duplicate_unmatched);
    std::int32_t simplify_constant_rotation(IntermediateCommand* commands);
    std::int32_t simplify_duplicate_around_store(IntermediateCommand* commands);
    std::int32_t simplify_field_update(IntermediateCommand* commands);
    void emit_intrinsic(std::int32_t intrinsic, std::int32_t argument, SourceLocation const& location);
    void emit_local_variable(IntermediateCommand& command, Opcode short_form_base, Opcode general_form, SourceLocation const& location);
    void emit_increment_local(IntermediateCommand& command, SourceLocation const& location);
    void emit_branch(IntermediateCommand& command, SourceLocation const& location, Opcode near_opcode, Opcode far_opcode);
    void emit_jump(IntermediateCommand& command, SourceLocation const& location);
    void emit_field(IntermediateCommand& command, SourceLocation const& location, Opcode opcode);
    void emit_invoke(IntermediateCommand& command, SourceLocation const& location, Opcode opcode);
    void emit_operand_only(IntermediateCommand& command, SourceLocation const& location, Opcode opcode, std::int32_t operand);
    void emit_label_command(IntermediateCommand& command, SourceLocation const& location, Opcode opcode);
    std::uint16_t reference_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& member_name,
                                           std::string const& descriptor, std::uint16_t (ConstantPool::*find_or_add_reference)(std::uint16_t, std::uint16_t));
    void replace_with_target(IntermediateCommand& command, IntermediateCommand const& target, std::string& saved_comment);
    std::int32_t duplicate_constant(IntermediateCommand* commands);
    std::int32_t duplicate_before_store(IntermediateCommand* commands, IntermediateOpCode duplicate);
    void discard_method();
    IntermediateCommand& append_intermediate_command(IntermediateOpCode opcode, SourceLocation const& location, char const* comment);
    FinalCommand& append_final_command();
    static bool final_command_key_less(FinalCommand const& left, FinalCommand const& right);
    void clear_label(IntermediateCommand& command);
    void assign_command(IntermediateCommand& destination, IntermediateCommand const& source);
    std::int32_t remove_jump_to_next_label(IntermediateCommand* commands, std::uint32_t opcode);
    std::int32_t remove_same_local_round_trip(IntermediateCommand* commands, std::uint32_t opcode);
    std::int32_t simplify_push_int(IntermediateCommand* commands);
    std::int32_t simplify_leading_opcode(IntermediateCommand* commands, IntermediateOpCode opcode);
    std::int32_t simplify_this_field_pop(IntermediateCommand* commands);
    std::int32_t simplify_push_int_with_follower(IntermediateCommand* commands);
    std::int32_t remove_after_increment(IntermediateCommand* commands);
    std::int32_t remove_after_increment_with_load(IntermediateCommand* commands);
    std::int32_t simplify_pushed_constant_pair(IntermediateCommand* commands);
    std::int32_t simplify_pop_of_single_word(IntermediateCommand* commands);
    std::int32_t simplify_pop_of_wide(IntermediateCommand* commands);
    std::int32_t remove_duplicate_and_trailing_pop(IntermediateCommand* commands, IntermediateOpCode trailing_pop);
    void emit_plain(Opcode opcode, FinalFields const& fields, SourceLocation const& location);
    std::int32_t next_label();
    void generate_increment_step(ExpressionView const* operand, IncrementOperation operation, SourceLocation const& location);
    ComparisonLabels allocate_comparison_labels();
    void emit_comparison_value(SourceLocation const& location, ComparisonLabels const& labels, IntermediateOpCode jump);
    void emit_comparison_jumps(SourceLocation const& location, std::int32_t const* false_label, std::int32_t const* true_label,
                               ComparisonJump const& plan);
    std::uint16_t builder_class_index(SourceLocation const& location);
    std::uint16_t builder_constructor_index(SourceLocation const& location, char const* descriptor);
    std::uint16_t object_to_string_index(SourceLocation const& location);
    std::uint16_t builder_append_index(SourceLocation const& location, char const* descriptor);

private:
    static Opcode load_constant_opcode(std::uint16_t constant_pool_index);
    static std::optional<std::uint64_t> fixed_command_size(IntermediateOpCode opcode);
    static ConstantInfo* constant_with_tag(std::vector<std::shared_ptr<ConstantInfo>> const& entries, std::uint64_t index, ConstantPoolTag tag);
    static bool is_return(IntermediateOpCode opcode);
    static bool fits_signed_16(std::int32_t value);
    static bool fits_negated_16(std::int32_t value);
    static bool is_narrow_constant_push(IntermediateOpCode opcode);
    static std::int32_t aligned_switch_start(std::int32_t offset);
    static bool fits_unsigned_16(std::int32_t value);
    static std::uint32_t operation_index(IntermediateOpCode opcode);
    static bool is_commutative_swap_candidate(IntermediateCommand const* commands);
    static bool is_opcode_between(IntermediateOpCode opcode, IntermediateOpCode first, IntermediateOpCode last);
    void remove_command(IntermediateCommand& command);
    void make_increment(IntermediateCommand& command, std::int32_t local, std::int32_t delta);
    void emit_with_comment(IntermediateCommand& source, Opcode opcode, FinalFields const& fields, SourceLocation const& location);
};

bool dump_intermediate_commands(std::vector<IntermediateCommand> const& commands, std::string& description, Assembler* assembler);
}
