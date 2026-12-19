#include "engine/nlvm/nlvm_assembler.hpp"

#include "engine/allege.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/class_name_constant.hpp"
#include "engine/nlvm/command_flow.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/field_info.hpp"
#include "engine/nlvm/final_command.hpp"
#include "engine/nlvm/flow_visitor.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/method_info.hpp"
#include "engine/nlvm/name_and_type_constant.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"
#include "engine/nlvm/nlvm_opcode_text.hpp"
#include "engine/nlvm/operand_stack_analysis.hpp"
#include "engine/nlvm/store_use_visitor.hpp"
#include "engine/nlvm/vm_exception.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {
FinalCommand& Assembler::append_final_command() {
    ASSERT(final_commands.size() < std::size_t(INT32_MAX - 1));
    return final_commands.emplace_back();
}

bool Assembler::final_command_key_less(FinalCommand const& left, FinalCommand const& right) {
    return left.constant_type < right.constant_type;
}

namespace {
constexpr std::array INTEGER_CONSTANT_OPCODES = {Opcode::iconst_m1, Opcode::iconst_0, Opcode::iconst_1, Opcode::iconst_2,
                                                 Opcode::iconst_3,  Opcode::iconst_4, Opcode::iconst_5};
}

Opcode Assembler::load_constant_opcode(std::uint16_t constant_pool_index) {
    return constant_pool_index > 0xff ? Opcode::ldc_w : Opcode::ldc;
}

bool Assembler::is_opcode_between(IntermediateOpCode opcode, IntermediateOpCode first, IntermediateOpCode last) {
    return opcode >= first && opcode <= last;
}

std::optional<std::uint64_t> Assembler::fixed_command_size(IntermediateOpCode opcode) {
    if (opcode == IntermediateOpCode::removed || opcode == IntermediateOpCode::comment || opcode == IntermediateOpCode::lookup_switch_entry ||
        opcode == IntermediateOpCode::table_switch_entry || opcode == IntermediateOpCode::label) {
        return 0;
    }
    if (opcode == IntermediateOpCode::push_null || is_opcode_between(opcode, IntermediateOpCode::load_int_array, IntermediateOpCode::load_short_array) ||
        is_opcode_between(opcode, IntermediateOpCode::store_int_array, IntermediateOpCode::exclusive_or_long) ||
        is_opcode_between(opcode, IntermediateOpCode::convert_int_to_long, IntermediateOpCode::compare_double_greater) ||
        is_opcode_between(opcode, IntermediateOpCode::return_int, IntermediateOpCode::return_void) || opcode == IntermediateOpCode::array_length ||
        opcode == IntermediateOpCode::intrinsic_yield_third_form) {
        return 1;
    }
    if (opcode == IntermediateOpCode::new_array || opcode == IntermediateOpCode::intrinsic_yield ||
        opcode == IntermediateOpCode::intrinsic_yield_second_form ||
        is_opcode_between(opcode, IntermediateOpCode::intrinsic_sin, IntermediateOpCode::intrinsic_random)) {
        return 2;
    }
    if (is_opcode_between(opcode, IntermediateOpCode::push_int, IntermediateOpCode::push_string) ||
        is_opcode_between(opcode, IntermediateOpCode::get_static, IntermediateOpCode::new_object) ||
        is_opcode_between(opcode, IntermediateOpCode::new_reference_array, IntermediateOpCode::instanceof)) {
        return 3;
    }
    if (opcode == IntermediateOpCode::multi_new_array) {
        return 4;
    }
    if (opcode == IntermediateOpCode::jump) {
        return 5;
    }
    if (opcode == IntermediateOpCode::increment_local || opcode == IntermediateOpCode::intrinsic_push_reference) {
        return 6;
    }
    if (is_opcode_between(opcode, IntermediateOpCode::if_zero, IntermediateOpCode::if_reference_not_equal) || opcode == IntermediateOpCode::if_null ||
        opcode == IntermediateOpCode::if_non_null) {
        return 8;
    }
    return std::nullopt;
}

IntermediateCommand& Assembler::append_intermediate_command(IntermediateOpCode opcode, SourceLocation const& location, char const* comment) {
    ASSERT(intermediate_commands.size() < std::size_t(INT32_MAX - 1));
    auto& command = intermediate_commands.emplace_back();
    command.line = location.line;
    command.opcode = opcode;
    if (comment != nullptr && debug) {
        command.comment.assign(comment);
    }
    return command;
}

