#include "engine/nlvm/operand_stack_analysis.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine::nlvm {

namespace {

char const* const invalid_operand_stack_text = "invalid operand stack";
char const* const invalid_local_word_index_text = "invalid local word index";
char const* const invalid_local_double_word_index_text = "invalid local double word index";
char const* const fall_off_the_end_text = "fall off the end of code";
char const* const inconsistent_operand_stack_text = "inconsistent operand stack";
char const* const illegal_label_text = "illegal label";
char const* const lookup_switch_entry_text = "lookupswitch entry expected";
char const* const table_switch_entry_text = "tableswitch entry expected";
char const* const unknown_internal_opcode_text = "unknown internal opcode";
char const* const unknown_opcode_text = "unknown opcode in computeMaxOperandStackWordCount: ";
char const* const found_expected_format = "invalid operand stack (found=%d, expected=%d)";

constexpr std::uint32_t LOCAL_WORD_LIMIT = 0x10000;
constexpr std::size_t MESSAGE_BUFFER_SIZE = 0x100;

}

void OperandStackAnalysis::invalid_stack_found(std::int32_t found) {
    std::array<char, MESSAGE_BUFFER_SIZE> buffer;
    std::snprintf(buffer.data(), buffer.size(), found_expected_format, found, 0);
    throw_runtime_exception(nullptr, nullptr, buffer.data());
}

void OperandStackAnalysis::note_peak(std::int32_t words) {
    if (words > max_stack_words) {
        max_stack_words = words;
    }
}

void OperandStackAnalysis::note_locals(std::int32_t words) {
    if (max_local_words < words) {
        max_local_words = words;
    }
}

void OperandStackAnalysis::set_stack(std::int32_t words) {
    stack_words = words;
}

void OperandStackAnalysis::set_stack_and_peak(std::int32_t words) {
    stack_words = words;
    note_peak(words);
}

std::int32_t OperandStackAnalysis::checked_local_word(std::int32_t index) {
    if (static_cast<std::uint32_t>(index) >= LOCAL_WORD_LIMIT) {
        throw_runtime_exception(nullptr, nullptr, invalid_local_word_index_text);
    }
    return index;
}

std::int32_t OperandStackAnalysis::checked_local_double_word(std::int32_t index) {
    if (static_cast<std::uint32_t>(index) >= UINT16_MAX) {
        throw_runtime_exception(nullptr, nullptr, invalid_local_double_word_index_text);
    }
    return index;
}

void OperandStackAnalysis::require_stack_above(std::int32_t stack, std::int32_t minimum) {
    if (stack <= minimum) {
        throw_runtime_exception(nullptr, nullptr, invalid_operand_stack_text);
    }
}

void OperandStackAnalysis::push_words(std::int32_t stack, std::int32_t words) {
    set_stack_and_peak(stack + words);
    mark_next_command();
}

void OperandStackAnalysis::pop_words(std::int32_t stack, std::int32_t words) {
    set_stack(stack - words);
    mark_next_command();
}

void OperandStackAnalysis::process_lookup_switch(FinalCommand const& command, std::int32_t stack) {
    require_stack_above(stack, 0);
    set_stack(stack - 1);
    mark_label(command.operand);
    auto const entry_count = static_cast<std::uint32_t>(command.constant_type);
    for (std::uint64_t entry_index = 0; entry_index != entry_count;) {
        auto const next_index = entry_index + 1;
        auto const position = static_cast<std::int64_t>(cursor);
        if (static_cast<std::int64_t>(next_index) + position >= static_cast<std::int64_t>(command_count)) {
            throw_runtime_exception(nullptr, nullptr, lookup_switch_entry_text);
        }
        auto& entry = (*commands)[static_cast<std::size_t>(position + static_cast<std::int64_t>(next_index))];
        if (entry.opcode != Opcode::lookupswitch_entry) {
            throw_runtime_exception(nullptr, nullptr, lookup_switch_entry_text);
        }
        entry.stack_words = stack_words;
        entry.reached = true;
        mark_label(entry.operand);
        entry_index = next_index;
    }
}

