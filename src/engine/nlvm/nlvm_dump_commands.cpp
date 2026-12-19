#include "engine/nlvm/final_command.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"

#include "engine/allege.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/nlvm_opcode_text.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/text_format.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {

namespace {

constexpr std::size_t NATIVE_INTERNAL_NAME_COUNT = 0x1f;
constexpr std::size_t INLINING_CLASS_COUNT = static_cast<std::size_t>(Opcode::tableswitch_entry) + 1;
constexpr std::size_t FINAL_DUMP_CLASS_COUNT = static_cast<std::size_t>(Opcode::tableswitch_header) + 1;
constexpr std::size_t INTERMEDIATE_DUMP_CLASS_COUNT = 0x154;

enum class InliningClass {
    unsupported,
    skipped,
    simple,
    returning,
    native_internal,
};

constexpr std::array<InliningClass, INLINING_CLASS_COUNT> INLINING_CLASSES = [] {
    std::array<InliningClass, INLINING_CLASS_COUNT> classes{};
    auto const fill = [&classes](Opcode first, Opcode last, InliningClass inlining_class) {
        for (auto opcode = static_cast<std::size_t>(first); opcode <= static_cast<std::size_t>(last); ++opcode) {
            classes[opcode] = inlining_class;
        }
    };
    fill(Opcode::iconst_m1, Opcode::iconst_5, InliningClass::simple);
    fill(Opcode::bipush, Opcode::ldc2_w, InliningClass::simple);
    fill(Opcode::aload_0, Opcode::aload_0, InliningClass::simple);
    fill(Opcode::dup, Opcode::dup_x1, InliningClass::simple);
    fill(Opcode::swap, Opcode::iadd, InliningClass::simple);
    fill(Opcode::isub, Opcode::isub, InliningClass::simple);
    fill(Opcode::dmul, Opcode::dmul, InliningClass::simple);
    fill(Opcode::ishr, Opcode::ishr, InliningClass::simple);
    fill(Opcode::iand, Opcode::iand, InliningClass::simple);
    fill(Opcode::d2i, Opcode::d2i, InliningClass::simple);
    fill(Opcode::i2b, Opcode::i2b, InliningClass::simple);
    fill(Opcode::ifeq, Opcode::ifne, InliningClass::simple);
    fill(Opcode::ifle, Opcode::if_icmplt, InliningClass::simple);
    fill(Opcode::go_to, Opcode::go_to, InliningClass::simple);
    fill(Opcode::tableswitch, Opcode::lookupswitch, InliningClass::simple);
    fill(Opcode::getstatic, Opcode::invokeinterface, InliningClass::simple);
    fill(Opcode::new_object, Opcode::newarray, InliningClass::simple);
    fill(Opcode::wide, Opcode::wide, InliningClass::simple);
    fill(Opcode::ifnonnull, Opcode::goto_w, InliningClass::simple);
    fill(Opcode::lookupswitch_header, Opcode::tableswitch_entry, InliningClass::simple);
    fill(Opcode::nop, Opcode::nop, InliningClass::skipped);
    fill(Opcode::label, Opcode::comment, InliningClass::skipped);
    fill(Opcode::ireturn, Opcode::return_void, InliningClass::returning);
    fill(Opcode::native_internal, Opcode::native_internal, InliningClass::native_internal);
    return classes;
}();

enum class FinalDumpClass {
    unknown,
    plain,
    constant_index,
    jump,
    local,
    pair,
    native_internal,
    label,
    comment,
    lookup_switch,
    table_switch,
};

constexpr std::array<FinalDumpClass, FINAL_DUMP_CLASS_COUNT> FINAL_DUMP_CLASSES = [] {
    std::array<FinalDumpClass, FINAL_DUMP_CLASS_COUNT> classes{};
    auto const fill = [&classes](Opcode first, Opcode last, FinalDumpClass dump_class) {
        for (auto opcode = static_cast<std::size_t>(first); opcode <= static_cast<std::size_t>(last); ++opcode) {
            classes[opcode] = dump_class;
        }
    };
    fill(Opcode::nop, Opcode::dconst_1, FinalDumpClass::plain);
    fill(Opcode::iload_0, Opcode::saload, FinalDumpClass::plain);
    fill(Opcode::istore_0, Opcode::lxor, FinalDumpClass::plain);
    fill(Opcode::i2l, Opcode::dcmpg, FinalDumpClass::plain);
    fill(Opcode::ireturn, Opcode::return_void, FinalDumpClass::plain);
    fill(Opcode::arraylength, Opcode::arraylength, FinalDumpClass::plain);
    fill(Opcode::wide, Opcode::wide, FinalDumpClass::plain);
    fill(Opcode::ldc, Opcode::ldc2_w, FinalDumpClass::constant_index);
    fill(Opcode::getstatic, Opcode::invokeinterface, FinalDumpClass::constant_index);
    fill(Opcode::new_object, Opcode::anewarray, FinalDumpClass::constant_index);
    fill(Opcode::checkcast, Opcode::instanceof, FinalDumpClass::constant_index);
    fill(Opcode::ldc_int, Opcode::ldc_float, FinalDumpClass::constant_index);
    fill(Opcode::ldc_w_int, Opcode::ldc_w_float, FinalDumpClass::constant_index);
    fill(Opcode::ldc2_w_double, Opcode::ldc2_w_double, FinalDumpClass::constant_index);
    fill(Opcode::ifeq, Opcode::go_to, FinalDumpClass::jump);
    fill(Opcode::ifnull, Opcode::goto_w, FinalDumpClass::jump);
    fill(Opcode::bipush, Opcode::sipush, FinalDumpClass::local);
    fill(Opcode::iload, Opcode::aload, FinalDumpClass::local);
    fill(Opcode::istore, Opcode::astore, FinalDumpClass::local);
    fill(Opcode::iinc, Opcode::iinc, FinalDumpClass::pair);
    fill(Opcode::multianewarray, Opcode::multianewarray, FinalDumpClass::pair);
    fill(Opcode::native_internal, Opcode::native_internal, FinalDumpClass::native_internal);
    fill(Opcode::label, Opcode::label, FinalDumpClass::label);
    fill(Opcode::comment, Opcode::comment, FinalDumpClass::comment);
    fill(Opcode::lookupswitch_header, Opcode::lookupswitch_header, FinalDumpClass::lookup_switch);
    fill(Opcode::tableswitch_header, Opcode::tableswitch_header, FinalDumpClass::table_switch);
    return classes;
}();

constexpr std::array<char const*, NATIVE_INTERNAL_NAME_COUNT> NATIVE_INTERNAL_NAMES = {
    "exitvm",
    "initvm",
    "push_object",
    "Math.sin",
    "Math.cos",
    "Math.tan",
    "Math.sqrt",
    "Math.toRadians",
    "Math.toDegrees",
    "Math.acos",
    "Math.asin",
    "Math.atan",
    "Math.exp",
    "Math.log",
    "Math.floor",
    "Math.ceil",
    "Math.pow",
    "Math.atan2",
    "Math.abs(int)",
    "Math.abs(float)",
    "Math.abs(double)",
    "Math.abs(long)",
    "Math.min(int,int)",
    "Math.max(int,int)",
    "Math.min(float,float)",
    "Math.max(float,float)",
    "Math.min(double,double)",
    "Math.max(double,double)",
    "Math.min(long,long)",
    "Math.max(long,long)",
    "Math.random()",
};

enum class IntermediateDumpClass {
    unknown,
    plain,
    jump_label,
    local,
    constant_index,
    field,
    invoke,
    multi_new_array,
    push_double,
    comment,
    push_long,
    push_float,
    push_int,
    intrinsic_push_reference,
    label,
    increment_local,
    new_array,
    table_switch,
    lookup_switch,
};

constexpr std::array<IntermediateDumpClass, INTERMEDIATE_DUMP_CLASS_COUNT> INTERMEDIATE_DUMP_CLASSES = [] {
    std::array<IntermediateDumpClass, INTERMEDIATE_DUMP_CLASS_COUNT> classes{};
    auto const fill = [&classes](std::size_t first, std::size_t last, IntermediateDumpClass dump_class) {
        for (auto opcode = first; opcode <= last; ++opcode) {
            classes[opcode] = dump_class;
        }
    };
    fill(0x000, 0x001, IntermediateDumpClass::plain);
    fill(0x02e, 0x035, IntermediateDumpClass::plain);
    fill(0x04f, 0x083, IntermediateDumpClass::plain);
    fill(0x085, 0x098, IntermediateDumpClass::plain);
    fill(0x0ac, 0x0b1, IntermediateDumpClass::plain);
    fill(0x0be, 0x0be, IntermediateDumpClass::plain);
    fill(0x134, 0x135, IntermediateDumpClass::plain);
    fill(0x137, 0x152, IntermediateDumpClass::plain);
    fill(0x110, 0x11e, IntermediateDumpClass::jump_label);
    fill(0x12d, 0x12e, IntermediateDumpClass::jump_label);
    fill(0x105, 0x10e, IntermediateDumpClass::local);
    fill(0x104, 0x104, IntermediateDumpClass::constant_index);
    fill(0x127, 0x127, IntermediateDumpClass::constant_index);
    fill(0x129, 0x12b, IntermediateDumpClass::constant_index);
    fill(0x11f, 0x122, IntermediateDumpClass::field);
    fill(0x123, 0x126, IntermediateDumpClass::invoke);
    fill(0x12c, 0x12c, IntermediateDumpClass::multi_new_array);
    fill(0x103, 0x103, IntermediateDumpClass::push_double);
    fill(0x0f9, 0x0f9, IntermediateDumpClass::comment);
    fill(0x101, 0x101, IntermediateDumpClass::push_long);
    fill(0x102, 0x102, IntermediateDumpClass::push_float);
    fill(0x100, 0x100, IntermediateDumpClass::push_int);
    fill(0x133, 0x133, IntermediateDumpClass::intrinsic_push_reference);
    fill(0x153, 0x153, IntermediateDumpClass::label);
    fill(0x10f, 0x10f, IntermediateDumpClass::increment_local);
    fill(0x128, 0x128, IntermediateDumpClass::new_array);
    fill(0x131, 0x131, IntermediateDumpClass::table_switch);
    fill(0x12f, 0x12f, IntermediateDumpClass::lookup_switch);
    return classes;
}();

void append_number(std::string& text, std::int32_t value) {
    text.append(std::to_string(value));
}

void append_comment(std::string& text, std::string const& comment) {
    if (comment.empty()) {
        return;
    }
    text.append("    //");
    text.append(comment);
}

void append_comment_and_line_end(std::string& text, std::string const& comment) {
    append_comment(text, comment);
    text.push_back('\n');
}

void begin_line(std::string& text, char const* name) {
    text.append("        ");
    text.append(name);
}

char const* final_opcode_name(Opcode opcode) {
    return opcode_name(static_cast<std::int32_t>(opcode), nullptr);
}

std::int32_t sum_wrapping(std::int32_t first, std::int32_t second, std::int32_t third) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(first) + static_cast<std::uint32_t>(second) + static_cast<std::uint32_t>(third));
}