std::uint16_t Assembler::reference_constant_index(SourceLocation const& location, std::string const& class_name, std::string const& member_name,
                                                  std::string const& descriptor,
                                                  std::uint16_t (ConstantPool::*find_or_add_reference)(std::uint16_t, std::uint16_t)) {
    auto const class_index = class_constant_index(location, class_name);
    if (class_index == 0) {
        return 0;
    }
    auto& pool = class_file->constant_pool;
    auto const name_index = pool.find_or_add_utf8_string(member_name);
    if (name_index != 0) {
        auto const descriptor_index = pool.find_or_add_utf8_string(descriptor);
        if (descriptor_index != 0) {
            auto const name_and_type_index = pool.find_or_add_name_and_type(name_index, descriptor_index);
            if (name_and_type_index != 0) {
                auto const reference_index = (pool.*find_or_add_reference)(class_index, name_and_type_index);
                if (reference_index != 0) {
                    return reference_index;
                }
            }
        }
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return 0;
}

void Assembler::add_message(AssemblerMessageType type, char const* text, SourceLocation const& location) {
    messages.emplace_back(type, text, location);
}

void Assembler::add_error(char const* text, SourceLocation const& location) {
    messages.emplace_back(AssemblerMessageType::text, text, location);
}

IntermediateCommand* Assembler::append_command(IntermediateOpCode opcode, char const* comment, SourceLocation const& location) {
    return &append_intermediate_command(opcode, location, comment);
}

void Assembler::add_local_command(std::int32_t variable, IntermediateOpCode opcode, char const* comment, SourceLocation const& location) {
    auto& command = append_intermediate_command(opcode, location, comment);
    command.operand.value = variable;
}

void Assembler::add_jump_command(std::int32_t const& label, IntermediateOpCode opcode, char const* comment, SourceLocation const& location) {
    auto& command = append_intermediate_command(opcode, location, comment);
    command.label = label;
}

bool Assembler::add_push_int(std::int32_t value, SourceLocation const& location) {
    auto& command = append_intermediate_command(IntermediateOpCode::push_int, location, nullptr);
    command.operand.value = value;
    return true;
}

bool Assembler::add_push_float(float value, SourceLocation const& location) {
    auto& command = append_intermediate_command(IntermediateOpCode::push_float, location, nullptr);
    command.operand.float_value = value;
    return true;
}

bool Assembler::add_push_double(double value, SourceLocation const& location) {
    auto& command = append_intermediate_command(IntermediateOpCode::push_double, location, nullptr);
    command.operand.double_value = value;
    return true;
}

bool Assembler::add_push_long(std::int64_t value, SourceLocation const& location) {
    auto& command = append_intermediate_command(IntermediateOpCode::push_long, location, nullptr);
    command.operand.long_value = value;
    return true;
}

std::uint16_t Assembler::add_string_constant(SourceLocation const& location, std::string const& text) {
    auto const utf8_index = class_file->constant_pool.find_or_add_utf8_string(text);
    if (utf8_index != 0) {
        auto const string_index = class_file->constant_pool.find_or_add_string(utf8_index);
        if (string_index != 0) {
            return string_index;
        }
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return 0;
}

void Assembler::add_index_command(std::uint16_t constant_pool_index, IntermediateOpCode opcode, char const* comment,
                                  SourceLocation const& location) {
    auto& command = append_intermediate_command(opcode, location, comment);
    command.operand.constant_pool_index = constant_pool_index;
}

void Assembler::add_method_command(IntermediateOpCode opcode, std::uint16_t constant_pool_index, std::int32_t argument_words,
                                   std::int32_t return_words, SourceLocation const& location, char const* comment) {
    auto& command = append_intermediate_command(opcode, location, comment);
    command.operand.method.constant_pool_index = constant_pool_index;
    command.operand.method.argument_words = argument_words;
    command.operand.method.return_words = return_words;
}

ConstantInfo* Assembler::constant_with_tag(std::vector<std::shared_ptr<ConstantInfo>> const& entries, std::uint64_t index, ConstantPoolTag tag) {
    if (entries.size() <= index) {
        return nullptr;
    }
    auto* const entry = entries[index].get();
    if (entry == nullptr || entry->tag != tag) {
        return nullptr;
    }
    return entry;
}

namespace {
struct MathIntrinsic {
    std::int32_t argument_words;
    std::int32_t result_words;
    char const* name;
    char const* descriptor;
    IntermediateOpCode opcode;
};

constexpr std::array MATH_INTRINSICS = {
    MathIntrinsic{2, 2, "sin", "(D)D", IntermediateOpCode::intrinsic_sin},
    MathIntrinsic{2, 2, "cos", "(D)D", IntermediateOpCode::intrinsic_cos},
    MathIntrinsic{2, 2, "tan", "(D)D", IntermediateOpCode::intrinsic_tan},
    MathIntrinsic{2, 2, "sqrt", "(D)D", IntermediateOpCode::intrinsic_sqrt},
    MathIntrinsic{2, 2, "toRadians", "(D)D", IntermediateOpCode::intrinsic_to_radians},
    MathIntrinsic{2, 2, "floor", "(D)D", IntermediateOpCode::intrinsic_floor},
    MathIntrinsic{2, 2, "ceil", "(D)D", IntermediateOpCode::intrinsic_ceil},
    MathIntrinsic{2, 2, "toDegrees", "(D)D", IntermediateOpCode::intrinsic_to_degrees},
    MathIntrinsic{2, 2, "atan", "(D)D", IntermediateOpCode::intrinsic_atan},
    MathIntrinsic{2, 2, "exp", "(D)D", IntermediateOpCode::intrinsic_exp},
    MathIntrinsic{2, 2, "acos", "(D)D", IntermediateOpCode::intrinsic_acos},
    MathIntrinsic{2, 2, "asin", "(D)D", IntermediateOpCode::intrinsic_asin},
    MathIntrinsic{2, 2, "log", "(D)D", IntermediateOpCode::intrinsic_log},
    MathIntrinsic{2, 2, "abs", "(D)D", IntermediateOpCode::intrinsic_abs_double},
    MathIntrinsic{2, 2, "abs", "(J)J", IntermediateOpCode::intrinsic_abs_long},
    MathIntrinsic{4, 2, "pow", "(DD)D", IntermediateOpCode::intrinsic_pow},
    MathIntrinsic{4, 2, "atan2", "(DD)D", IntermediateOpCode::intrinsic_atan2},
    MathIntrinsic{4, 2, "min", "(DD)D", IntermediateOpCode::intrinsic_min_double},
    MathIntrinsic{4, 2, "max", "(DD)D", IntermediateOpCode::intrinsic_max_double},
    MathIntrinsic{4, 2, "min", "(JJ)J", IntermediateOpCode::intrinsic_min_long},
    MathIntrinsic{4, 2, "max", "(JJ)J", IntermediateOpCode::intrinsic_max_long},
    MathIntrinsic{1, 1, "abs", "(I)I", IntermediateOpCode::intrinsic_abs_int},
    MathIntrinsic{1, 1, "abs", "(F)F", IntermediateOpCode::intrinsic_abs_float},
    MathIntrinsic{2, 1, "min", "(II)I", IntermediateOpCode::intrinsic_min_int},
    MathIntrinsic{2, 1, "max", "(II)I", IntermediateOpCode::intrinsic_max_int},
    MathIntrinsic{2, 1, "min", "(FF)F", IntermediateOpCode::intrinsic_min_float},
    MathIntrinsic{2, 1, "max", "(FF)F", IntermediateOpCode::intrinsic_max_float},
    MathIntrinsic{0, 2, "random", "()D", IntermediateOpCode::intrinsic_random},
};
}

bool Assembler::find_static_method_reference(std::uint16_t constant_pool_index, char const* class_name, StaticMethodTarget* target) {
    *target = StaticMethodTarget{};
    if (class_file == nullptr) {
        return false;
    }
    auto const& entries = class_file->constant_pool.entries;
    auto* const reference = constant_with_tag(entries, constant_pool_index, ConstantPoolTag::static_method);
    if (reference == nullptr) {
        return false;
    }
    auto* const class_entry =
        constant_with_tag(entries, static_cast<StaticMethodReferenceConstant const*>(reference)->class_index, ConstantPoolTag::class_reference);
    if (class_entry == nullptr) {
        return false;
    }
    auto* const name_entry =
        constant_with_tag(entries, static_cast<ClassNameConstant const*>(class_entry)->name_index, ConstantPoolTag::utf8);
    if (name_entry == nullptr) {
        return false;
    }
    if (!name_entry->utf8_equals(class_name)) {
        return false;
    }
    target->method_reference = reference;
    target->class_name = name_entry;
    return true;
}

bool Assembler::static_method_matches(StaticMethodTarget const* target, char const* name, char const* descriptor) {
    if (class_file == nullptr || target->method_reference == nullptr || target->class_name == nullptr) {
        return false;
    }
    auto const& entries = class_file->constant_pool.entries;
    auto* const name_and_type = constant_with_tag(
        entries, static_cast<StaticMethodReferenceConstant const*>(target->method_reference)->name_and_type_index, ConstantPoolTag::name_and_type);
    if (name_and_type == nullptr) {
        return false;
    }
    auto* const name_entry =
        constant_with_tag(entries, static_cast<NameAndTypeConstant const*>(name_and_type)->name_index, ConstantPoolTag::utf8);
    if (name_entry == nullptr) {
        return false;
    }
    if (!name_entry->utf8_equals(name)) {
        return false;
    }
    auto* const descriptor_entry =
        constant_with_tag(entries, static_cast<NameAndTypeConstant const*>(name_and_type)->descriptor_index, ConstantPoolTag::utf8);
    if (descriptor_entry == nullptr) {
        return false;
    }
    return descriptor_entry->utf8_equals(descriptor);
}

void Assembler::add_static_method_command(std::uint16_t constant_pool_index, std::int32_t argument_words, std::int32_t result_words,
                                          SourceLocation const& location, char const* comment) {
    StaticMethodTarget target;
    if (find_static_method_reference(constant_pool_index, "nlvm/lang/Math", &target)) {
        for (auto const& intrinsic : MATH_INTRINSICS) {
            if (intrinsic.argument_words != argument_words || intrinsic.result_words != result_words) {
                continue;
            }
            if (static_method_matches(&target, intrinsic.name, intrinsic.descriptor)) {
                add_command(intrinsic.opcode, comment, location);
                return;
            }
        }
    }
    add_method_command(IntermediateOpCode::invoke_static, constant_pool_index, argument_words, result_words, location, comment);
}

std::uint16_t Assembler::class_constant_index(SourceLocation const& location, std::string const& class_name) {
    auto const name_index = class_file->constant_pool.find_or_add_utf8_string(class_name);
    if (name_index != 0) {
        auto const class_index = class_file->constant_pool.find_or_add_class(name_index);
        if (class_index != 0) {
            return class_index;
        }
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return 0;
}

std::uint16_t Assembler::static_field_constant_index(SourceLocation const& location, std::string const& class_name,
                                                     std::string const& field_name, std::string const& descriptor) {
    return reference_constant_index(location, class_name, field_name, descriptor, &ConstantPool::find_or_add_static_field_reference);
}

std::uint16_t Assembler::instance_field_constant_index(SourceLocation const& location, std::string const& class_name,
                                                       std::string const& field_name, std::string const& descriptor) {
    return reference_constant_index(location, class_name, field_name, descriptor, &ConstantPool::find_or_add_instance_field_reference);
}

std::uint16_t Assembler::virtual_method_constant_index(SourceLocation const& location, std::string const& class_name,
                                                       std::string const& method_name, std::string const& descriptor) {
    return reference_constant_index(location, class_name, method_name, descriptor, &ConstantPool::find_or_add_virtual_method_reference);
}

std::uint16_t Assembler::special_method_constant_index(SourceLocation const& location, std::string const& class_name,
                                                       std::string const& method_name, std::string const& descriptor) {
    return reference_constant_index(location, class_name, method_name, descriptor, &ConstantPool::find_or_add_special_method_reference);
}

std::uint16_t Assembler::static_method_constant_index(SourceLocation const& location, std::string const& class_name,
                                                      std::string const& method_name, std::string const& descriptor) {
    return reference_constant_index(location, class_name, method_name, descriptor, &ConstantPool::find_or_add_static_method_reference);
}

std::uint16_t Assembler::interface_method_constant_index(SourceLocation const& location, std::string const& class_name,
                                                         std::string const& method_name, std::string const& descriptor) {
    return reference_constant_index(location, class_name, method_name, descriptor, &ConstantPool::find_or_add_interface_method_reference);
}

bool Assembler::add_push_string(std::string const& text, SourceLocation const& location) {
    auto const constant_pool_index = add_string_constant(location, text);
    if (constant_pool_index == 0) {
        return false;
    }
    auto& command = append_intermediate_command(IntermediateOpCode::push_string, location, nullptr);
    command.operand.constant_pool_index = constant_pool_index;
    return true;
}

void Assembler::add_command(IntermediateOpCode opcode, char const* comment, SourceLocation const& location) {
    append_intermediate_command(opcode, location, comment);
}

void Assembler::add_field_command(IntermediateOpCode opcode, std::uint16_t constant_pool_index, bool wide, std::uint8_t type,
                                  SourceLocation const& location, char const* comment) {
    auto& command = append_intermediate_command(opcode, location, comment);
    command.operand.field.constant_pool_index = constant_pool_index;
    command.operand.field.wide = wide;
    command.operand.field.type = type;
}

void Assembler::add_lookup_switch(std::int32_t const& default_label, std::int32_t pair_count, SourceLocation const& location,
                                  char const* comment) {
    auto& command = append_intermediate_command(IntermediateOpCode::lookup_switch, location, comment);
    command.label = default_label;
    command.operand.value = pair_count;
}

void Assembler::add_table_switch(std::int32_t const& default_label, std::int32_t low, std::int32_t high, SourceLocation const& location,
                                 char const* comment) {
    auto& command = append_intermediate_command(IntermediateOpCode::table_switch, location, comment);
    command.label = default_label;
    command.operand.range.low = low;
    command.operand.range.high = high;
}

void Assembler::add_lookup_switch_entry(std::int32_t key, std::int32_t const& label, SourceLocation const& location, char const* comment) {
    auto& command = append_intermediate_command(IntermediateOpCode::lookup_switch_entry, location, comment);
    command.label = label;
    command.operand.value = key;
}

void Assembler::add_new_array(NlvmArrayElementType array_type, SourceLocation const& location, char const* comment) {
    auto& command = append_intermediate_command(IntermediateOpCode::new_array, location, comment);
    command.operand.byte = static_cast<std::uint8_t>(array_type);
}

void Assembler::add_multi_new_array(std::uint16_t constant_pool_index, std::int32_t dimensions, SourceLocation const& location,
                                    char const* comment) {
    auto& command = append_intermediate_command(IntermediateOpCode::multi_new_array, location, comment);
    command.operand.class_dimensions.constant_pool_index = constant_pool_index;
    command.operand.class_dimensions.dimensions = dimensions;
}

void Assembler::add_final_load_constant(std::uint16_t constant_pool_index, std::int32_t value, SourceLocation const& location) {
    auto const opcode = load_constant_opcode(constant_pool_index);
    if (!debug) {
        append_final_command().fill_load_constant(opcode, constant_pool_index, 'I', location);
        return;
    }
    std::array<char, 0x100> buffer;
    std::snprintf(buffer.data(), buffer.size(), "%d", value);
    std::string comment(buffer.data());
    auto& command = append_final_command();
    command.fill_load_constant(opcode, constant_pool_index, 'I', location);
    command.comment = std::move(comment);
}

void Assembler::add_final_load_float_constant(std::uint16_t constant_pool_index, float value, SourceLocation const& location) {
    auto const opcode = load_constant_opcode(constant_pool_index);
    if (!debug) {
        append_final_command().fill_load_constant(opcode, constant_pool_index, 'F', location);
        return;
    }
    std::string comment;
    if (std::isnan(value)) {
        comment.assign("NaN");
    } else {
        ClassicLocaleScope const scope;
        format_text(comment, "%gf", static_cast<double>(value));
    }
    auto& command = append_final_command();
    command.fill_load_constant(opcode, constant_pool_index, 'F', location);
    command.comment = std::move(comment);
}

void Assembler::add_final_load_string_constant(std::uint16_t constant_pool_index, SourceLocation const& location, std::string& comment) {
    auto const opcode = (constant_pool_index & 0xff00) != 0 ? Opcode::ldc_w : Opcode::ldc;
    auto& command = append_final_command();
    command.fill_load_constant(opcode, constant_pool_index, 'L', location);
    command.comment = std::move(comment);
}

bool Assembler::add_final_push_int(std::int32_t value, SourceLocation const& location) {
    if (value >= -1 && value <= 5) {
        append_final_command().fill_constant(INTEGER_CONSTANT_OPCODES[static_cast<std::size_t>(value + 1)], location);
        return true;
    }
    if (value == static_cast<std::int8_t>(value)) {
        append_final_command().fill_immediate(Opcode::bipush, value, location);
        return true;
    }
    if (value == static_cast<std::int16_t>(value)) {
        append_final_command().fill_immediate(Opcode::sipush, value, location);
        return true;
    }
    auto const constant_pool_index = class_file->constant_pool.find_or_add_integer(value);
    if (constant_pool_index != 0) {
        add_final_load_constant(constant_pool_index, value, location);
        return true;
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return false;
}

bool Assembler::add_final_push_long(std::int64_t value, SourceLocation const& location) {
    if (value == 1) {
        append_final_command().fill_constant(Opcode::lconst_1, location);
        return true;
    }
    if (value == 0) {
        append_final_command().fill_constant(Opcode::lconst_0, location);
        return true;
    }
    auto const constant_pool_index = class_file->constant_pool.find_or_add_long(value);
    if (constant_pool_index != 0) {
        add_final_load_long_constant(constant_pool_index, value, location);
        return true;
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return false;
}

void Assembler::add_final_load_long_constant(std::uint16_t constant_pool_index, std::int64_t, SourceLocation const& location) {
    if (!debug) {
        append_final_command().fill_load_constant(Opcode::ldc2_w, constant_pool_index, 'J', location);
        return;
    }
    std::string comment("constant long");
    auto& command = append_final_command();
    command.fill_load_constant(Opcode::ldc2_w, constant_pool_index, 'J', location);
    command.comment = std::move(comment);
}

void Assembler::add_final_load_double_constant(std::uint16_t constant_pool_index, double value, SourceLocation const& location) {
    if (!debug) {
        append_final_command().fill_load_constant(Opcode::ldc2_w, constant_pool_index, 'D', location);
        return;
    }
    std::string comment;
    format_text(comment, " constant double = %g", value);
    auto& command = append_final_command();
    command.fill_load_constant(Opcode::ldc2_w, constant_pool_index, 'D', location);
    command.comment = std::move(comment);
}

bool Assembler::add_final_push_float(float value, SourceLocation const& location) {
    auto const bits = std::bit_cast<std::uint32_t>(value);
    if (bits == 0x40000000) {
        append_final_command().fill_constant(Opcode::fconst_2, location);
        return true;
    }
    if (bits == 0x3f800000) {
        append_final_command().fill_constant(Opcode::fconst_1, location);
        return true;
    }
    if (bits == 0) {
        append_final_command().fill_constant(Opcode::fconst_0, location);
        return true;
    }
    auto const constant_pool_index = class_file->constant_pool.find_or_add_float(value);
    if (constant_pool_index != 0) {
        add_final_load_float_constant(constant_pool_index, value, location);
        return true;
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return false;
}

bool Assembler::add_final_push_double(double value, SourceLocation const& location) {
    auto const bits = std::bit_cast<std::uint64_t>(value);
    if (bits == 0x3ff0000000000000) {
        append_final_command().fill_constant(Opcode::dconst_1, location);
        return true;
    }
    if (bits == 0) {
        append_final_command().fill_constant(Opcode::dconst_0, location);
        return true;
    }
    auto const constant_pool_index = class_file->constant_pool.find_or_add_double(value);
    if (constant_pool_index != 0) {
        add_final_load_double_constant(constant_pool_index, value, location);
        return true;
    }
    add_message(AssemblerMessageType::class_too_large, nullptr, location);
    return false;
}

bool Assembler::is_target_with_16_bit_reachable(std::int32_t label, IntermediateCommand const* source, IntermediateCommand const* first,
                                                std::size_t count) {
    ASSERT(source >= first && first + count > source);
    auto const source_index = source - first;
    std::size_t label_index = 0;
    while (label_index < count && (first[label_index].opcode != IntermediateOpCode::label || first[label_index].label != label)) {
        ++label_index;
    }
    if (label_index == count) {
        add_error("label not found", SourceLocation{});
        return false;
    }
    auto const target_index = static_cast<std::ptrdiff_t>(label_index);
    auto const lower = target_index < source_index ? target_index : source_index;
    auto const upper = target_index > source_index ? target_index : source_index;
    std::uint64_t distance = 0;
    for (auto index = lower; index < upper; ++index) {
        auto const& command = first[index];
        auto const opcode = command.opcode;
        if (auto const size = fixed_command_size(opcode)) {
            distance += *size;
            continue;
        }
        if (is_opcode_between(opcode, IntermediateOpCode::load_int, IntermediateOpCode::store_reference)) {
            auto const variable = static_cast<std::uint32_t>(command.operand.value);
            if (variable > 3) {
                distance += variable > 0xff ? 4 : 2;
            } else {
                distance += 1;
            }
            continue;
        }
        if (opcode == IntermediateOpCode::lookup_switch) {
            distance += static_cast<std::uint32_t>(command.operand.value) * 8 + 0xc;
            continue;
        }
        if (opcode == IntermediateOpCode::table_switch) {
            auto const span = static_cast<std::uint32_t>(command.operand.range.high) - static_cast<std::uint32_t>(command.operand.range.low);
            distance += static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(span * 4 + 0x14)));
            continue;
        }
        std::string message;
        format_text(message, "unknown intermediate opcode in isTargetWith16BitReachable: %d", static_cast<std::int32_t>(opcode));
        add_error(message.c_str(), SourceLocation{});
        return false;
    }
    return distance < 0x7fff;
}

void Assembler::clear_label(IntermediateCommand& command) {
    if (command.label == 0) {
        return;
    }
    changed = true;
    command.label = 0;
}

bool Assembler::is_return(IntermediateOpCode opcode) {
    return opcode >= IntermediateOpCode::return_int && opcode <= IntermediateOpCode::return_void;
}

void Assembler::replace_with_target(IntermediateCommand& command, IntermediateCommand const& target, std::string& saved_comment) {
    auto const line = command.line;
    saved_comment = command.comment;
    if (command.label != target.label) {
        changed = true;
    }
    command = target;
    command.line = line;
    command.comment = saved_comment;
}

std::int32_t Assembler::duplicate_constant(IntermediateCommand* commands) {
    if (commands[1].label != commands[0].label) {
        changed = true;
    }
    commands[1] = commands[0];
    return 2;
}

std::int32_t Assembler::duplicate_before_store(IntermediateCommand* commands, IntermediateOpCode duplicate) {
    if (commands[0].operand.value != commands[1].operand.value) {
        return 0;
    }
    if (commands[1].label != commands[0].label) {
        changed = true;
    }
    commands[1] = commands[0];
    clear_label(commands[0]);
    commands[0].opcode = duplicate;
    return 2;
}

std::int32_t Assembler::remove_unused_labels() {
    std::int32_t removed = 0;
    auto& commands = intermediate_commands;
    for (auto index = commands.size(); index > 0; --index) {
        auto const& candidate = commands[index - 1];
        if (candidate.opcode != IntermediateOpCode::label) {
            continue;
        }
        auto used = false;
        for (auto const& command : commands) {
            if (command.refers_to_label(candidate.label)) {
                used = true;
                break;
            }
        }
        if (used) {
            continue;
        }
        commands.erase(commands.begin() + static_cast<std::ptrdiff_t>(index - 1));
        ++removed;
    }
    if (commands.size() < 2) {
        return removed;
    }
    for (auto index = commands.size(); index > 1; --index) {
        auto const& second = commands[index - 1];
        auto const& first = commands[index - 2];
        if (second.opcode != IntermediateOpCode::label || first.opcode != IntermediateOpCode::label) {
            continue;
        }
        for (auto& command : commands) {
            if (command.refers_to_label(second.label)) {
                command.label = first.label;
            }
        }
        commands.erase(commands.begin() + static_cast<std::ptrdiff_t>(index - 1));
        ++removed;
    }
    return removed;
}

bool Assembler::thread_jumps() {
    std::string saved_comment;
    auto& commands = intermediate_commands;
    if (commands.empty()) {
        return false;
    }
    auto threaded = false;
    std::int32_t round = 0;
    while (true) {
        auto changed_this_round = false;
        auto const count = static_cast<std::ptrdiff_t>(commands.size());
        auto const limit = count > 1 ? count : 1;
        for (std::ptrdiff_t index = 0; index != limit; ++index) {
            auto& command = commands[static_cast<std::size_t>(index)];
            auto const is_jump = command.opcode == IntermediateOpCode::jump;
            auto const is_conditional_jump_or_switch =
                (command.opcode >= IntermediateOpCode::if_zero && command.opcode <= IntermediateOpCode::if_reference_not_equal) ||
                (command.opcode >= IntermediateOpCode::lookup_switch && command.opcode <= IntermediateOpCode::table_switch_entry);
            if (!is_conditional_jump_or_switch && !is_jump) {
                continue;
            }
            std::ptrdiff_t label_index = 0;
            while (label_index != limit && (commands[static_cast<std::size_t>(label_index)].opcode != IntermediateOpCode::label ||
                                            commands[static_cast<std::size_t>(label_index)].label != command.label)) {
                ++label_index;
            }
            if (label_index == limit) {
                continue;
            }
            for (auto target_index = label_index + 1; target_index < count; ++target_index) {
                auto const& target = commands[static_cast<std::size_t>(target_index)];
                if (target.opcode == IntermediateOpCode::comment || target.opcode == IntermediateOpCode::label) {
                    continue;
                }
                if (!is_jump) {
                    if (target.opcode == IntermediateOpCode::jump) {
                        auto updated = command;
                        updated.label = target.label;
                        if (command.label != updated.label) {
                            changed = true;
                        }
                        command = updated;
                        changed_this_round = true;
                    }
                    break;
                }
                if (target.opcode == IntermediateOpCode::jump || is_return(target.opcode)) {
                    replace_with_target(command, target, saved_comment);
                    changed_this_round = true;
                }
                break;
            }
        }
        if (round == 2 || !changed_this_round) {
            return threaded;
        }
        ++round;
        threaded = true;
        if (commands.empty()) {
            return threaded;
        }
    }
}

std::int32_t Assembler::replace_reloads_with_duplicates(IntermediateCommand* commands, std::int32_t count) {
    if (count >= 4 && commands[0].opcode == IntermediateOpCode::load_reference) {
        if (commands[1].opcode != IntermediateOpCode::get_field || commands[2].opcode != IntermediateOpCode::load_reference ||
            commands[3].opcode != IntermediateOpCode::get_field || commands[0].operand.value != commands[2].operand.value ||
            commands[1].operand.field.constant_pool_index != commands[3].operand.field.constant_pool_index) {
            return 0;
        }
        clear_label(commands[2]);
        commands[2].opcode = commands[1].operand.field.wide == 0 ? IntermediateOpCode::duplicate : IntermediateOpCode::duplicate_wide;
        clear_label(commands[3]);
        commands[3].opcode = IntermediateOpCode::removed;
        return 4;
    }
    if (count < 2) {
        return 0;
    }
    switch (commands[0].opcode) {
    case IntermediateOpCode::push_int:
    case IntermediateOpCode::push_float:
        if (commands[1].opcode != IntermediateOpCode::duplicate) {
            return 0;
        }
        return duplicate_constant(commands);
    case IntermediateOpCode::push_double:
        if (commands[1].opcode != IntermediateOpCode::duplicate_wide) {
            return 0;
        }
        return duplicate_constant(commands);
    case IntermediateOpCode::store_int:
        if (commands[1].opcode != IntermediateOpCode::load_int) {
            return 0;
        }
        return duplicate_before_store(commands, IntermediateOpCode::duplicate);
    case IntermediateOpCode::store_long:
        if (commands[1].opcode != IntermediateOpCode::load_long) {
            return 0;
        }
        return duplicate_before_store(commands, IntermediateOpCode::duplicate_wide);
    case IntermediateOpCode::store_float:
        if (commands[1].opcode != IntermediateOpCode::load_float) {
            return 0;
        }
        return duplicate_before_store(commands, IntermediateOpCode::duplicate);
    case IntermediateOpCode::store_double:
        if (commands[1].opcode != IntermediateOpCode::load_double) {
            return 0;
        }
        return duplicate_before_store(commands, IntermediateOpCode::duplicate_wide);
    case IntermediateOpCode::store_reference:
        if (commands[1].opcode != IntermediateOpCode::load_reference) {
            return 0;
        }
        return duplicate_before_store(commands, IntermediateOpCode::duplicate);
    case IntermediateOpCode::jump:
        if (commands[1].opcode == IntermediateOpCode::label) {
            return 0;
        }
        clear_label(commands[1]);
        commands[1].opcode = IntermediateOpCode::removed;
        return 2;
    case IntermediateOpCode::get_static:
        if (commands[1].opcode != IntermediateOpCode::get_static ||
            commands[0].operand.field.constant_pool_index != commands[1].operand.field.constant_pool_index) {
            return 0;
        }
        clear_label(commands[1]);
        commands[1].opcode = commands[0].operand.field.wide == 0 ? IntermediateOpCode::duplicate : IntermediateOpCode::duplicate_wide;
        return 2;
    case IntermediateOpCode::put_static: {
        if (commands[1].opcode != IntermediateOpCode::get_static ||
            commands[0].operand.field.constant_pool_index != commands[1].operand.field.constant_pool_index) {
            return 0;
        }
        auto const duplicate = commands[0].operand.field.wide == 0 ? IntermediateOpCode::duplicate : IntermediateOpCode::duplicate_wide;
        if (commands[1].label != commands[0].label) {
            changed = true;
        }
        commands[1] = commands[0];
        clear_label(commands[0]);
        commands[0].opcode = duplicate;
        return 2;
    }
    default:
        return 0;
    }
}

bool Assembler::fits_signed_16(std::int32_t value) {
    return value == static_cast<std::int16_t>(value);
}

bool Assembler::fits_unsigned_16(std::int32_t value) {
    return (static_cast<std::uint32_t>(value) >> 16) == 0;
}

bool Assembler::fits_negated_16(std::int32_t value) {
    return ((static_cast<std::uint32_t>(value) + 0x7fff) >> 16) == 0;
}

std::uint32_t Assembler::operation_index(IntermediateOpCode opcode) {
    auto const difference = static_cast<std::uint32_t>(opcode) - 0x60;
    return (difference >> 2) | (static_cast<std::uint32_t>(opcode) << 30);
}

void Assembler::remove_command(IntermediateCommand& command) {
    clear_label(command);
    command.opcode = IntermediateOpCode::removed;
}

void Assembler::assign_command(IntermediateCommand& destination, IntermediateCommand const& source) {
    if (destination.label != source.label) {
        changed = true;
    }
    destination = source;
}

void Assembler::make_increment(IntermediateCommand& command, std::int32_t local, std::int32_t delta) {
    clear_label(command);
    command.opcode = IntermediateOpCode::increment_local;
    command.operand.increment.local = static_cast<std::uint16_t>(local);
    command.operand.increment.delta = static_cast<std::int16_t>(delta);
}

std::int32_t Assembler::remove_jump_to_next_label(IntermediateCommand* commands, std::uint32_t opcode) {
    if (commands[1].opcode != IntermediateOpCode::label || commands[0].label != commands[1].label) {
        return 0;
    }
    auto const shifted = opcode - 0x110;
    if (shifted > 0x1e) {
        return 0;
    }
    auto const bit = std::uint32_t{1} << shifted;
    if ((bit & 0x3fc0) != 0) {
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::pop_wide;
        return 2;
    }
    if ((bit & 0x6000003f) != 0) {
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::pop;
        return 2;
    }
    return 0;
}

std::int32_t Assembler::remove_same_local_round_trip(IntermediateCommand* commands, std::uint32_t opcode) {
    auto const loads_same_local = commands[0].operand.value == commands[1].operand.value;
    auto const second = commands[1].opcode;
    auto const second_is_store = second >= IntermediateOpCode::store_int && second <= IntermediateOpCode::store_reference;
    auto const first = static_cast<IntermediateOpCode>(opcode);
    auto const first_is_load = first >= IntermediateOpCode::load_int && first <= IntermediateOpCode::load_reference;
    if (!loads_same_local || !first_is_load || !second_is_store) {
        return remove_jump_to_next_label(commands, opcode);
    }
    remove_command(commands[0]);
    remove_command(commands[1]);
    return 2;
}

std::int32_t Assembler::simplify_push_int(IntermediateCommand* commands) {
    auto const value = commands[0].operand.value;
    constexpr auto SURROGATE = static_cast<std::uint32_t>(IntermediateOpCode::push_int);
    if (value == 0) {
        switch (operation_index(commands[1].opcode)) {
        case 0:
        case 1:
        case 8:
            remove_command(commands[0]);
            remove_command(commands[1]);
            return 2;
        case 2:
            clear_label(commands[0]);
            commands[0].opcode = IntermediateOpCode::pop;
            clear_label(commands[1]);
            commands[1].opcode = IntermediateOpCode::push_int;
            commands[1].operand.value = 0;
            return 2;
        default:
            return remove_jump_to_next_label(commands, SURROGATE);
        }
    }
    if (value == 0xffff) {
        if (commands[1].opcode != IntermediateOpCode::and_int) {
            return remove_jump_to_next_label(commands, SURROGATE);
        }
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::int_to_char;
        remove_command(commands[1]);
        return 2;
    }
    if (value == 1) {
        switch (commands[1].opcode) {
        case IntermediateOpCode::if_not_zero:
            remove_command(commands[0]);
            commands[1].opcode = IntermediateOpCode::jump;
            return 2;
        case IntermediateOpCode::if_zero:
        case IntermediateOpCode::multiply_int:
            remove_command(commands[0]);
            remove_command(commands[1]);
            return 2;
        default:
            return remove_jump_to_next_label(commands, SURROGATE);
        }
    }
    return remove_jump_to_next_label(commands, SURROGATE);
}

std::int32_t Assembler::simplify_leading_opcode(IntermediateCommand* commands, IntermediateOpCode opcode) {
    auto const opcode_value = static_cast<std::uint32_t>(opcode);
    if (opcode < IntermediateOpCode::push_int || opcode > IntermediateOpCode::jump) {
        return remove_same_local_round_trip(commands, opcode_value);
    }
    switch (opcode) {
    case IntermediateOpCode::push_int:
        return simplify_push_int(commands);
    case IntermediateOpCode::push_long:
        if (commands[0].operand.long_value == 1 && commands[1].opcode == IntermediateOpCode::multiply_long) {
            remove_command(commands[0]);
            remove_command(commands[1]);
            return 2;
        }
        return remove_jump_to_next_label(commands, opcode_value);
    case IntermediateOpCode::push_float:
        if (commands[0].operand.float_value == 1.0f && commands[1].opcode == IntermediateOpCode::multiply_float) {
            remove_command(commands[0]);
            remove_command(commands[1]);
            return 2;
        }
        return remove_jump_to_next_label(commands, opcode_value);
    case IntermediateOpCode::push_double:
        if (commands[0].operand.double_value == 1.0 && commands[1].opcode == IntermediateOpCode::multiply_double) {
            remove_command(commands[0]);
            remove_command(commands[1]);
            return 2;
        }
        return remove_jump_to_next_label(commands, opcode_value);
    case IntermediateOpCode::jump:
        if (commands[1].opcode == IntermediateOpCode::label && commands[0].label == commands[1].label) {
            clear_label(commands[0]);
            commands[0].opcode = IntermediateOpCode::removed;
            return 1;
        }
        return remove_jump_to_next_label(commands, opcode_value);
    default:
        return remove_same_local_round_trip(commands, opcode_value);
    }
}

bool Assembler::is_commutative_swap_candidate(IntermediateCommand const* commands) {
    if (commands[1].opcode != IntermediateOpCode::load_int || commands[2].opcode != IntermediateOpCode::load_int) {
        return false;
    }
    switch (commands[3].opcode) {
    case IntermediateOpCode::add_int:
    case IntermediateOpCode::multiply_int:
    case IntermediateOpCode::and_int:
    case IntermediateOpCode::or_int:
    case IntermediateOpCode::exclusive_or_int:
        break;
    default:
        return false;
    }
    return commands[0].operand.value == commands[2].operand.value && commands[0].operand.value != commands[1].operand.value;
}

std::int32_t Assembler::simplify_this_field_pop(IntermediateCommand* commands) {
    auto const popped = commands[2].opcode;
    auto const wide = commands[1].operand.field.wide != 0;
    if (!wide && popped == IntermediateOpCode::pop_wide) {
        remove_command(commands[0]);
        remove_command(commands[1]);
        clear_label(commands[2]);
        commands[2].opcode = IntermediateOpCode::pop;
        return 3;
    }
    if ((!wide && popped == IntermediateOpCode::pop) || (wide && popped == IntermediateOpCode::pop_wide)) {
        remove_command(commands[0]);
        remove_command(commands[1]);
        remove_command(commands[2]);
        return 3;
    }
    return remove_same_local_round_trip(commands, static_cast<std::uint32_t>(IntermediateOpCode::load_reference));
}

std::int32_t Assembler::simplify_push_int_with_follower(IntermediateCommand* commands) {
    auto const value = commands[0].operand.value;
    auto const second = commands[1].opcode;
    auto const third = commands[2].opcode;
    if (value == 0xff && second == IntermediateOpCode::and_int && third == IntermediateOpCode::int_to_byte) {
        remove_command(commands[0]);
        remove_command(commands[1]);
        return 3;
    }
    if (value >= 1 && value <= 0x7f && second == IntermediateOpCode::and_int &&
        third == IntermediateOpCode::int_to_byte) {
        remove_command(commands[2]);
        return 3;
    }
    if (second == IntermediateOpCode::add_int && third == IntermediateOpCode::store_int && fits_unsigned_16(commands[2].operand.value) &&
        value >= INT16_MIN && value <= INT16_MAX) {
        auto const local = commands[2].operand.value;
        auto const stored = IntermediateCommand(commands[2]);
        commands[0] = stored;
        clear_label(commands[1]);
        commands[1].opcode = IntermediateOpCode::increment_local;
        commands[1].operand.increment.local = static_cast<std::uint16_t>(local);
        commands[1].operand.increment.delta = static_cast<std::int16_t>(value);
        remove_command(commands[2]);
        return 3;
    }
    return simplify_push_int(commands);
}

std::int32_t Assembler::collapse_bit_test_boolean(IntermediateCommand* commands) {
    remove_command(commands[2]);
    remove_command(commands[3]);
    if (debug && commands[2].comment.empty()) {
        commands[2].comment = "optimized  (i&1) != 0 ? 1 : 0";
    }
    return 4;
}

std::int32_t Assembler::simplify_window_default(IntermediateCommand* commands) {
    auto const opcode = commands[0].opcode;
    if (has_this && opcode == IntermediateOpCode::load_reference) {
        if (commands[0].operand.value == 0 && commands[1].opcode == IntermediateOpCode::get_field) {
            return simplify_this_field_pop(commands);
        }
        return remove_same_local_round_trip(commands, static_cast<std::uint32_t>(IntermediateOpCode::load_reference));
    }
    if (opcode == IntermediateOpCode::push_int) {
        return simplify_push_int_with_follower(commands);
    }
    return simplify_leading_opcode(commands, opcode);
}

std::int32_t Assembler::optimize_second_window(IntermediateCommand* commands, std::int32_t count) {
    if (count < 2) {
        return 0;
    }
    auto const opcode = commands[0].opcode;
    if (count >= 8 && opcode == IntermediateOpCode::push_int &&
        (commands[0].operand.value == 1 && commands[1].opcode == IntermediateOpCode::and_int &&
         commands[2].opcode == IntermediateOpCode::if_not_zero && commands[3].opcode == IntermediateOpCode::push_int &&
         commands[3].operand.value == 0 && commands[4].opcode == IntermediateOpCode::jump &&
         commands[5].opcode == IntermediateOpCode::label && commands[6].opcode == IntermediateOpCode::push_int &&
         commands[6].operand.value == 1 && commands[7].opcode == IntermediateOpCode::label && commands[2].label == commands[5].label &&
         commands[4].label == commands[7].label)) {
        return collapse_bit_test_boolean(commands);
    }
    if (count >= 4 && opcode == IntermediateOpCode::store_int && is_commutative_swap_candidate(commands)) {
        std::swap(commands[1], commands[2]);
        return 4;
    }
    if (count >= 3) {
        return simplify_window_default(commands);
    }
    return simplify_leading_opcode(commands, opcode);
}

std::int32_t Assembler::remove_after_increment(IntermediateCommand* commands) {
    remove_command(commands[1]);
    remove_command(commands[2]);
    remove_command(commands[3]);
    return 4;
}

std::int32_t Assembler::remove_after_increment_with_load(IntermediateCommand* commands) {
    remove_command(commands[2]);
    remove_command(commands[3]);
    remove_command(commands[4]);
    return 5;
}

std::int32_t Assembler::simplify_pushed_constant_pair(IntermediateCommand* commands) {
    if (commands[1].opcode != IntermediateOpCode::push_int) {
        return 0;
    }
    auto const third = commands[2].opcode;
    if (third == IntermediateOpCode::if_int_greater_equal) {
        if (commands[0].operand.value >= commands[1].operand.value) {
            return 0;
        }
        remove_command(commands[0]);
        remove_command(commands[1]);
        remove_command(commands[2]);
        return 3;
    }
    if (third != IntermediateOpCode::store_int) {
        return 0;
    }
    auto const saved = IntermediateCommand(commands[0]);
    assign_command(commands[0], commands[1]);
    assign_command(commands[1], commands[2]);
    assign_command(commands[2], saved);
    return 3;
}

std::int32_t Assembler::increment_after_duplicated_load(IntermediateCommand* commands) {
    auto const local = commands[0].operand.value;
    if (commands[2].opcode != IntermediateOpCode::push_int || commands[4].opcode != IntermediateOpCode::store_int ||
        commands[4].operand.value != local || !fits_unsigned_16(local)) {
        return 0;
    }
    auto const constant = commands[2].operand.value;
    if (commands[3].opcode == IntermediateOpCode::add_int && fits_signed_16(constant)) {
        make_increment(commands[1], local, constant);
        return remove_after_increment_with_load(commands);
    }
    if (commands[3].opcode == IntermediateOpCode::subtract_int && fits_negated_16(constant)) {
        make_increment(commands[1], local, static_cast<std::int32_t>(0 - static_cast<std::uint32_t>(constant)));
        return remove_after_increment_with_load(commands);
    }
    return 0;
}

std::int32_t Assembler::increment_after_pushed_constant(IntermediateCommand* commands) {
    auto const local = commands[0].operand.value;
    auto const constant = commands[1].operand.value;
    if (commands[4].opcode != IntermediateOpCode::store_int || commands[4].operand.value != local || !fits_unsigned_16(local)) {
        return 0;
    }
    if (commands[2].opcode == IntermediateOpCode::add_int && commands[3].opcode == IntermediateOpCode::duplicate &&
        fits_signed_16(constant)) {
        assign_command(commands[1], commands[0]);
        make_increment(commands[0], local, constant);
        return remove_after_increment_with_load(commands);
    }
    if (commands[2].opcode == IntermediateOpCode::subtract_int && commands[3].opcode == IntermediateOpCode::duplicate &&
        fits_negated_16(constant)) {
        assign_command(commands[1], commands[0]);
        make_increment(commands[0], local, static_cast<std::int32_t>(0 - static_cast<std::uint32_t>(constant)));
        return remove_after_increment_with_load(commands);
    }
    return 0;
}

std::int32_t Assembler::increment_after_loaded_local(IntermediateCommand* commands) {
    auto const local = commands[0].operand.value;
    auto const constant = commands[1].operand.value;
    auto const stored = commands[3].operand.value;
    if (commands[1].opcode == IntermediateOpCode::push_int && commands[2].opcode == IntermediateOpCode::add_int &&
        commands[3].opcode == IntermediateOpCode::store_int && stored == local && fits_signed_16(constant) && fits_unsigned_16(local)) {
        make_increment(commands[0], local, constant);
        return remove_after_increment(commands);
    }
    if (commands[1].opcode != IntermediateOpCode::push_int) {
        return 0;
    }
    if (commands[2].opcode == IntermediateOpCode::subtract_int && commands[3].opcode == IntermediateOpCode::store_int && stored == local &&
        fits_negated_16(constant) && fits_unsigned_16(local)) {
        make_increment(commands[0], local, static_cast<std::int32_t>(0 - static_cast<std::uint32_t>(constant)));
        return remove_after_increment(commands);
    }
    if (commands[2].opcode == IntermediateOpCode::add_int && commands[3].opcode == IntermediateOpCode::store_int && stored != local &&
        fits_signed_16(constant) && fits_unsigned_16(stored)) {
        assign_command(commands[1], commands[3]);
        make_increment(commands[2], stored, constant);
        remove_command(commands[3]);
        return 4;
    }
    if (commands[2].opcode != IntermediateOpCode::subtract_int || commands[3].opcode != IntermediateOpCode::store_int || stored == local ||
        !fits_negated_16(constant) || !fits_unsigned_16(stored)) {
        return 0;
    }
    assign_command(commands[1], commands[3]);
    make_increment(commands[2], stored, static_cast<std::int32_t>(0 - static_cast<std::uint32_t>(constant)));
    remove_command(commands[3]);
    return 4;
}

std::int32_t Assembler::simplify_pushed_constant_first(IntermediateCommand* commands, std::int32_t count) {
    if (count >= 4 && commands[1].opcode == IntermediateOpCode::load_int && commands[2].opcode == IntermediateOpCode::add_int &&
        commands[3].opcode == IntermediateOpCode::store_int && commands[3].operand.value == commands[1].operand.value &&
        fits_signed_16(commands[0].operand.value) && fits_unsigned_16(commands[1].operand.value)) {
        auto const local = commands[1].operand.value;
        auto const constant = commands[0].operand.value;
        make_increment(commands[0], local, constant);
        return remove_after_increment(commands);
    }
    return simplify_pushed_constant_pair(commands);
}

std::int32_t Assembler::optimize_third_window(IntermediateCommand* commands, std::int32_t count) {
    if (count < 3) {
        return 0;
    }
    auto const opcode = commands[0].opcode;
    if (count >= 5 && opcode == IntermediateOpCode::load_int) {
        if (commands[1].opcode == IntermediateOpCode::push_int) {
            if (auto const consumed = increment_after_pushed_constant(commands); consumed != 0) {
                return consumed;
            }
        }
        if (commands[1].opcode == IntermediateOpCode::duplicate) {
            if (auto const consumed = increment_after_duplicated_load(commands); consumed != 0) {
                return consumed;
            }
        }
        return increment_after_loaded_local(commands);
    }
    if (count >= 4 && opcode == IntermediateOpCode::load_int) {
        return increment_after_loaded_local(commands);
    }
    if (count >= 4 && opcode == IntermediateOpCode::push_int) {
        return simplify_pushed_constant_first(commands, count);
    }
    if (count == 3 && opcode == IntermediateOpCode::push_int) {
        return simplify_pushed_constant_pair(commands);
    }
    return 0;
}

std::int32_t Assembler::simplify_pop_of_single_word(IntermediateCommand* commands) {
    switch (commands[0].opcode) {
    case IntermediateOpCode::add_int:
    case IntermediateOpCode::add_float:
    case IntermediateOpCode::subtract_int:
    case IntermediateOpCode::subtract_float:
    case IntermediateOpCode::multiply_int:
    case IntermediateOpCode::multiply_float:
    case IntermediateOpCode::divide_float:
    case IntermediateOpCode::remainder_float:
    case IntermediateOpCode::shift_left_int:
    case IntermediateOpCode::shift_right_int:
    case IntermediateOpCode::unsigned_shift_right_int:
    case IntermediateOpCode::and_int:
    case IntermediateOpCode::or_int:
    case IntermediateOpCode::exclusive_or_int:
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::pop;
        return 2;
    case IntermediateOpCode::push_null:
    case IntermediateOpCode::push_int:
    case IntermediateOpCode::push_float:
    case IntermediateOpCode::push_string:
    case IntermediateOpCode::load_int:
    case IntermediateOpCode::load_float:
    case IntermediateOpCode::load_reference:
        remove_command(commands[0]);
        remove_command(commands[1]);
        return 2;
    case IntermediateOpCode::negate_int:
    case IntermediateOpCode::negate_float:
    case IntermediateOpCode::convert_int_to_float:
    case IntermediateOpCode::convert_float_to_int:
    case IntermediateOpCode::int_to_byte:
    case IntermediateOpCode::int_to_char:
    case IntermediateOpCode::int_to_short:
        remove_command(commands[0]);
        return 2;
    case IntermediateOpCode::convert_long_to_int:
    case IntermediateOpCode::convert_long_to_float:
    case IntermediateOpCode::convert_double_to_int:
    case IntermediateOpCode::convert_double_to_float:
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::pop_wide;
        remove_command(commands[1]);
        return 2;
    default:
        return 0;
    }
}

std::int32_t Assembler::simplify_pop_of_wide(IntermediateCommand* commands) {
    switch (commands[0].opcode) {
    case IntermediateOpCode::add_long:
    case IntermediateOpCode::add_double:
    case IntermediateOpCode::subtract_long:
    case IntermediateOpCode::subtract_double:
    case IntermediateOpCode::multiply_long:
    case IntermediateOpCode::multiply_double:
    case IntermediateOpCode::divide_double:
    case IntermediateOpCode::remainder_double:
    case IntermediateOpCode::shift_left_long:
    case IntermediateOpCode::shift_right_long:
    case IntermediateOpCode::unsigned_shift_right_long:
    case IntermediateOpCode::and_long:
    case IntermediateOpCode::or_long:
    case IntermediateOpCode::exclusive_or_long:
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::pop_wide;
        return 2;
    case IntermediateOpCode::push_long:
    case IntermediateOpCode::push_double:
    case IntermediateOpCode::load_long:
    case IntermediateOpCode::load_double:
        remove_command(commands[0]);
        remove_command(commands[1]);
        return 2;
    case IntermediateOpCode::negate_long:
    case IntermediateOpCode::negate_double:
    case IntermediateOpCode::convert_long_to_double:
    case IntermediateOpCode::convert_double_to_long:
        remove_command(commands[0]);
        return 2;
    case IntermediateOpCode::convert_int_to_long:
    case IntermediateOpCode::convert_int_to_double:
    case IntermediateOpCode::convert_float_to_long:
    case IntermediateOpCode::convert_float_to_double:
        remove_command(commands[0]);
        clear_label(commands[1]);
        commands[1].opcode = IntermediateOpCode::pop;
        return 2;
    default:
        return 0;
    }
}

std::int32_t Assembler::remove_duplicate_and_trailing_pop(IntermediateCommand* commands, IntermediateOpCode trailing_pop) {
    if (commands[2].opcode != trailing_pop) {
        return 0;
    }
    remove_command(commands[0]);
    remove_command(commands[2]);
    return 3;
}

bool Assembler::is_narrow_constant_push(IntermediateOpCode opcode) {
    return opcode == IntermediateOpCode::push_int || opcode == IntermediateOpCode::push_float || opcode == IntermediateOpCode::push_string;
}

std::int32_t Assembler::simplify_adjacent_pair(IntermediateCommand* commands) {
    auto const first = commands[0].opcode;
    auto const second = commands[1].opcode;
    if (first < IntermediateOpCode::return_int) {
        if ((first == IntermediateOpCode::duplicate && second == IntermediateOpCode::pop) ||
            (first == IntermediateOpCode::duplicate_wide && second == IntermediateOpCode::pop_wide)) {
            remove_command(commands[0]);
            remove_command(commands[1]);
            return 2;
        }
    } else if (is_return(first) || first == IntermediateOpCode::jump) {
        if (is_return(second) || second == IntermediateOpCode::jump) {
            remove_command(commands[1]);
            return 2;
        }
    } else if (first == IntermediateOpCode::store_float && second == IntermediateOpCode::return_float) {
        clear_label(commands[0]);
        commands[0].opcode = IntermediateOpCode::pop;
        return 2;
    }
    if (second == IntermediateOpCode::pop_wide) {
        return simplify_pop_of_wide(commands);
    }
    if (second == IntermediateOpCode::pop) {
        return simplify_pop_of_single_word(commands);
    }
    return 0;
}

std::int32_t Assembler::simplify_duplicate_store(IntermediateCommand* commands, bool& wide_duplicate_unmatched) {
    auto const first = commands[0].opcode;
    auto const second = commands[1].opcode;
    auto const wide = commands[1].operand.field.wide != 0;
    wide_duplicate_unmatched = false;
    if (first == IntermediateOpCode::duplicate) {
        switch (second) {
        case IntermediateOpCode::store_int:
        case IntermediateOpCode::store_float:
        case IntermediateOpCode::store_reference:
            return remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop);
        case IntermediateOpCode::put_static:
            if (wide) {
                return 0;
            }
            return remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop);
        default:
            return 0;
        }
    }
    switch (first) {
    case IntermediateOpCode::duplicate_below_one:
        if (second != IntermediateOpCode::put_field || wide) {
            return 0;
        }
        return remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop);
    case IntermediateOpCode::duplicate_below_two:
        if (second != IntermediateOpCode::store_int_array && second != IntermediateOpCode::store_float_array &&
            second != IntermediateOpCode::store_reference_array && second != IntermediateOpCode::store_byte_array &&
            second != IntermediateOpCode::store_char_array && second != IntermediateOpCode::store_short_array) {
            return 0;
        }
        return remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop);
    case IntermediateOpCode::duplicate_wide:
        if (second == IntermediateOpCode::store_long || second == IntermediateOpCode::store_double ||
            (second == IntermediateOpCode::put_static && wide)) {
            if (auto const consumed = remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop_wide); consumed != 0) {
                return consumed;
            }
        }
        wide_duplicate_unmatched = true;
        return 0;
    case IntermediateOpCode::duplicate_wide_below_one:
        if (second != IntermediateOpCode::put_field || !wide) {
            return 0;
        }
        return remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop_wide);
    case IntermediateOpCode::duplicate_wide_below_two:
        if (second != IntermediateOpCode::store_long_array && second != IntermediateOpCode::store_double_array) {
            return 0;
        }
        return remove_duplicate_and_trailing_pop(commands, IntermediateOpCode::pop_wide);
    default:
        break;
    }
    if (!(is_narrow_constant_push(first) || first == IntermediateOpCode::push_null) || second != IntermediateOpCode::load_reference ||
        commands[2].opcode != IntermediateOpCode::swap) {
        return 0;
    }
    assign_command(commands[2], commands[0]);
    remove_command(commands[0]);
    return 3;
}