void OperandStackAnalysis::process_table_switch(FinalCommand const& command, std::int32_t stack) {
    require_stack_above(stack, 0);
    set_stack(stack - 1);
    mark_label(command.operand);
    auto const entry_span = command.second_operand - command.constant_type;
    if (entry_span < 0) {
        return;
    }
    for (std::int32_t entry_offset = -1; entry_span != entry_offset;) {
        auto const entry_index = cursor + entry_offset + 2;
        if (entry_index >= command_count) {
            throw_runtime_exception(nullptr, nullptr, table_switch_entry_text);
        }
        auto& entry = (*commands)[static_cast<std::size_t>(entry_index)];
        if (entry.opcode != Opcode::tableswitch_entry) {
            throw_runtime_exception(nullptr, nullptr, table_switch_entry_text);
        }
        entry.stack_words = stack_words;
        entry.reached = true;
        mark_label(entry.operand);
        ++entry_offset;
    }
}

void OperandStackAnalysis::process_invoke(FinalCommand const& command, std::int32_t stack) {
    auto const argument_words = command.constant_type;
    ASSERT(argument_words >= 0);
    auto const remaining = stack - argument_words;
    if (remaining < 0) {
        throw_runtime_exception(nullptr, nullptr, invalid_operand_stack_text);
    }
    set_stack(remaining);
    auto const return_words = command.second_operand;
    ASSERT(return_words >= 0);
    set_stack_and_peak(return_words + remaining);
    mark_next_command();
}

void OperandStackAnalysis::process_return(std::int32_t stack, std::int32_t words) {
    require_stack_above(stack, words - 1);
    auto const remaining = stack - words;
    set_stack(remaining);
    if (remaining != 0) {
        invalid_stack_found(remaining);
    }
}

void OperandStackAnalysis::process_native_internal(FinalCommand const& command, std::int32_t stack) {
    auto const intrinsic = static_cast<Intrinsic>(static_cast<std::uint8_t>(command.operand));
    if (intrinsic > Intrinsic::random) {
        fail(unknown_internal_opcode_text);
    }
    switch (intrinsic) {
    case Intrinsic::yield:
    case Intrinsic::initialize_string_class:
        return;
    case Intrinsic::push_reference:
        push_words(stack, 1);
        return;
    case Intrinsic::random:
        push_words(stack, 2);
        return;
    case Intrinsic::pow:
    case Intrinsic::atan2:
    case Intrinsic::min_double:
    case Intrinsic::max_double:
    case Intrinsic::min_long:
    case Intrinsic::max_long:
        require_stack_above(stack, 3);
        set_stack_and_peak(stack - 2);
        mark_next_command();
        return;
    case Intrinsic::min_int:
    case Intrinsic::max_int:
    case Intrinsic::min_float:
    case Intrinsic::max_float:
        require_stack_above(stack, 1);
        set_stack_and_peak(stack - 1);
        mark_next_command();
        return;
    case Intrinsic::abs_int:
    case Intrinsic::abs_float: {
        pop_word();
        auto const pushed = stack_words + 1;
        set_stack_and_peak(pushed);
        mark_next_command();
        return;
    }
    default:
        require_stack_above(stack, 1);
        note_peak(stack);
        mark_next_command();
        return;
    }
}

void FinalCommand::process_unknown_opcode() const {
    std::string text(unknown_opcode_text);
    text.append(opcode_name(static_cast<std::int32_t>(opcode), nullptr));
    std::array<char, MESSAGE_BUFFER_SIZE> buffer;
    std::snprintf(buffer.data(), buffer.size(), "%d", static_cast<std::int32_t>(opcode));
    text.append(" (");
    text.append(buffer.data());
    text.append(")");
    throw_runtime_exception(nullptr, nullptr, text.c_str());
}

void OperandStackAnalysis::process_local_load(std::int32_t stack, std::int32_t words, std::int32_t pushed) {
    note_locals(words);
    push_words(stack, pushed);
}