bool inlining_possible(std::vector<FinalCommand> const& commands) {
    auto after_return = false;
    for (auto const& command : commands) {
        auto const opcode = command.opcode;
        auto const class_index = static_cast<std::size_t>(opcode);
        auto const inlining_class = class_index < INLINING_CLASS_COUNT ? INLINING_CLASSES[class_index] : InliningClass::unsupported;
        switch (inlining_class) {
        case InliningClass::unsupported:
            log_notice("Unsupported command for inlining: %s\n", final_opcode_name(opcode));
            return false;
        case InliningClass::skipped:
            break;
        case InliningClass::simple:
            if (after_return) {
                return false;
            }
            break;
        case InliningClass::returning:
            if (after_return) {
                return false;
            }
            after_return = true;
            break;
        case InliningClass::native_internal: {
            auto const native_byte = static_cast<std::uint8_t>(command.operand);
            if (after_return || native_byte < 2 || native_byte >= NATIVE_INTERNAL_NAME_COUNT) {
                return false;
            }
            break;
        }
        }
    }
    return true;
}

}

bool Assembler::dump_final_commands() {
    auto& text = method_description;
    text.append("// Final Commands:\n");
    if (inline_check && inlining_possible(final_commands)) {
        text.append("// INLINE POSSBILE\n");
    }
    auto ok = true;
    auto const* command = final_commands.data();
    auto const* const end = command + final_commands.size();
    if (command == end) {
        return ok;
    }
    do {
        auto const opcode = command->opcode;
        if (command->reached == 0 && opcode != Opcode::comment) {
            text.append("; DEADCODE:\n");
        }
        auto const class_index = static_cast<std::size_t>(opcode);
        auto const dump_class = class_index < FINAL_DUMP_CLASS_COUNT ? FINAL_DUMP_CLASSES[class_index] : FinalDumpClass::unknown;
        switch (dump_class) {
        case FinalDumpClass::plain:
            begin_line(text, final_opcode_name(opcode));
            text.append(";");
            append_comment_and_line_end(text, command->comment);
            break;
        case FinalDumpClass::constant_index:
            begin_line(text, final_opcode_name(opcode));
            text.append(" #");
            append_number(text, command->operand);
            text.push_back(';');
            if (opcode >= Opcode::getstatic && opcode <= Opcode::putfield) {
                text.append("// words:");
                append_number(text, command->constant_type);
                if (command->second_operand != 0) {
                    text.append(", type:");
                    text.push_back(static_cast<char>(command->second_operand));
                }
            }
            append_comment_and_line_end(text, command->comment);
            break;
        case FinalDumpClass::jump:
            begin_line(text, final_opcode_name(opcode));
            text.append(" $");
            append_number(text, command->operand);
            text.push_back(';');
            append_comment_and_line_end(text, command->comment);
            break;
        case FinalDumpClass::local:
            begin_line(text, final_opcode_name(opcode));
            text.push_back(' ');
            append_number(text, command->operand);
            text.push_back(';');
            append_comment_and_line_end(text, command->comment);
            break;
        case FinalDumpClass::pair:
            begin_line(text, final_opcode_name(opcode));
            text.push_back(' ');
            append_number(text, command->operand);
            text.append(", ");
            append_number(text, command->constant_type);
            text.push_back(';');
            append_comment_and_line_end(text, command->comment);
            break;
        case FinalDumpClass::native_internal: {
            begin_line(text, final_opcode_name(opcode));
            text.append(" ");
            auto const native_byte = static_cast<std::uint8_t>(command->operand);
            if (native_byte < NATIVE_INTERNAL_NAME_COUNT) {
                text.append(NATIVE_INTERNAL_NAMES[native_byte]);
            } else {
                add_error("unknown internal opcode", SourceLocation{.line = command->line, .column = 0});
                ok = false;
            }
            append_comment_and_line_end(text, command->comment);
            break;
        }
        case FinalDumpClass::label:
            text.push_back('$');
            append_number(text, command->operand);
            text.push_back(':');
            append_comment_and_line_end(text, command->comment);
            break;
        case FinalDumpClass::comment:
            text.append(command->comment);
            break;
        case FinalDumpClass::lookup_switch: {
            begin_line(text, final_opcode_name(Opcode::lookupswitch));
            append_comment(text, command->comment);
            text.append("\n          default: $");
            append_number(text, command->operand);
            text.push_back('\n');
            auto remaining = static_cast<std::uint32_t>(command->constant_type);
            if (remaining != 0) {
                do {
                    ASSERT(command[1].opcode == Opcode::lookupswitch_entry);
                    text.append("          ");
                    append_number(text, command[1].constant_type);
                    text.append(": $");
                    append_number(text, command[1].operand);
                    ++command;
                    text.push_back('\n');
                    --remaining;
                } while (remaining != 0);
            }
            text.append("        ;\n");
            break;
        }
        case FinalDumpClass::table_switch: {
            begin_line(text, final_opcode_name(Opcode::tableswitch));
            append_comment(text, command->comment);
            text.append("\n          default: $");
            append_number(text, command->operand);
            text.append("\n          min: ");
            append_number(text, command->constant_type);
            text.append("\n          max: ");
            append_number(text, command->second_operand);
            text.push_back('\n');
            if (command->second_operand >= command->constant_type) {
                auto const minimum = command->constant_type;
                auto const maximum = command->second_operand;
                std::int32_t index = -1;
                do {
                    ASSERT(command[1].opcode == Opcode::tableswitch_entry);
                    text.append("          ");
                    append_number(text, sum_wrapping(index, minimum, 1));
                    text.append(": $");
                    append_number(text, command[1].operand);
                    ++command;
                    text.push_back('\n');
                    ++index;
                } while (index < wrapped_difference(maximum, minimum));
            }
            text.append("        ;\n");
            break;
        }
        case FinalDumpClass::unknown:
            begin_line(text, final_opcode_name(opcode));
            text.append(";");
            append_comment_and_line_end(text, command->comment);
            add_error("unknown opcode", SourceLocation{.line = command->line, .column = 0});
            ok = false;
            break;
        }
        ++command;
    } while (command != end);
    return ok;
}