std::int32_t Assembler::simplify_constant_rotation(IntermediateCommand* commands) {
    auto const first = commands[0].opcode;
    auto const second = commands[1].opcode;
    auto const index = static_cast<std::uint32_t>(first) - 0x100;
    if (index <= 4) {
        if (!is_narrow_constant_push(first)) {
            if (second == IntermediateOpCode::load_reference && commands[2].opcode == IntermediateOpCode::duplicate_below_two &&
                commands[3].opcode == IntermediateOpCode::pop) {
                assign_command(commands[2], commands[0]);
                remove_command(commands[0]);
                remove_command(commands[3]);
                return 4;
            }
            if (first != IntermediateOpCode::push_float) {
                return 0;
            }
        }
    } else if (first != IntermediateOpCode::push_null) {
        return 0;
    }
    if (second != IntermediateOpCode::duplicate_below_one || commands[2].opcode != IntermediateOpCode::put_field ||
        commands[3].opcode != IntermediateOpCode::put_field) {
        return 0;
    }
    auto const saved = IntermediateCommand(commands[0]);
    assign_command(commands[1], commands[2]);
    assign_command(commands[2], saved);
    return 4;
}

std::int32_t Assembler::simplify_duplicate_around_store(IntermediateCommand* commands) {
    if (commands[0].opcode != IntermediateOpCode::duplicate) {
        return 0;
    }
    auto const second = commands[1].opcode;
    auto const second_is_constant_or_local = second == IntermediateOpCode::push_int || second == IntermediateOpCode::load_int;
    auto const swapped_field_store = second == IntermediateOpCode::load_reference && commands[2].opcode == IntermediateOpCode::swap &&
                                     commands[3].opcode == IntermediateOpCode::put_field && commands[4].opcode == IntermediateOpCode::pop;
    if (!swapped_field_store) {
        if (!second_is_constant_or_local && operation_index(second) > 4) {
            return 0;
        }
        if (operation_index(commands[2].opcode) > 4 || commands[3].opcode != IntermediateOpCode::store_int ||
            commands[4].opcode != IntermediateOpCode::pop) {
            return 0;
        }
    }
    remove_command(commands[0]);
    remove_command(commands[4]);
    return 5;
}