void OperandStackAnalysis::process_local_store(std::int32_t stack, std::int32_t words, std::int32_t popped) {
    note_locals(words);
    require_stack_above(stack, popped - 1);
    pop_words(stack, popped);
}

void OperandStackAnalysis::process_command(FinalCommand const& command) {
    auto const stack = command.stack_words;
    auto const operand = command.operand;
    switch (command.opcode) {
    case Opcode::iaload: case Opcode::faload: case Opcode::aaload: case Opcode::baload: case Opcode::caload: case Opcode::saload: case Opcode::iadd:
    case Opcode::fadd: case Opcode::isub: case Opcode::fsub: case Opcode::imul: case Opcode::fmul: case Opcode::idiv: case Opcode::fdiv:
    case Opcode::irem: case Opcode::frem: case Opcode::ishl: case Opcode::ishr: case Opcode::iushr: case Opcode::iand: case Opcode::ior:
    case Opcode::ixor: case Opcode::l2i: case Opcode::l2f: case Opcode::d2i: case Opcode::d2f: case Opcode::fcmpl: case Opcode::fcmpg:
        require_stack_above(stack, 1);
        set_stack_and_peak(stack - 1);
        mark_next_command();
        return;
    case Opcode::ladd: case Opcode::dadd: case Opcode::lsub: case Opcode::dsub: case Opcode::lmul: case Opcode::dmul: case Opcode::ldiv:
    case Opcode::ddiv: case Opcode::lrem: case Opcode::drem: case Opcode::lshl: case Opcode::lshr: case Opcode::lushr: case Opcode::land:
    case Opcode::lor: case Opcode::lxor:
        require_stack_above(stack, 3);
        set_stack_and_peak(stack - 2);
        mark_next_command();
        return;
    case Opcode::ineg: case Opcode::fneg: case Opcode::i2f: case Opcode::f2i: case Opcode::i2b: case Opcode::i2c: case Opcode::i2s:
    case Opcode::newarray: case Opcode::anewarray: case Opcode::arraylength: case Opcode::checkcast: case Opcode::instanceof:
        require_stack_above(stack, 0);
        note_peak(stack);
        mark_next_command();
        return;
    case Opcode::laload: case Opcode::daload: case Opcode::swap: case Opcode::lneg: case Opcode::dneg: case Opcode::l2d: case Opcode::d2l:
        require_stack_above(stack, 1);
        note_peak(stack);
        mark_next_command();
        return;
    case Opcode::if_icmpeq: case Opcode::if_icmpne: case Opcode::if_icmplt: case Opcode::if_icmpge: case Opcode::if_icmpgt: case Opcode::if_icmple:
    case Opcode::if_acmpeq: case Opcode::if_acmpne:
        require_stack_above(stack, 1);
        set_stack(stack - 2);
        mark_next_command();
        mark_label(operand);
        return;
    case Opcode::ifeq: case Opcode::ifne: case Opcode::iflt: case Opcode::ifge: case Opcode::ifgt: case Opcode::ifle: case Opcode::ifnull:
    case Opcode::ifnonnull:
        require_stack_above(stack, 0);
        set_stack(stack - 1);
        mark_next_command();
        mark_label(operand);
        return;
    case Opcode::go_to: case Opcode::goto_w:
        mark_label(operand);
        return;
    case Opcode::iastore: case Opcode::fastore: case Opcode::aastore: case Opcode::bastore: case Opcode::castore: case Opcode::sastore:
        require_stack_above(stack, 2);
        pop_words(stack, 3);
        return;
    case Opcode::lastore: case Opcode::dastore:
        require_stack_above(stack, 3);
        pop_words(stack, 4);
        return;
    case Opcode::dup: case Opcode::i2l: case Opcode::i2d: case Opcode::f2l: case Opcode::f2d:
        require_stack_above(stack, 0);
        push_words(stack, 1);
        return;
    case Opcode::invokevirtual: case Opcode::invokespecial: case Opcode::invokestatic: case Opcode::invokeinterface:
        process_invoke(command, stack);
        return;
    case Opcode::ireturn: case Opcode::freturn: case Opcode::areturn:
        process_return(stack, 1);
        return;
    case Opcode::lreturn: case Opcode::dreturn:
        process_return(stack, 2);
        return;
    case Opcode::return_void:
        if (stack != 0) {
            invalid_stack_found(stack);
        }
        return;
    case Opcode::iload_0: case Opcode::fload_0: case Opcode::aload_0:
        process_local_load(stack, 1, 1);
        return;
    case Opcode::iload_1: case Opcode::fload_1: case Opcode::aload_1:
        process_local_load(stack, 2, 1);
        return;
    case Opcode::iload_2: case Opcode::fload_2: case Opcode::aload_2:
        process_local_load(stack, 3, 1);
        return;
    case Opcode::iload_3: case Opcode::fload_3: case Opcode::aload_3:
        process_local_load(stack, 4, 1);
        return;
    case Opcode::iload: case Opcode::fload: case Opcode::aload:
        process_local_load(stack, checked_local_word(operand) + 1, 1);
        return;
    case Opcode::lload_0: case Opcode::dload_0:
        process_local_load(stack, 2, 2);
        return;
    case Opcode::lload_1: case Opcode::dload_1:
        process_local_load(stack, 3, 2);
        return;
    case Opcode::lload_2: case Opcode::dload_2:
        process_local_load(stack, 4, 2);
        return;
    case Opcode::lload_3: case Opcode::dload_3:
        process_local_load(stack, 5, 2);
        return;
    case Opcode::lload: case Opcode::dload:
        process_local_load(stack, checked_local_double_word(operand) + 2, 2);
        return;
    case Opcode::istore_0: case Opcode::fstore_0: case Opcode::astore_0:
        process_local_store(stack, 1, 1);
        return;
    case Opcode::istore_1: case Opcode::fstore_1: case Opcode::astore_1:
        process_local_store(stack, 2, 1);
        return;
    case Opcode::istore_2: case Opcode::fstore_2: case Opcode::astore_2:
        process_local_store(stack, 3, 1);
        return;
    case Opcode::istore_3: case Opcode::fstore_3: case Opcode::astore_3:
        process_local_store(stack, 4, 1);
        return;
    case Opcode::istore: case Opcode::fstore: case Opcode::astore:
        process_local_store(stack, checked_local_word(operand) + 1, 1);
        return;
    case Opcode::lstore_0: case Opcode::dstore_0:
        process_local_store(stack, 2, 2);
        return;
    case Opcode::lstore_1: case Opcode::dstore_1:
        process_local_store(stack, 3, 2);
        return;
    case Opcode::lstore_2: case Opcode::dstore_2:
        process_local_store(stack, 4, 2);
        return;
    case Opcode::lstore_3: case Opcode::dstore_3:
        process_local_store(stack, 5, 2);
        return;
    case Opcode::lstore: case Opcode::dstore:
        process_local_store(stack, checked_local_double_word(operand) + 2, 2);
        return;
    case Opcode::lcmp: case Opcode::dcmpl: case Opcode::dcmpg:
        require_stack_above(stack, 3);
        set_stack_and_peak(stack - 3);
        mark_next_command();
        return;
    case Opcode::pop2:
        require_stack_above(stack, 1);
        pop_words(stack, 2);
        return;
    case Opcode::pop:
        require_stack_above(stack, 0);
        pop_words(stack, 1);
        return;
    case Opcode::dup_x1:
        require_stack_above(stack, 1);
        push_words(stack, 1);
        return;
    case Opcode::dup_x2:
        require_stack_above(stack, 2);
        push_words(stack, 1);
        return;
    case Opcode::dup2:
        require_stack_above(stack, 1);
        push_words(stack, 2);
        return;
    case Opcode::dup2_x1:
        require_stack_above(stack, 2);
        push_words(stack, 2);
        return;
    case Opcode::dup2_x2:
        require_stack_above(stack, 3);
        push_words(stack, 2);
        return;
    case Opcode::lconst_0: case Opcode::lconst_1: case Opcode::dconst_0: case Opcode::dconst_1: case Opcode::ldc2_w: case Opcode::ldc2_w_double:
        push_words(stack, 2);
        return;
    case Opcode::aconst_null: case Opcode::iconst_m1: case Opcode::iconst_0: case Opcode::iconst_1: case Opcode::iconst_2: case Opcode::iconst_3:
    case Opcode::iconst_4: case Opcode::iconst_5: case Opcode::fconst_0: case Opcode::fconst_1: case Opcode::fconst_2: case Opcode::bipush:
    case Opcode::sipush: case Opcode::ldc: case Opcode::ldc_w: case Opcode::new_object: case Opcode::ldc_int: case Opcode::ldc_float:
    case Opcode::ldc_w_int: case Opcode::ldc_w_float:
        push_words(stack, 1);
        return;
    case Opcode::nop: case Opcode::wide: case Opcode::label: case Opcode::comment:
        mark_next_command();
        return;
    case Opcode::iinc:
        note_locals(checked_local_word(operand) + 1);
        mark_next_command();
        return;
    case Opcode::getstatic: {
        ASSERT(static_cast<std::uint32_t>(command.constant_type - 1) < 2);

        set_stack_and_peak(stack + command.constant_type);
        mark_next_command();
        return;
    }
    case Opcode::putstatic: {
        auto const words = command.constant_type;
        ASSERT(static_cast<std::uint32_t>(words - 1) < 2);

        auto const remaining = stack - words;
        if (remaining < 0) {
            throw_runtime_exception(nullptr, nullptr, invalid_operand_stack_text);
        }
        set_stack(remaining);
        mark_next_command();
        return;
    }
    case Opcode::getfield: {
        require_stack_above(stack, 0);
        set_stack(stack - 1);
        auto const words = command.constant_type;
        ASSERT(static_cast<std::uint32_t>(words - 1) < 2);

        set_stack_and_peak(words + (stack - 1));
        mark_next_command();
        return;
    }
    case Opcode::putfield: {
        auto const words = command.constant_type;
        ASSERT(static_cast<std::uint32_t>(words - 1) < 2);

        require_stack_above(stack, words);
        set_stack(stack - words - 1);
        mark_next_command();
        return;
    }
    case Opcode::multianewarray: {
        auto const dimensions = command.constant_type;
        ASSERT(static_cast<std::uint32_t>(dimensions) < 0x100);
        auto const remaining = stack - dimensions;
        if (remaining < 0) {
            throw_runtime_exception(nullptr, nullptr, invalid_operand_stack_text);
        }
        set_stack_and_peak(remaining + 1);
        mark_next_command();
        return;
    }
    case Opcode::lookupswitch_header:
        process_lookup_switch(command, stack);
        return;
    case Opcode::tableswitch_header:
        process_table_switch(command, stack);
        return;
    case Opcode::native_internal:
        process_native_internal(command, stack);
        return;
    default:
        command.process_unknown_opcode();
    }
}