bool dump_intermediate_commands(std::vector<IntermediateCommand> const& commands, std::string& description, Assembler* assembler) {
    ClassicLocaleScope const locale_scope;
    description.append("// IntermediateCommands:\n");
    auto ok = true;
    auto const* command = commands.data();
    auto const* const end = command + commands.size();
    if (command == end) {
        return ok;
    }
    do {
        auto const opcode = static_cast<std::uint32_t>(command->opcode);
        auto const dump_class = opcode < INTERMEDIATE_DUMP_CLASS_COUNT ? INTERMEDIATE_DUMP_CLASSES[opcode] : IntermediateDumpClass::unknown;
        auto const name = [&] { return intermediate_opcode_name(opcode, nullptr); };
        switch (dump_class) {
        case IntermediateDumpClass::plain:
            begin_line(description, name());
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::jump_label:
            begin_line(description, name());
            description.append(" $");
            append_number(description, command->label);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::local:
            begin_line(description, name());
            description.push_back(' ');
            append_number(description, command->operand.value);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::constant_index:
            begin_line(description, name());
            description.append(" #");
            append_number(description, command->operand.constant_pool_index);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::field:
            begin_line(description, name());
            description.append(" #");
            append_number(description, command->operand.field.constant_pool_index);
            description.push_back(';');
            description.append(" (words:");
            append_number(description, command->operand.field.wide != 0 ? 2 : 1);
            if (command->operand.field.type != 0) {
                description.append(", type:");
                description.push_back(static_cast<char>(command->operand.field.type));
            }
            description.push_back(')');
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::invoke:
            begin_line(description, name());
            description.append(" #");
            append_number(description, command->operand.method.constant_pool_index);
            description.push_back(';');
            description.append(" // ArgWords: ");
            append_number(description, command->operand.method.argument_words);
            description.append(" ReturnWords: ");
            append_number(description, command->operand.method.return_words);
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::multi_new_array:
            begin_line(description, name());
            description.append(" #");
            append_number(description, command->operand.class_dimensions.constant_pool_index);
            description.append(", DIM: ");
            append_number(description, command->operand.class_dimensions.dimensions);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::push_double:
            begin_line(description, name());
            description.push_back(' ');
            description.append(std::to_string(command->operand.double_value));
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::comment:
            description.append(command->comment);
            break;
        case IntermediateDumpClass::push_long:
            begin_line(description, name());
            description.push_back(' ');
            description.append(std::to_string(command->operand.long_value));
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::push_float:
            begin_line(description, name());
            description.push_back(' ');
            description.append(std::to_string(command->operand.float_value));
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::push_int:
            begin_line(description, name());
            description.push_back(' ');
            append_number(description, command->operand.value);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::intrinsic_push_reference:
            begin_line(description, name());
            description.push_back(' ');
            append_number(description, command->operand.value);
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::label:
            description.push_back('$');
            append_number(description, command->label);
            description.push_back(':');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::increment_local:
            begin_line(description, name());
            description.push_back(' ');
            append_number(description, command->operand.increment.local);
            description.append(", ");
            append_number(description, command->operand.increment.delta);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::new_array:
            begin_line(description, name());
            description.push_back(' ');
            append_number(description, command->operand.byte);
            description.push_back(';');
            append_comment_and_line_end(description, command->comment);
            break;
        case IntermediateDumpClass::table_switch: {
            begin_line(description, name());
            append_comment(description, command->comment);
            description.append("\n          default: $");
            append_number(description, command->label);
            description.append("\n          min: ");
            append_number(description, command->operand.range.low);
            description.append("\n          max: ");
            append_number(description, command->operand.range.high);
            description.push_back('\n');
            if (command->operand.range.high >= command->operand.range.low) {
                auto const minimum = command->operand.range.low;
                auto const maximum = command->operand.range.high;
                std::int32_t index = -1;
                do {
                    ASSERT(command[1].opcode == IntermediateOpCode::table_switch_entry);
                    description.append("          ");
                    append_number(description, sum_wrapping(index, minimum, 1));
                    description.append(": $");
                    append_number(description, command[1].label);
                    ++command;
                    description.push_back('\n');
                    ++index;
                } while (index < wrapped_difference(maximum, minimum));
            }
            description.append("        ;\n");
            break;
        }
        case IntermediateDumpClass::lookup_switch: {
            begin_line(description, name());
            append_comment(description, command->comment);
            description.append("\n          default: $");
            append_number(description, command->label);
            description.push_back('\n');
            auto const count = static_cast<std::uint32_t>(command->operand.value);
            if (count != 0) {
                std::uint32_t index = 0;
                do {
                    ASSERT(command[1].opcode == IntermediateOpCode::lookup_switch_entry);
                    description.append("          ");
                    append_number(description, command[1].operand.value);
                    description.append(": $");
                    description.append(std::to_string(static_cast<std::uint32_t>(command[1].label)));
                    ++command;
                    description.push_back('\n');
                    ++index;
                } while (index < count);
            }
            description.append("        ;\n");
            break;
        }
        case IntermediateDumpClass::unknown:
            begin_line(description, name());
            description.append(";");
            append_comment_and_line_end(description, command->comment);
            if (assembler != nullptr) {
                std::string message;
                format_text(message, "unknown intermediate opcode: %d", static_cast<std::uint64_t>(opcode));
                assembler->add_error(message.c_str(), SourceLocation{.line = command->line, .column = 0});
            }
            ok = false;
            break;
        }
        ++command;
    } while (command != end);
    return ok;
}

}