std::int32_t Assembler::simplify_field_update(IntermediateCommand* commands) {
    if (commands[0].opcode != IntermediateOpCode::load_reference || commands[1].opcode != IntermediateOpCode::get_field ||
        commands[2].opcode != IntermediateOpCode::duplicate || commands[3].opcode != IntermediateOpCode::load_reference ||
        commands[0].operand.value != commands[3].operand.value || commands[4].opcode != IntermediateOpCode::swap ||
        commands[5].opcode != IntermediateOpCode::push_int ||
        (commands[6].opcode != IntermediateOpCode::add_int && commands[6].opcode != IntermediateOpCode::subtract_int) ||
        commands[7].opcode != IntermediateOpCode::put_field ||
        commands[1].operand.field.constant_pool_index != commands[7].operand.field.constant_pool_index ||
        commands[8].opcode != IntermediateOpCode::pop) {
        return 0;
    }
    auto const saved = IntermediateCommand(commands[2]);
    assign_command(commands[2], commands[1]);
    assign_command(commands[1], saved);
    assign_command(commands[3], commands[5]);
    assign_command(commands[4], commands[6]);
    assign_command(commands[5], commands[7]);
    remove_command(commands[6]);
    remove_command(commands[7]);
    remove_command(commands[8]);
    return 9;
}