void OperandStackAnalysis::fail(char const* text) const {
    throw_runtime_exception(nullptr, nullptr, text);
}

void OperandStackAnalysis::mark_next_command() {
    auto const next_index = cursor + 1;
    if (next_index >= command_count) {
        throw_runtime_exception(nullptr, nullptr, fall_off_the_end_text);
    }
    auto& next = (*commands)[static_cast<std::size_t>(cursor) + 1];
    if (next.reached) {
        if (next.stack_words != stack_words) {
            throw_runtime_exception(nullptr, nullptr, inconsistent_operand_stack_text);
        }
        return;
    }
    next.reached = true;
    next.pending = true;
    next.stack_words = stack_words;
    progress = true;
}

void OperandStackAnalysis::pop_word() {
    if (stack_words <= 0) {
        throw_runtime_exception(nullptr, nullptr, invalid_operand_stack_text);
    }
    stack_words = stack_words - 1;
}

void OperandStackAnalysis::mark_label(std::int32_t label) {
    for (auto& command : *commands) {
        if (command.opcode != Opcode::label || command.operand != label) {
            continue;
        }
        if (command.reached) {
            if (command.stack_words != stack_words) {
                throw_runtime_exception(nullptr, nullptr, inconsistent_operand_stack_text);
            }
            return;
        }
        command.reached = true;
        command.pending = true;
        command.stack_words = stack_words;
        return;
    }
    throw_runtime_exception(nullptr, nullptr, illegal_label_text);
}