std::int32_t Assembler::optimize_fourth_window(IntermediateCommand* commands, std::int32_t count) {
    if (count < 2) {
        return 0;
    }
    if (auto const consumed = simplify_adjacent_pair(commands); consumed != 0) {
        return consumed;
    }
    if (count < 3) {
        return 0;
    }
    auto wide_duplicate_unmatched = false;
    if (auto const consumed = simplify_duplicate_store(commands, wide_duplicate_unmatched); consumed != 0) {
        return consumed;
    }
    if (count < 4) {
        return 0;
    }
    if (auto const consumed = simplify_constant_rotation(commands); consumed != 0) {
        return consumed;
    }
    if (count < 5) {
        return 0;
    }
    if (auto const consumed = simplify_duplicate_around_store(commands); consumed != 0) {
        return consumed;
    }
    if (count < 6) {
        return 0;
    }
    if (wide_duplicate_unmatched && commands[1].opcode == IntermediateOpCode::load_reference &&
        commands[2].opcode == IntermediateOpCode::duplicate_below_two && commands[3].opcode == IntermediateOpCode::pop &&
        commands[4].opcode == IntermediateOpCode::put_field && commands[5].opcode == IntermediateOpCode::pop_wide) {
        remove_command(commands[0]);
        remove_command(commands[5]);
        return 6;
    }
    if (count < 9) {
        return 0;
    }
    return simplify_field_update(commands);
}

bool Assembler::run_peephole_passes(std::int32_t first_pass, std::int32_t pass) {
    auto changed_any = false;
    std::uint64_t rounds = 0;
    auto const round_limit = 2 * static_cast<std::uint64_t>(intermediate_commands.size()) + 10;
    std::int32_t start = -1;
    while (true) {
        auto const size = intermediate_commands.size();
        auto previous = start >= 0 ? start : -1;
        auto index = previous + 1;
        if (size <= static_cast<std::uint32_t>(index)) {
            if (intermediate_commands.empty() || pass <= first_pass) {
                return changed_any;
            }
            index = 0;
            rounds = 0;
            --pass;
            previous = -1;
        }
        start = index;
        auto const window = static_cast<std::uint32_t>(pass - 1);
        if (window <= 3) {
            auto* commands = intermediate_commands.data() + static_cast<std::uint32_t>(index);
            auto const remaining = static_cast<std::int32_t>(static_cast<std::uint32_t>(size) - static_cast<std::uint32_t>(index));
            std::int32_t consumed = 0;
            if (window == 0) {
                consumed = replace_reloads_with_duplicates(commands, remaining);
            } else if (window == 1) {
                consumed = optimize_second_window(commands, remaining);
            } else if (window == 2) {
                consumed = optimize_third_window(commands, remaining);
            } else {
                consumed = optimize_fourth_window(commands, remaining);
            }
            if (consumed >= 1) {
                ASSERT(intermediate_commands.size() == size);
                auto const window_end = static_cast<std::uint32_t>(consumed) + static_cast<std::uint32_t>(index);
                auto const last = size > window_end ? static_cast<std::int32_t>(window_end) : static_cast<std::int32_t>(size) - 1;
                for (std::int64_t position = last; position > previous; --position) {
                    if (intermediate_commands[static_cast<std::size_t>(position)].opcode == IntermediateOpCode::removed) {
                        intermediate_commands.erase(intermediate_commands.begin() + position);
                    }
                }
                ++rounds;
                start = previous - 5;
                changed_any = true;
            }
        }
        if (rounds > round_limit) {
            return changed_any;
        }
    }
}

void Assembler::emit_with_comment(IntermediateCommand& source, Opcode opcode, FinalFields const& fields, SourceLocation const& location) {
    auto& command = append_final_command();
    command.fill_fields(opcode, fields, location);
    command.comment = std::move(source.comment);
}

void Assembler::emit_plain(Opcode opcode, FinalFields const& fields, SourceLocation const& location) {
    append_final_command().fill_fields(opcode, fields, location);
}

void Assembler::emit_intrinsic(std::int32_t intrinsic, std::int32_t argument, SourceLocation const& location) {
    emit_plain(Opcode::native_internal, {.operand = intrinsic, .constant_type = argument}, location);
}

void Assembler::emit_local_variable(IntermediateCommand& command, Opcode short_form_base, Opcode general_form, SourceLocation const& location) {
    auto const variable = static_cast<std::uint32_t>(command.operand.value);
    if (variable <= 3) {
        emit_with_comment(command, static_cast<Opcode>(static_cast<std::uint32_t>(short_form_base) + variable), {}, location);
        return;
    }
    if (variable >= 0x100) {
        std::string comment_copy(command.comment);
        add_final_command(Opcode::wide, location, comment_copy);
    }
    emit_with_comment(command, general_form, {.operand = command.operand.value}, location);
}

void Assembler::emit_increment_local(IntermediateCommand& command, SourceLocation const& location) {
    auto const variable = static_cast<std::int32_t>(command.operand.increment.local);
    auto const delta = static_cast<std::int32_t>(command.operand.increment.delta);
    if (variable > 0xff || delta < -0x80 || delta > 0x7f) {
        emit_plain(Opcode::wide, {}, location);
    }
    emit_with_comment(command, Opcode::iinc, {.operand = variable, .constant_type = delta}, location);
}

void Assembler::emit_branch(IntermediateCommand& command, SourceLocation const& location, Opcode near_opcode, Opcode far_opcode) {
    auto const* const first = intermediate_commands.data();
    auto const count = intermediate_commands.size();
    if (is_target_with_16_bit_reachable(command.label, &command, first, count)) {
        emit_with_comment(command, near_opcode, {.operand = command.label}, location);
        return;
    }
    auto const skipped_label = ++label_count;
    emit_with_comment(command, far_opcode, {.operand = skipped_label}, location);
    emit_plain(Opcode::goto_w, {.operand = command.label}, location);
    emit_plain(Opcode::label, {.operand = skipped_label}, location);
}

void Assembler::emit_jump(IntermediateCommand& command, SourceLocation const& location) {
    auto const* const first = intermediate_commands.data();
    auto const count = intermediate_commands.size();
    auto const reachable = is_target_with_16_bit_reachable(command.label, &command, first, count);
    auto const opcode = reachable ? Opcode::go_to : Opcode::goto_w;
    emit_with_comment(command, opcode, {.operand = command.label}, location);
}

void Assembler::emit_field(IntermediateCommand& command, SourceLocation const& location, Opcode opcode) {
    auto const& field = command.operand.field;
    auto const words = field.wide != 0 ? 2 : 1;
    emit_with_comment(command, opcode,
                      {.operand = field.constant_pool_index, .constant_type = words, .second_operand = static_cast<std::int8_t>(field.type)},
                      location);
}

void Assembler::emit_invoke(IntermediateCommand& command, SourceLocation const& location, Opcode opcode) {
    auto const& method = command.operand.method;
    emit_with_comment(command, opcode,
                      {.operand = method.constant_pool_index, .constant_type = method.argument_words, .second_operand = method.return_words},
                      location);
}

void Assembler::emit_operand_only(IntermediateCommand& command, SourceLocation const& location, Opcode opcode, std::int32_t operand) {
    emit_with_comment(command, opcode, {.operand = operand}, location);
}

void Assembler::emit_label_command(IntermediateCommand& command, SourceLocation const& location, Opcode opcode) {
    emit_with_comment(command, opcode, {.operand = command.label}, location);
}

void Assembler::add_final_command(Opcode opcode, SourceLocation const& location, std::string& comment) {
    auto& command = append_final_command();
    command.opcode = opcode;
    command.line = location.line;
    command.operand = 0;
    command.constant_type = 0;
    command.second_operand = 0;
    command.third_operand = 0;
    command.comment = std::move(comment);
}

bool Assembler::generate_final_commands() {
    final_commands.clear();
    final_commands.reserve(intermediate_commands.size());
    auto succeeded = true;
    for (auto& command : intermediate_commands) {
        auto const location = SourceLocation{.line = command.line, .column = 0};
        auto const opcode = static_cast<std::int32_t>(command.opcode);
        if (opcode <= 0xff) {
            emit_with_comment(command, static_cast<Opcode>(opcode), {}, location);
            continue;
        }
        if (command.opcode > IntermediateOpCode::label) {
            add_error("unknown intermediate opcode", SourceLocation{});
            succeeded = false;
            continue;
        }
        switch (command.opcode) {
        case IntermediateOpCode::push_int:
            add_final_push_int(command.operand.value, location);
            break;
        case IntermediateOpCode::push_long:
            add_final_push_long(command.operand.long_value, location);
            break;
        case IntermediateOpCode::push_float:
            add_final_push_float(command.operand.float_value, location);
            break;
        case IntermediateOpCode::push_double:
            add_final_push_double(command.operand.double_value, location);
            break;
        case IntermediateOpCode::push_string:
            add_final_load_string_constant(command.operand.constant_pool_index, location, command.comment);
            break;
        case IntermediateOpCode::load_int:
            emit_local_variable(command, Opcode::iload_0, Opcode::iload, location);
            break;
        case IntermediateOpCode::load_long:
            emit_local_variable(command, Opcode::lload_0, Opcode::lload, location);
            break;
        case IntermediateOpCode::load_float:
            emit_local_variable(command, Opcode::fload_0, Opcode::fload, location);
            break;
        case IntermediateOpCode::load_double:
            emit_local_variable(command, Opcode::dload_0, Opcode::dload, location);
            break;
        case IntermediateOpCode::load_reference:
            emit_local_variable(command, Opcode::aload_0, Opcode::aload, location);
            break;
        case IntermediateOpCode::store_int:
            emit_local_variable(command, Opcode::istore_0, Opcode::istore, location);
            break;
        case IntermediateOpCode::store_long:
            emit_local_variable(command, Opcode::lstore_0, Opcode::lstore, location);
            break;
        case IntermediateOpCode::store_float:
            emit_local_variable(command, Opcode::fstore_0, Opcode::fstore, location);
            break;
        case IntermediateOpCode::store_double:
            emit_local_variable(command, Opcode::dstore_0, Opcode::dstore, location);
            break;
        case IntermediateOpCode::store_reference:
            emit_local_variable(command, Opcode::astore_0, Opcode::astore, location);
            break;
        case IntermediateOpCode::increment_local:
            emit_increment_local(command, location);
            break;
        case IntermediateOpCode::if_zero:
            emit_branch(command, location, Opcode::ifeq, Opcode::ifne);
            break;
        case IntermediateOpCode::if_not_zero:
            emit_branch(command, location, Opcode::ifne, Opcode::ifeq);
            break;
        case IntermediateOpCode::if_less_than_zero:
            emit_branch(command, location, Opcode::iflt, Opcode::ifge);
            break;
        case IntermediateOpCode::if_greater_equal_zero:
            emit_branch(command, location, Opcode::ifge, Opcode::iflt);
            break;
        case IntermediateOpCode::if_greater_than_zero:
            emit_branch(command, location, Opcode::ifgt, Opcode::ifle);
            break;
        case IntermediateOpCode::if_less_equal_zero:
            emit_branch(command, location, Opcode::ifle, Opcode::ifgt);
            break;
        case IntermediateOpCode::if_int_equal:
            emit_branch(command, location, Opcode::if_icmpeq, Opcode::if_icmpne);
            break;
        case IntermediateOpCode::if_int_not_equal:
            emit_branch(command, location, Opcode::if_icmpne, Opcode::if_icmpeq);
            break;
        case IntermediateOpCode::if_int_less:
            emit_branch(command, location, Opcode::if_icmplt, Opcode::if_icmpge);
            break;
        case IntermediateOpCode::if_int_greater_equal:
            emit_branch(command, location, Opcode::if_icmpge, Opcode::if_icmplt);
            break;
        case IntermediateOpCode::if_int_greater:
            emit_branch(command, location, Opcode::if_icmpgt, Opcode::if_icmple);
            break;
        case IntermediateOpCode::if_int_less_equal:
            emit_branch(command, location, Opcode::if_icmple, Opcode::if_icmpgt);
            break;
        case IntermediateOpCode::if_reference_equal:
            emit_branch(command, location, Opcode::if_acmpeq, Opcode::if_acmpne);
            break;
        case IntermediateOpCode::if_reference_not_equal:
            emit_branch(command, location, Opcode::if_acmpne, Opcode::if_acmpeq);
            break;
        case IntermediateOpCode::jump:
            emit_jump(command, location);
            break;
        case IntermediateOpCode::get_static:
            emit_field(command, location, Opcode::getstatic);
            break;
        case IntermediateOpCode::put_static:
            emit_field(command, location, Opcode::putstatic);
            break;
        case IntermediateOpCode::get_field:
            emit_field(command, location, Opcode::getfield);
            break;
        case IntermediateOpCode::put_field:
            emit_field(command, location, Opcode::putfield);
            break;
        case IntermediateOpCode::invoke_virtual:
            ASSERT(command.operand.method.argument_words > 0);
            emit_invoke(command, location, Opcode::invokevirtual);
            break;
        case IntermediateOpCode::invoke_special:
            ASSERT(command.operand.method.argument_words > 0);
            emit_invoke(command, location, Opcode::invokespecial);
            break;
        case IntermediateOpCode::invoke_static:
            ASSERT(command.operand.method.argument_words >= 0);
            emit_invoke(command, location, Opcode::invokestatic);
            break;
        case IntermediateOpCode::invoke_interface:
            ASSERT(command.operand.method.argument_words > 0);
            emit_invoke(command, location, Opcode::invokeinterface);
            break;
        case IntermediateOpCode::new_object:
            emit_operand_only(command, location, Opcode::new_object, command.operand.constant_pool_index);
            break;
        case IntermediateOpCode::new_array:
            emit_operand_only(command, location, Opcode::newarray, command.operand.byte);
            break;
        case IntermediateOpCode::new_reference_array:
            emit_operand_only(command, location, Opcode::anewarray, command.operand.constant_pool_index);
            break;
        case IntermediateOpCode::check_cast:
            emit_operand_only(command, location, Opcode::checkcast, command.operand.constant_pool_index);
            break;
        case IntermediateOpCode::instanceof:
            emit_operand_only(command, location, Opcode::instanceof, command.operand.constant_pool_index);
            break;
        case IntermediateOpCode::multi_new_array:
            emit_with_comment(command, Opcode::multianewarray,
                              {.operand = command.operand.class_dimensions.constant_pool_index,
                               .constant_type = command.operand.class_dimensions.dimensions},
                              location);
            break;
        case IntermediateOpCode::if_null:
            emit_branch(command, location, Opcode::ifnull, Opcode::ifnonnull);
            break;
        case IntermediateOpCode::if_not_null:
            emit_branch(command, location, Opcode::ifnonnull, Opcode::ifnull);
            break;
        case IntermediateOpCode::lookup_switch:
            emit_with_comment(command, Opcode::lookupswitch_header,
                              {.operand = command.label, .constant_type = command.operand.value}, location);
            break;
        case IntermediateOpCode::lookup_switch_entry:
            emit_with_comment(command, Opcode::lookupswitch_entry,
                              {.operand = command.label, .constant_type = command.operand.value}, location);
            break;
        case IntermediateOpCode::table_switch:
            emit_with_comment(command, Opcode::tableswitch_header,
                              {.operand = command.label,
                               .constant_type = command.operand.range.low,
                               .second_operand = command.operand.range.high},
                              location);
            break;
        case IntermediateOpCode::table_switch_entry:
            emit_label_command(command, location, Opcode::tableswitch_entry);
            break;
        case IntermediateOpCode::label:
            emit_label_command(command, location, Opcode::label);
            break;
        case IntermediateOpCode::intrinsic_push_reference:
            emit_intrinsic(2, command.operand.value, location);
            break;
        case IntermediateOpCode::intrinsic_yield:
        case IntermediateOpCode::intrinsic_yield_second_form:
        case IntermediateOpCode::intrinsic_yield_third_form:
            emit_intrinsic(0, 0, location);
            break;
        default:
            emit_intrinsic(opcode - 0x134, 0, location);
            break;
        }
    }
    return succeeded;
}

namespace {
enum class OffsetClass {
    unknown,
    one_byte,
    two_bytes,
    three_bytes,
    local_access,
    increment,
    wide_prefix,
    multi_new_array,
    goto_far,
    native_internal,
    label,
    comment,
    lookup_switch,
    table_switch,
};

constexpr std::array<OffsetClass, static_cast<std::size_t>(Opcode::tableswitch_header) + 1> OFFSET_CLASSES = [] {
    std::array<OffsetClass, static_cast<std::size_t>(Opcode::tableswitch_header) + 1> classes{};
    auto const fill = [&classes](Opcode first, Opcode last, OffsetClass offset_class) {
        for (auto opcode = static_cast<std::size_t>(first); opcode <= static_cast<std::size_t>(last); ++opcode) {
            classes[opcode] = offset_class;
        }
    };
    fill(Opcode::nop, Opcode::dconst_1, OffsetClass::one_byte);
    fill(Opcode::iload_0, Opcode::saload, OffsetClass::one_byte);
    fill(Opcode::istore_0, Opcode::lxor, OffsetClass::one_byte);
    fill(Opcode::i2l, Opcode::dcmpg, OffsetClass::one_byte);
    fill(Opcode::ireturn, Opcode::return_void, OffsetClass::one_byte);
    fill(Opcode::arraylength, Opcode::arraylength, OffsetClass::one_byte);
    fill(Opcode::sipush, Opcode::sipush, OffsetClass::three_bytes);
    fill(Opcode::ldc_w, Opcode::ldc2_w, OffsetClass::three_bytes);
    fill(Opcode::ifeq, Opcode::go_to, OffsetClass::three_bytes);
    fill(Opcode::getstatic, Opcode::invokeinterface, OffsetClass::three_bytes);
    fill(Opcode::new_object, Opcode::new_object, OffsetClass::three_bytes);
    fill(Opcode::anewarray, Opcode::anewarray, OffsetClass::three_bytes);
    fill(Opcode::checkcast, Opcode::instanceof, OffsetClass::three_bytes);
    fill(Opcode::ifnull, Opcode::ifnonnull, OffsetClass::three_bytes);
    fill(Opcode::ldc_int, Opcode::ldc_float, OffsetClass::three_bytes);
    fill(Opcode::ldc_w_int, Opcode::ldc_w_float, OffsetClass::three_bytes);
    fill(Opcode::ldc2_w_double, Opcode::ldc2_w_double, OffsetClass::three_bytes);
    fill(Opcode::iload, Opcode::aload, OffsetClass::local_access);
    fill(Opcode::istore, Opcode::astore, OffsetClass::local_access);
    fill(Opcode::bipush, Opcode::bipush, OffsetClass::two_bytes);
    fill(Opcode::ldc, Opcode::ldc, OffsetClass::two_bytes);
    fill(Opcode::newarray, Opcode::newarray, OffsetClass::two_bytes);
    fill(Opcode::iinc, Opcode::iinc, OffsetClass::increment);
    fill(Opcode::wide, Opcode::wide, OffsetClass::wide_prefix);
    fill(Opcode::multianewarray, Opcode::multianewarray, OffsetClass::multi_new_array);
    fill(Opcode::goto_w, Opcode::goto_w, OffsetClass::goto_far);
    fill(Opcode::native_internal, Opcode::native_internal, OffsetClass::native_internal);
    fill(Opcode::label, Opcode::label, OffsetClass::label);
    fill(Opcode::comment, Opcode::comment, OffsetClass::comment);
    fill(Opcode::lookupswitch_header, Opcode::lookupswitch_header, OffsetClass::lookup_switch);
    fill(Opcode::tableswitch_header, Opcode::tableswitch_header, OffsetClass::table_switch);
    return classes;
}();
}

std::int32_t Assembler::aligned_switch_start(std::int32_t offset) {
    auto const remainder = (offset + 1) % 4;
    if (remainder != 0) {
        return offset - remainder + 5;
    }
    return offset + 1;
}

std::int32_t Assembler::analyze_operand_stack(bool remove_unreached_tail, bool* has_unreached_tail, std::int32_t* max_local_words) {
    *has_unreached_tail = false;
    *max_local_words = 0;
    OperandStackAnalysis analysis;
    analysis.class_file = class_file;
    analysis.commands = &final_commands;
    analysis.command_count = 0;
    analysis.cursor = 0;
    analysis.max_stack_words = 0;
    analysis.max_local_words = 0;
    auto failed = false;
    catching_runtime_exception([&] { analysis.run(); },
                               [&](VMRuntimeException& exception) {
                                   auto const* text = exception.what();
                                   messages.emplace_back(AssemblerMessageType::text, text, SourceLocation{});
                                   failed = true;
                               });
    if (failed) {
        return -1;
    }
    auto const max_stack_words = analysis.max_stack_words;
    if (max_stack_words == -1) {
        return -1;
    }
    for (auto position = final_commands.size(); position != 0; --position) {
        if (!final_commands[position - 1].is_reachable()) {
            *has_unreached_tail = true;
            break;
        }
    }
    *max_local_words = analysis.compute_max_local_words(*has_unreached_tail, remove_unreached_tail);
    if (!*has_unreached_tail || !remove_unreached_tail) {
        return max_stack_words;
    }
    for (auto position = final_commands.size(); position != 0; --position) {
        if (!final_commands[position - 1].is_reachable()) {
            final_commands.erase(final_commands.begin() + static_cast<std::ptrdiff_t>(position - 1));
        }
    }
    return max_stack_words;
}

void Assembler::report_method_too_large() {
    std::string name;
    auto type = AssemblerMessageType::method_too_large;
    if (method != nullptr) {
        name = method->name;
        if (name == "<clinit>") {
            name.assign("static initializer method");
            type = AssemblerMessageType::code_too_large;
        }
    }
    SourceLocation const location;
    add_message(type, name.empty() ? nullptr : name.c_str(), location);
}

bool Assembler::assign_code_offsets(std::int32_t* code_size, std::vector<std::int32_t>& label_offsets) {
    if (final_commands.empty()) {
        *code_size = 0;
        return true;
    }
    auto const command_count = final_commands.size();
    std::int32_t offset = 0;
    auto wide = false;
    auto proceed = true;
    auto const finish = [&](bool result) {
        if (offset >= UINT16_MAX) {
            report_method_too_large();
            result = false;
        }
        *code_size = offset;
        return result;
    };
    std::size_t index = 0;
    while (true) {
        auto* command = &final_commands[index];
        command->third_operand = offset;
        proceed = true;
        SourceLocation const location{.line = command->line, .column = 0};
        auto const reject_wide = [&] {
            if (wide) {
                add_error("illegal wide", location);
            }
        };
        auto const opcode_class = command->opcode > Opcode::tableswitch_header ? OffsetClass::unknown : OFFSET_CLASSES[static_cast<std::size_t>(command->opcode)];
        switch (opcode_class) {
        case OffsetClass::unknown:
            add_error("unknown opcode", location);
            if (wide) {
                add_error("illegal wide", SourceLocation{});
            }
            return finish(false);
        case OffsetClass::one_byte:
            reject_wide();
            proceed = !wide;
            offset += 1;
            wide = false;
            break;
        case OffsetClass::three_bytes:
            reject_wide();
            proceed = !wide;
            offset += 3;
            wide = false;
            break;
        case OffsetClass::two_bytes:
            reject_wide();
            proceed = !wide;
            offset += 2;
            wide = false;
            break;
        case OffsetClass::multi_new_array:
            reject_wide();
            proceed = !wide;
            offset += 4;
            wide = false;
            break;
        case OffsetClass::goto_far:
            reject_wide();
            proceed = !wide;
            offset += 5;
            wide = false;
            break;
        case OffsetClass::local_access:
            offset += wide ? 3 : 2;
            wide = false;
            break;
        case OffsetClass::increment:
            offset += wide ? 5 : 3;
            wide = false;
            break;
        case OffsetClass::wide_prefix:
            reject_wide();
            wide = !wide;
            offset += 1;
            proceed = wide;
            break;
        case OffsetClass::native_internal: {
            auto const internal_code = static_cast<std::uint32_t>(command->operand & 0xff);
            if (internal_code - 3 >= 0x1c && internal_code >= 2) {
                if (internal_code != 2) {
                    add_error("unknown internal opcode", location);
                    return true;
                }
                offset += 6;
                break;
            }
            offset += 2;
            break;
        }
        case OffsetClass::label: {
            reject_wide();
            auto const label = static_cast<std::uint32_t>(command->operand);
            if (label == 0 || static_cast<std::uint32_t>(label_count) < label || static_cast<std::int32_t>(label) < 0 ||
                label >= label_offsets.size()) {
                add_error("illegal label", location);
                return finish(false);
            }
            if (label_offsets[label] != -1) {
                add_error("multiple label definition", location);
                return finish(false);
            }
            label_offsets[label] = offset;
            proceed = !wide;
            wide = false;
            break;
        }
        case OffsetClass::comment:
            break;
        case OffsetClass::lookup_switch: {
            reject_wide();
            auto const pair_count = static_cast<std::uint32_t>(command->constant_type);
            offset = aligned_switch_start(offset) + static_cast<std::int32_t>(pair_count * 8) + 8;
            auto const switch_index = index;
            index += pair_count;
            if (index > command_count) {
                add_error("illegal lookupswitch (npairs does not match actual pairs)", location);
                return finish(false);
            }
            if (wide) {
                proceed = false;
                wide = false;
                break;
            }
            if (pair_count == 0) {
                wide = false;
                break;
            }
            auto* const entries = &final_commands[switch_index] + 1;
            if (static_cast<std::int32_t>(pair_count) < 1) {
                auto const signed_count = static_cast<std::int64_t>(static_cast<std::int32_t>(pair_count));
                std::sort(entries, entries + signed_count, final_command_key_less);
                wide = false;
                break;
            }
            auto previous_had_more = true;
            std::size_t checked = 0;
            std::size_t window = 1;
            auto declined = false;
            while (true) {
                auto const& entry = entries[checked];
                auto has_more = false;
                auto valid = entry.opcode == Opcode::lookupswitch_entry;
                if (valid) {
                    ++checked;
                    has_more = checked < pair_count;
                    if (has_more) {
                        auto const key = entry.constant_type;
                        for (auto position = window; position != pair_count; ++position) {
                            if (entries[position].constant_type == key) {
                                valid = false;
                                break;
                            }
                        }
                    }
                }
                if (!valid) {
                    if (previous_had_more) {
                        add_error("illegal lookupswitch", location);
                        return finish(false);
                    }
                    declined = true;
                    break;
                }
                ++window;
                previous_had_more = has_more;
                if (checked == pair_count) {
                    break;
                }
            }
            if (!declined) {
                std::sort(entries, entries + pair_count, final_command_key_less);
            }
            wide = false;
            break;
        }
        case OffsetClass::table_switch: {
            reject_wide();
            offset = aligned_switch_start(offset) + 12;
            auto const low = static_cast<std::uint32_t>(command->constant_type);
            auto const high = static_cast<std::uint32_t>(command->second_operand);
            auto const span = high - low;
            if (static_cast<std::int32_t>(span) < 0) {
                add_error("illegal tableswitch: low > high", location);
                return finish(false);
            }
            auto const entry_count = span + 1;
            offset += static_cast<std::int32_t>(entry_count * 4);
            auto const switch_index = index;
            index += entry_count;
            if (index > command_count) {
                add_error("illegal tableswitch: (high-low+1) does not match actual entries", location);
                return finish(false);
            }
            if (wide) {
                return finish(false);
            }
            auto const* const entries = &final_commands[switch_index] + 1;
            if (entries[0].opcode != Opcode::tableswitch_entry) {
                add_error("illegal tableswitch", location);
                return finish(false);
            }
            std::size_t checked = 1;
            while (checked != entry_count && entries[checked].opcode == Opcode::tableswitch_entry) {
                ++checked;
            }
            if (checked < entry_count) {
                add_error("illegal tableswitch", location);
                return finish(false);
            }
            wide = false;
            break;
        }
        }
        ++index;
        if (index >= command_count || !proceed) {
            break;
        }
    }
    if (wide) {
        add_error("illegal wide", SourceLocation{});
        return finish(false);
    }
    return finish(proceed);
}