std::int32_t OperandStackAnalysis::compute_max_local_words(bool has_unreached_tail, bool skip_scan) {
    if (!has_unreached_tail || skip_scan) {
        return max_local_words;
    }
    for (auto& command : *commands) {
        if (command.reached) {
            continue;
        }
        auto const operand = command.operand;
        switch (command.opcode) {
        case Opcode::iload_1: case Opcode::lload_0: case Opcode::fload_1: case Opcode::dload_0: case Opcode::aload_1: case Opcode::istore_1:
        case Opcode::lstore_0: case Opcode::fstore_1: case Opcode::dstore_0: case Opcode::astore_1:
            note_locals(2);
            break;
        case Opcode::iload_2: case Opcode::lload_1: case Opcode::fload_2: case Opcode::dload_1: case Opcode::aload_2: case Opcode::istore_2:
        case Opcode::lstore_1: case Opcode::fstore_2: case Opcode::dstore_1: case Opcode::astore_2:
            note_locals(3);
            break;
        case Opcode::iload_3: case Opcode::lload_2: case Opcode::fload_3: case Opcode::dload_2: case Opcode::aload_3: case Opcode::istore_3:
        case Opcode::lstore_2: case Opcode::fstore_3: case Opcode::dstore_2: case Opcode::astore_3:
            note_locals(4);
            break;
        case Opcode::iload_0: case Opcode::fload_0: case Opcode::aload_0: case Opcode::istore_0: case Opcode::fstore_0: case Opcode::astore_0:
            note_locals(1);
            break;
        case Opcode::lload_3: case Opcode::dload_3: case Opcode::lstore_3: case Opcode::dstore_3:
            note_locals(5);
            break;
        case Opcode::iload: case Opcode::fload: case Opcode::aload: case Opcode::istore: case Opcode::fstore: case Opcode::astore: case Opcode::iinc:
            note_locals(checked_local_word(operand) + 1);
            break;
        case Opcode::lload: case Opcode::dload: case Opcode::lstore: case Opcode::dstore:
            note_locals(checked_local_double_word(operand) + 2);
            break;
        default:
            break;
        }
    }
    return max_local_words;
}