namespace {
constexpr std::size_t CLEARED_OPCODE_COUNT_BYTES = 0x400;

constexpr std::int32_t DEFAULT_TARGET_VERSION = 2;

constexpr std::uint32_t native_modifier = 0x100;

constexpr std::uint32_t static_modifier = 0x8;

char const* const object_instance_field_error = "nlvm.lang.Object must not have any instance fields";
}

bool Assembler::begin_class() {
    std::memset(opcode_counts.data(), 0, CLEARED_OPCODE_COUNT_BYTES);
    method.reset();
    label_count = 0;
    method_description.clear();
    changed = false;
    class_file->instance_words = target_version == 0 ? DEFAULT_TARGET_VERSION : target_version;
    return true;
}

void Assembler::end_class() {
    if (class_file == nullptr) {
        return;
    }
    class_file->shrink_to_fit();
}

bool Assembler::add_field(std::string const& field_name, std::string const& field_descriptor, std::int32_t modifiers,
                          MethodExtras const* extras) {
    class_file->fields.emplace_back(field_name, field_descriptor, modifiers, extras);
    auto& field = class_file->fields.back();
    if ((field.modifiers & static_modifier) != 0) {
        return true;
    }
    if (target_version == 0) {
        SourceLocation const no_location{};
        add_error(object_instance_field_error, no_location);
        return false;
    }
    auto const words = class_file->instance_words;
    if (!field.is_wide) {
        field.offset = words;
        class_file->instance_words = words + 1;
        return true;
    }
    auto const aligned = words + (words & 1);
    field.offset = aligned;
    class_file->instance_words = aligned + 2;
    return true;
}

bool Assembler::begin_method(std::string const& method_name, std::string const& method_descriptor, std::int32_t modifiers,
                             std::vector<std::string> const* parameter_names, MethodExtras const* extras) {
    label_count = 0;
    changed = false;
    method = std::make_unique<MethodInfo>(class_file, method_name, method_descriptor, static_cast<std::uint32_t>(modifiers), parameter_names, extras);
    has_this = (static_cast<std::uint32_t>(modifiers) & static_modifier) == 0;
    intermediate_commands.clear();
    final_commands.clear();
    if (!debug) {
        return true;
    }
    SourceLocation const no_location{};
    append_command(IntermediateOpCode::comment, "// ", no_location);
    append_command(IntermediateOpCode::comment, class_file->name.c_str(), no_location);
    append_command(IntermediateOpCode::comment, ".", no_location);
    append_command(IntermediateOpCode::comment, method->name.c_str(), no_location);
    append_command(IntermediateOpCode::comment, method->descriptor.c_str(), no_location);
    append_command(IntermediateOpCode::comment, "\n", no_location);
    return true;
}

bool Assembler::add_native_method(std::string const& name, std::string const& descriptor, std::int32_t modifiers,
                                  std::vector<std::string> const* parameter_names, MethodExtras const* extras) {
    auto info = std::make_unique<MethodInfo>(class_file, name, descriptor, static_cast<std::uint32_t>(modifiers) | native_modifier, parameter_names, extras);
    info->set_max_local_words(info->parameter_words);
    class_file->add_method(std::move(info));
    return true;
}

bool Assembler::add_abstract_method(std::string const& name, std::string const& descriptor, std::int32_t modifiers,
                                    std::vector<std::string> const* parameter_names, MethodExtras const* extras) {
    auto info = std::make_unique<MethodInfo>(class_file, name, descriptor, static_cast<std::uint32_t>(modifiers), parameter_names, extras);
    info->set_max_local_words(info->parameter_words);
    class_file->add_method(std::move(info));
    return true;
}

void Assembler::add_comment_text(std::string const* text) {
    if (!debug) {
        return;
    }
    append_command(IntermediateOpCode::comment, text->c_str(), SourceLocation{});
}

std::int32_t Assembler::next_label() {
    return ++label_count;
}

void Assembler::generate_increment_step(ExpressionView const* operand, IncrementOperation operation, SourceLocation const& location) {
    auto const type = operand->single_character_type();
    auto const decrement = operation != IncrementOperation::increment;
    if (type == 'F') {
        add_push_float(1.0f, location);
        append_command(decrement ? IntermediateOpCode::subtract_float : IntermediateOpCode::add_float, nullptr, location);
        return;
    }
    if (type == 'D') {
        add_push_double(1.0, location);
        append_command(decrement ? IntermediateOpCode::subtract_double : IntermediateOpCode::add_double, nullptr, location);
        return;
    }
    if (type == 'J') {
        add_push_long(1, location);
        append_command(decrement ? IntermediateOpCode::subtract_long : IntermediateOpCode::add_long, nullptr, location);
        return;
    }
    add_push_int(1, location);
    append_command(decrement ? IntermediateOpCode::subtract_int : IntermediateOpCode::add_int, nullptr, location);
    if (type == 'S') {
        append_command(IntermediateOpCode::int_to_short, nullptr, location);
    } else if (type == 'B') {
        append_command(IntermediateOpCode::int_to_byte, nullptr, location);
    } else if (type == 'C') {
        append_command(IntermediateOpCode::int_to_char, nullptr, location);
    }
}

ComparisonLabels Assembler::allocate_comparison_labels() {
    auto const first_label = label_count;
    label_count = first_label + 2;
    return {.true_label = first_label + 1, .end_label = first_label + 2};
}

void Assembler::emit_comparison_value(SourceLocation const& location, ComparisonLabels const& labels, IntermediateOpCode jump) {
    add_jump_command(labels.true_label, jump, nullptr, location);
    add_push_int(0, location);
    add_jump_command(labels.end_label, IntermediateOpCode::jump, nullptr, location);
    add_jump_command(labels.true_label, IntermediateOpCode::label, nullptr, location);
    add_push_int(1, location);
    add_jump_command(labels.end_label, IntermediateOpCode::label, nullptr, location);
}

void Assembler::emit_comparison_jumps(SourceLocation const& location, std::int32_t const* false_label, std::int32_t const* true_label,
                                      ComparisonJump const& plan) {
    if (*true_label != 0) {
        if (plan.compare) {
            add_command(*plan.compare, nullptr, location);
        }
        add_jump_command(*true_label, plan.true_jump, nullptr, location);
        if (*false_label != 0) {
            add_jump_command(*false_label, IntermediateOpCode::jump, nullptr, location);
        }
        return;
    }
    if (*false_label != 0) {
        if (plan.compare) {
            add_command(*plan.compare, nullptr, location);
        }
        add_jump_command(*false_label, plan.false_jump, nullptr, location);
        return;
    }
    for (std::int32_t index = 0; index < plan.pop_count; ++index) {
        add_command(plan.pop, nullptr, location);
    }
}

std::uint16_t Assembler::builder_class_index(SourceLocation const& location) {
    std::string const builder_class = "nlvm/lang/StringBuilder";
    return class_constant_index(location, builder_class);
}

std::uint16_t Assembler::builder_constructor_index(SourceLocation const& location, char const* descriptor) {
    std::string const builder_class = "nlvm/lang/StringBuilder";
    std::string const constructor_name = "<init>";
    std::string const constructor_descriptor = descriptor;
    return special_method_constant_index(location, builder_class, constructor_name, constructor_descriptor);
}

std::uint16_t Assembler::object_to_string_index(SourceLocation const& location) {
    std::string const object_class = "nlvm/lang/Object";
    std::string const to_string_name = "toString";
    std::string const to_string_descriptor = "()Lnlvm/lang/String;";
    return virtual_method_constant_index(location, object_class, to_string_name, to_string_descriptor);
}

std::uint16_t Assembler::builder_append_index(SourceLocation const& location, char const* descriptor) {
    std::string const builder_class = "nlvm/lang/StringBuilder";
    std::string const append_name = "append";
    std::string const append_descriptor = descriptor;
    return virtual_method_constant_index(location, builder_class, append_name, append_descriptor);
}

namespace {
char const* const strange_code_format = "\nHas strange code %s.%s...\n%s\n";

char const* const description_format = "\n%s\n";

char const* const illegal_constant_index_text = "illegal cpindex";

char const* const illegal_index_text = "illegal index";

char const* const illegal_label_text = "illegal label usage";

char const* const illegal_array_type_text = "illegal array type";

char const* const illegal_interface_count_text = "invokeinterface: illegal count";

char const* const illegal_dimension_text = "multianewarray: illegal dim";

char const* const illegal_ldc_index_text = "LDC: illegal cpindex";

char const* const illegal_wide_increment_index_text = "wide iinc: illegal index";

char const* const illegal_wide_increment_value_text = "wide iinc: illegal value";

char const* const illegal_increment_index_text = "iinc: illegal index";

char const* const illegal_increment_value_text = "iinc: illegal value";

char const* const unknown_opcode_text = "unknown opcode";

char const* const unknown_internal_opcode_text = "unknown native internal opcode";

constexpr std::int32_t UNRESOLVED_LABEL = -1;

enum class EmitClass {
    unknown,
    single_byte,
    marker,
    constant_index,
    jump,
    local_index,
    increment,
    new_array,
    invoke_interface,
    multi_new_array,
    native_internal,
    table_switch,
    load_constant,
    push_byte,
    wide_prefix,
    lookup_switch,
    push_short,
    goto_far,
};

constexpr std::size_t EMIT_CLASS_COUNT = static_cast<std::size_t>(Opcode::tableswitch_header) + 1;

constexpr std::array<EmitClass, EMIT_CLASS_COUNT> EMIT_CLASSES = [] {
    std::array<EmitClass, EMIT_CLASS_COUNT> classes{};
    auto const fill = [&classes](Opcode first, Opcode last, EmitClass emit_class) {
        for (auto opcode = static_cast<std::size_t>(first); opcode <= static_cast<std::size_t>(last); ++opcode) {
            classes[opcode] = emit_class;
        }
    };
    fill(Opcode::nop, Opcode::dconst_1, EmitClass::single_byte);
    fill(Opcode::iload_0, Opcode::saload, EmitClass::single_byte);
    fill(Opcode::istore_0, Opcode::lxor, EmitClass::single_byte);
    fill(Opcode::i2l, Opcode::dcmpg, EmitClass::single_byte);
    fill(Opcode::ireturn, Opcode::return_void, EmitClass::single_byte);
    fill(Opcode::arraylength, Opcode::arraylength, EmitClass::single_byte);
    fill(Opcode::label, Opcode::comment, EmitClass::marker);
    fill(Opcode::ldc_w, Opcode::ldc2_w, EmitClass::constant_index);
    fill(Opcode::getstatic, Opcode::invokestatic, EmitClass::constant_index);
    fill(Opcode::new_object, Opcode::new_object, EmitClass::constant_index);
    fill(Opcode::anewarray, Opcode::anewarray, EmitClass::constant_index);
    fill(Opcode::checkcast, Opcode::instanceof, EmitClass::constant_index);
    fill(Opcode::ldc_int, Opcode::ldc_float, EmitClass::constant_index);
    fill(Opcode::ldc_w_int, Opcode::ldc_w_float, EmitClass::constant_index);
    fill(Opcode::ldc2_w_double, Opcode::ldc2_w_double, EmitClass::constant_index);
    fill(Opcode::ifeq, Opcode::go_to, EmitClass::jump);
    fill(Opcode::ifnull, Opcode::ifnonnull, EmitClass::jump);
    fill(Opcode::iload, Opcode::aload, EmitClass::local_index);
    fill(Opcode::istore, Opcode::astore, EmitClass::local_index);
    fill(Opcode::iinc, Opcode::iinc, EmitClass::increment);
    fill(Opcode::newarray, Opcode::newarray, EmitClass::new_array);
    fill(Opcode::invokeinterface, Opcode::invokeinterface, EmitClass::invoke_interface);
    fill(Opcode::multianewarray, Opcode::multianewarray, EmitClass::multi_new_array);
    fill(Opcode::native_internal, Opcode::native_internal, EmitClass::native_internal);
    fill(Opcode::tableswitch_header, Opcode::tableswitch_header, EmitClass::table_switch);
    fill(Opcode::ldc, Opcode::ldc, EmitClass::load_constant);
    fill(Opcode::bipush, Opcode::bipush, EmitClass::push_byte);
    fill(Opcode::wide, Opcode::wide, EmitClass::wide_prefix);
    fill(Opcode::lookupswitch_header, Opcode::lookupswitch_header, EmitClass::lookup_switch);
    fill(Opcode::sipush, Opcode::sipush, EmitClass::push_short);
    fill(Opcode::goto_w, Opcode::goto_w, EmitClass::goto_far);
    return classes;
}();

template <typename Value>
std::uint8_t* put(std::uint8_t* cursor, Value value) {
    std::memcpy(cursor, &value, sizeof(Value));
    return cursor + sizeof(Value);
}
}

void Assembler::discard_method() {
    method.reset();
}

bool Assembler::emit_method_code(bool succeeded) {
    std::vector<std::int32_t> label_offsets;
    auto const fail = [&] {
        if (debug) {
            dump_final_commands();
            log_at_level(LogLevel::warning)(description_format, method_description.c_str());
        }
        discard_method();
        return false;
    };
    if (!succeeded) {
        discard_method();
        return false;
    }
    if (optimize) {
        remove_unused_labels();
        auto const optimization_pass = [&] {
            changed = false;
            auto const peephole_progress = run_peephole_passes(1, 4);
            auto const stores_removed = remove_unused_stores();
            auto const jumps_threaded = thread_jumps();
            return (jumps_threaded | stores_removed) | peephole_progress;
        };
        std::int32_t pass_count = 1;
        auto progress = optimization_pass();
        while (true) {
            auto continues = progress;
            if (changed) {
                auto const removed_labels = remove_unused_labels();
                continues = (removed_labels > 0) | progress;
            }
            if (!continues) {
                break;
            }
            ++pass_count;
            if (pass_count == 6) {
                changed = false;
                run_peephole_passes(1, 4);
                remove_unused_stores();
                thread_jumps();
                if (changed) {
                    remove_unused_labels();
                }
                break;
            }
            progress = optimization_pass();
        }
        run_peephole_passes(0, 0);
    }
    if (debug) {
        if (!dump_intermediate_commands(intermediate_commands, method_description, nullptr)) {
            return fail();
        }
    }
    if (!generate_final_commands()) {
        return fail();
    }
    bool has_unreached_tail = false;
    std::int32_t max_local_words = 0;
    auto const max_stack_words = analyze_operand_stack(true, &has_unreached_tail, &max_local_words);
    if (max_stack_words < 0) {
        dump_final_commands();
        log_at_level(LogLevel::verbose)(strange_code_format, class_file->name.c_str(), method->name.c_str(), method_description.c_str());
        return fail();
    }
    auto* const info = method.get();
    auto const parameter_words = info->parameter_words;
    info->max_stack_words = max_stack_words;
    info->set_max_local_words(max_local_words > parameter_words ? max_local_words : parameter_words);
    auto const label_slots = static_cast<std::uint32_t>(label_count) + 1u;
    if (label_slots != 0) {
        label_offsets.resize(label_slots, UNRESOLVED_LABEL);
    }
    std::int32_t code_size = 0;
    if (!assign_code_offsets(&code_size, label_offsets)) {
        return fail();
    }
    auto* const code_start = reinterpret_cast<std::uint8_t*>(method->allocate_code(static_cast<std::uint32_t>(code_size)));
    auto* const emitting = method.get();
    emitting->line_numbers.clear();
    auto* const commands_end = final_commands.data() + final_commands.size();
    auto* cursor = code_start;
    auto ok = true;
    auto wide = false;
    for (auto* command = final_commands.data(); command != commands_end; ++command) {
        auto const opcode = command->opcode;
        switch (opcode) {
        case Opcode::label:
        case Opcode::comment:
        case Opcode::lookupswitch_entry:
        case Opcode::tableswitch_entry:
            break;
        case Opcode::lookupswitch_header:
            ++opcode_counts[static_cast<std::size_t>(Opcode::lookupswitch)];
            break;
        case Opcode::tableswitch_header:
            ++opcode_counts[static_cast<std::size_t>(Opcode::tableswitch)];
            break;
        default:
            ++opcode_counts[static_cast<std::size_t>(opcode)];
            break;
        }
        auto const line = command->line;
        auto const offset = static_cast<std::uint32_t>(cursor - code_start);
        SourceLocation const location{.line = line, .column = 0};
        if (line != 0) {
            auto& line_numbers = emitting->line_numbers;
            if (line_numbers.size() <= offset) {
                auto const target = static_cast<std::size_t>(offset + 1u);
                if (target != line_numbers.size()) {
                    line_numbers.resize(target);
                }
            }
            line_numbers.data()[offset] = line;
        }
        auto const emit_index = static_cast<std::size_t>(opcode);
        auto const emit_class = emit_index < EMIT_CLASS_COUNT ? EMIT_CLASSES[emit_index] : EmitClass::unknown;
        auto const operand = static_cast<std::uint32_t>(command->operand);
        auto const reject = [&](char const* text) {
            add_error(text, location);
            ok = false;
        };
        switch (emit_class) {
        case EmitClass::unknown:
            reject(unknown_opcode_text);
            break;
        case EmitClass::single_byte:
            cursor = put(cursor, opcode);
            break;
        case EmitClass::marker:
            break;
        case EmitClass::constant_index: {
            auto emitted = opcode;
            if (operand == 0 || operand > UINT16_MAX) {
                reject(illegal_constant_index_text);
            } else if (ok) {
                emitted = class_file != nullptr ? class_file->translated_constant_opcode(opcode, operand) : opcode;
            }
            cursor = put(cursor, emitted);
            cursor = put(cursor, static_cast<std::uint16_t>(operand));
            break;
        }
        case EmitClass::jump: {
            auto const target = label_offsets[command->operand];
            if (target == UNRESOLVED_LABEL) {
                reject(illegal_label_text);
                break;
            }
            auto const relative = static_cast<std::int32_t>(static_cast<std::uint32_t>(target) - offset);
            if (relative != static_cast<std::int16_t>(relative)) {
                report_method_too_large();
                ok = false;
            }
            cursor = put(cursor, opcode);
            cursor = put(cursor, static_cast<std::uint16_t>(relative));
            break;
        }
        case EmitClass::local_index:
            if (wide) {
                if (operand >= 0x10000) {
                    reject(illegal_index_text);
                }
                wide = false;
                cursor = put(cursor, opcode);
                cursor = put(cursor, static_cast<std::uint16_t>(operand));
                break;
            }
            if (operand >= 0x100) {
                reject(illegal_index_text);
            }
            wide = false;
            cursor = put(cursor, opcode);
            *cursor++ = static_cast<std::uint8_t>(operand);
            break;
        case EmitClass::increment: {
            auto const delta = command->constant_type;
            if (wide) {
                if (operand >= 0x10000) {
                    reject(illegal_wide_increment_index_text);
                }
                if (delta != static_cast<std::int16_t>(delta)) {
                    reject(illegal_wide_increment_value_text);
                }
                wide = false;
                cursor = put(cursor, opcode);
                cursor = put(cursor, static_cast<std::uint16_t>(operand));
                cursor = put(cursor, static_cast<std::uint16_t>(delta));
                break;
            }
            if (operand >= 0x100) {
                reject(illegal_increment_index_text);
            }
            if (delta != static_cast<std::int8_t>(delta)) {
                reject(illegal_increment_value_text);
            }
            wide = false;
            cursor = put(cursor, opcode);
            *cursor++ = static_cast<std::uint8_t>(operand);
            *cursor++ = static_cast<std::uint8_t>(delta);
            break;
        }
        case EmitClass::new_array:
            if (operand < 4 || operand > 11) {
                reject(illegal_array_type_text);
            }
            cursor = put(cursor, opcode);
            *cursor++ = static_cast<std::uint8_t>(operand);
            break;
        case EmitClass::invoke_interface:
            if (operand == 0 || operand > UINT16_MAX) {
                reject(illegal_constant_index_text);
            }
            if (command->constant_type < 1 || command->constant_type > UINT8_MAX) {
                reject(illegal_interface_count_text);
            }
            cursor = put(cursor, opcode);
            cursor = put(cursor, static_cast<std::uint16_t>(operand));
            break;
        case EmitClass::multi_new_array:
            if (operand == 0 || operand > UINT16_MAX) {
                reject(illegal_constant_index_text);
            }
            if (command->constant_type < 1 || command->constant_type > UINT8_MAX) {
                reject(illegal_dimension_text);
            }
            cursor = put(cursor, opcode);
            cursor = put(cursor, static_cast<std::uint16_t>(operand));
            *cursor++ = static_cast<std::uint8_t>(command->constant_type);
            break;
        case EmitClass::native_internal: {
            auto const internal_code = static_cast<std::uint8_t>(operand);
            if ((internal_code >= 3 && internal_code <= 30) || internal_code < 2) {
                cursor = put(cursor, Opcode::native_internal);
                *cursor++ = static_cast<std::uint8_t>(operand);
                break;
            }
            if (internal_code != 2) {
                reject(unknown_internal_opcode_text);
                break;
            }
            cursor = put(cursor, Opcode::native_internal);
            *cursor++ = static_cast<std::uint8_t>(operand);
            cursor = put(cursor, command->constant_type);
            break;
        }
        case EmitClass::load_constant:
            if (operand == 0 || operand > UINT8_MAX) {
                reject(illegal_ldc_index_text);
            }
            cursor = put(cursor, Opcode::ldc);
            *cursor++ = static_cast<std::uint8_t>(operand);
            break;
        case EmitClass::push_byte:
            cursor = put(cursor, Opcode::bipush);
            *cursor++ = static_cast<std::uint8_t>(operand);
            break;
        case EmitClass::push_short:
            cursor = put(cursor, Opcode::sipush);
            cursor = put(cursor, static_cast<std::uint16_t>(operand));
            break;
        case EmitClass::wide_prefix:
            cursor = put(cursor, Opcode::wide);
            wide = true;
            break;
        case EmitClass::goto_far: {
            auto const target = label_offsets[command->operand];
            if (target == UNRESOLVED_LABEL) {
                reject(illegal_label_text);
                break;
            }
            cursor = put(cursor, Opcode::goto_w);
            cursor = put(cursor, static_cast<std::int32_t>(static_cast<std::uint32_t>(target) - offset));
            break;
        }
        case EmitClass::table_switch:
        case EmitClass::lookup_switch: {
            auto const is_table = emit_class == EmitClass::table_switch;
            cursor = put(cursor, is_table ? Opcode::tableswitch : Opcode::lookupswitch);
            auto const misalignment = static_cast<std::uint32_t>(cursor - code_start) & 3u;
            if (misalignment != 0) {
                std::memset(cursor, 0, 4 - misalignment);
                cursor += 4 - misalignment;
            }
            auto const default_target = label_offsets[command->operand];
            if (default_target == UNRESOLVED_LABEL) {
                reject(illegal_label_text);
            } else {
                cursor = put(cursor, static_cast<std::int32_t>(static_cast<std::uint32_t>(default_target) - offset));
            }
            if (is_table) {
                cursor = put(cursor, command->constant_type);
                cursor = put(cursor, command->second_operand);
                if (command->second_operand < command->constant_type) {
                    break;
                }
                auto* entry = command;
                std::int32_t entry_number = -1;
                while (true) {
                    ++entry;
                    auto const entry_target = label_offsets[entry->operand];
                    if (entry_target == UNRESOLVED_LABEL) {
                        add_error(illegal_label_text, SourceLocation{.line = entry->line, .column = 0});
                        ok = false;
                    } else {
                        cursor = put(cursor, static_cast<std::int32_t>(static_cast<std::uint32_t>(entry_target) - offset));
                    }
                    ++entry_number;
                    auto const span = static_cast<std::int32_t>(static_cast<std::uint32_t>(command->second_operand) -
                                                                static_cast<std::uint32_t>(command->constant_type));
                    if (entry_number >= span) {
                        break;
                    }
                }
                command = entry;
                break;
            }
            auto pair_count = static_cast<std::uint32_t>(command->constant_type);
            cursor = put(cursor, command->constant_type);
            auto* entry = command;
            while (pair_count != 0) {
                ++entry;
                cursor = put(cursor, entry->constant_type);
                auto const entry_target = label_offsets[entry->operand];
                if (entry_target == UNRESOLVED_LABEL) {
                    add_error(illegal_label_text, SourceLocation{.line = entry->line, .column = 0});
                    ok = false;
                } else {
                    cursor = put(cursor, static_cast<std::int32_t>(static_cast<std::uint32_t>(entry_target) - offset));
                }
                --pair_count;
            }
            command = entry;
            break;
        }
        }
    }
    ASSERT(cursor == code_start + static_cast<std::int32_t>(code_size));
    std::int32_t carried_line = 0;
    for (auto& line_number : emitting->line_numbers) {
        if (line_number != 0) {
            carried_line = line_number;
            continue;
        }
        line_number = carried_line;
    }
    class_file->add_method(std::move(method));
    return ok;
}

namespace {
char const* const removal_format = "%s(%d) removed in %s.%s.%s in line %d\n";

constexpr std::uint32_t STORE_OPCODE_SLOTS = 5;

constexpr std::uint32_t INT_SLOT = 0;

constexpr std::uint32_t LONG_SLOT = 1;

constexpr std::uint32_t FLOAT_SLOT = 2;

constexpr std::uint32_t DOUBLE_SLOT = 3;

constexpr std::uint32_t REFERENCE_SLOT = 4;

struct StoreKind {
    IntermediateOpCode load_opcode;
    bool wide;
};

StoreKind store_kind(std::uint32_t slot) {
    switch (slot) {
    case INT_SLOT:
        return {.load_opcode = IntermediateOpCode::load_int, .wide = false};
    case LONG_SLOT:
        return {.load_opcode = IntermediateOpCode::load_long, .wide = true};
    case FLOAT_SLOT:
        return {.load_opcode = IntermediateOpCode::load_float, .wide = false};
    case DOUBLE_SLOT:
        return {.load_opcode = IntermediateOpCode::load_double, .wide = true};
    default:
        return {.load_opcode = IntermediateOpCode::load_reference, .wide = false};
    }
}

bool follows_null_push(std::vector<IntermediateCommand> const& commands, std::size_t index) {
    if (index == 0) {
        return false;
    }
    auto const previous = commands[index - 1].opcode;
    if (previous == IntermediateOpCode::push_null) {
        return true;
    }
    if (previous != IntermediateOpCode::duplicate || index < 2) {
        return false;
    }
    return commands[index - 2].opcode == IntermediateOpCode::push_null;
}
}

bool Assembler::remove_unused_stores() {
    if (intermediate_commands.empty()) {
        return false;
    }
    auto any_removed = false;
    auto increments_removed = false;
    for (std::size_t index = 0; index < intermediate_commands.size(); ++index) {
        auto* const command = &intermediate_commands[index];
        auto const store_opcode = static_cast<std::int32_t>(command->opcode);
        auto const slot = static_cast<std::uint32_t>(store_opcode - static_cast<std::int32_t>(IntermediateOpCode::store_int));
        if (slot > STORE_OPCODE_SLOTS - 1) {
            continue;
        }
        if (slot == REFERENCE_SLOT && follows_null_push(intermediate_commands, index)) {
            continue;
        }
        auto const kind = store_kind(slot);
        auto const local = command->operand.value;
        std::vector<std::size_t> increments;
        auto used = false;
        for (std::size_t position = 0; position != intermediate_commands.size(); ++position) {
            auto const& candidate = intermediate_commands[position];
            auto const candidate_opcode = candidate.opcode;
            if (candidate_opcode == kind.load_opcode && candidate.operand.value == local) {
                used = true;
                break;
            }
            if (slot == INT_SLOT && candidate_opcode == IntermediateOpCode::increment_local &&
                local == static_cast<std::int32_t>(candidate.operand.increment.local)) {
                increments.push_back(position);
            }
        }
        if (used) {
            increments.clear();
            CommandFlow flow_object(&intermediate_commands);
            auto* const flow = &flow_object;
            StoreUseVisitor visitor;
            visitor.unused = true;
            visitor.increments = &increments;
            visitor.local = local;
            visitor.load_opcode = kind.load_opcode;
            visitor.store_opcode = command->opcode;
            visitor.wide = kind.wide ? 1 : 0;
            flow->walk(index + 1, &visitor);
            if (!visitor.unused) {
                continue;
            }
        }
        if (command->label != 0) {
            changed = true;
            command->label = 0;
        }
        if (kind.wide) {
            command->opcode = IntermediateOpCode::pop_wide;
        } else {
            command->opcode = IntermediateOpCode::pop;
            if (!increments.empty()) {
                for (auto const increment_index : increments) {
                    auto* const increment = &intermediate_commands.data()[increment_index];
                    ASSERT(increment->opcode == IntermediateOpCode::increment_local && local == static_cast<std::int32_t>(increment->operand.increment.local));
                    if (increment->label != 0) {
                        changed = true;
                        increment->label = 0;
                    }
                    increment->opcode = IntermediateOpCode::removed;
                }
                increments_removed = true;
            }
        }
        log_at_level(LogLevel::verbose)(removal_format, intermediate_opcode_name(static_cast<std::uint32_t>(store_opcode), nullptr), local,
                        class_file->name.c_str(), method->name.c_str(), method->descriptor.c_str(), command->line);
        any_removed = true;
    }
    if (any_removed && increments_removed) {
        for (auto position = intermediate_commands.size(); position != 0; --position) {
            if (intermediate_commands[position - 1].opcode != IntermediateOpCode::removed) {
                continue;
            }
            intermediate_commands.erase(intermediate_commands.begin() + static_cast<std::ptrdiff_t>(position - 1));
        }
    }
    return any_removed;
}
}