void OperandStackAnalysis::run() {
    max_stack_words = 0;
    max_local_words = 0;
    auto& command_vector = *commands;
    command_count = static_cast<std::int32_t>(command_vector.size());
    if (command_count >= 1) {
        for (auto& command : command_vector) {
            command.stack_words = 0;
            command.reached = false;
            command.pending = false;
        }
    }
    cursor = -1;
    stack_words = 0;
    if (command_vector.empty()) {
        throw_runtime_exception(nullptr, nullptr, fall_off_the_end_text);
    }
    auto& first = command_vector.front();
    first.stack_words = 0;
    first.reached = true;
    first.pending = true;
    progress = false;
    bool progressed = false;
    while (true) {
        std::int32_t index = -1;
        auto found = false;
        if (progressed) {
            auto const previous = cursor;
            index = previous + 1;
            cursor = index;
            if (previous >= -1 && index < command_count) {
                progress = false;
                found = true;
            } else {
                cursor = -1;
                progress = false;
            }
        } else {
            cursor = -1;
        }
        if (!found) {
            if (command_count < 1) {
                return;
            }
            auto const begin = command_vector.data();
            for (std::int32_t position = 0; position < command_count; ++position) {
                if (begin[position].pending) {
                    cursor = position;
                    index = position;
                    found = true;
                    break;
                }
            }
            if (!found) {
                return;
            }
        }
        auto& command = command_vector[static_cast<std::size_t>(index)];
        command.pending = false;
        stack_words = command.stack_words;
        if (command.opcode > Opcode::tableswitch_header) {
            command.process_unknown_opcode();
        }
        process_command(command);
        progressed = progress;
    }
}

}
