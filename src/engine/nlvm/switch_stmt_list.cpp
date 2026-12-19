#include "engine/nlvm/switch_stmt_list.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/case_label_stmt.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::size_t CASE_VALUE_BUFFER_SIZE = 100;

constexpr std::int32_t TABLE_RANGE_LIMIT = 0xff;

struct CaseEntryLess {
    bool operator()(CaseEntry const& left, CaseEntry const& right) const {
        return left.value < right.value;
    }
};

bool covers_selector_range(ExpressionView const* selector, std::size_t case_count) {
    return (selector->value_type.has_descriptor_character('B') && case_count == UINT8_MAX) ||
           (selector->value_type.has_descriptor_character('C') && case_count == UINT16_MAX) ||
           (selector->value_type.has_descriptor_character('S') && case_count == UINT16_MAX) ||
           (selector->value_type.has_descriptor_character('I') && case_count == UINT32_MAX);
}
}

std::int32_t SwitchStmtList::selector_value(ConstantValue const& constant) const {
    if (selector->value_type.has_descriptor_character('B')) {
        return static_cast<std::int8_t>(constant.number.boolean());
    }
    if (selector->value_type.has_descriptor_character('S')) {
        return static_cast<std::int16_t>(constant.number.character());
    }
    if (selector->value_type.has_descriptor_character('I')) {
        return constant.number.integer;
    }
    if (selector->value_type.has_descriptor_character('C')) {
        return constant.number.character();
    }
    return 0;
}

SwitchStmtList::SwitchStmtList(SourceLocation const& location) : Statement(location) {
}

void SwitchStmtList::add_statement(Statement* added) {
    statements.push_back(added);
    added->parent = this;
    if (added->contains_declaration) {
        contains_declaration = true;
    }
}

SwitchStmtList* SwitchStmtList::query_switch_statement_list() {
    return this;
}

bool SwitchStmtList::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (default_index == -1 && !full_coverage && !selector_matches_single_case) {
        return false;
    }
    auto const case_count = case_entries.size();
    ASSERT(case_count < INT32_MAX);
    auto const statement_count = statements.size();
    ASSERT(statement_count < INT32_MAX);
    auto const statement_count_low = static_cast<std::int32_t>(statement_count);
    auto paths_assign = false;
    if (selector_matches_single_case) {
        if (case_count != 0) {
            for (std::size_t entry_position = 0; entry_position != case_count; ++entry_position) {
                if (case_entries[entry_position].value != selector_constant) {
                    continue;
                }
                auto const first_statement = static_cast<std::int64_t>(case_entries[entry_position].statement_index);
                if (static_cast<std::int32_t>(first_statement) >= statement_count_low) {
                    break;
                }
                for (auto position = first_statement; position != static_cast<std::int64_t>(statement_count_low); ++position) {
                    auto const* const child = statements[static_cast<std::size_t>(position)];
                    auto const breaks = child->breaks_before_assignment(compiler, variable);
                    if (breaks) {
                        return false;
                    }
                    if (child->assigns_definitely(compiler, variable)) {
                        return true;
                    }
                }
                break;
            }
        }
    } else if (case_count != 0) {
        for (std::size_t entry_position = 0; entry_position != case_count; ++entry_position) {
            auto const first_statement = static_cast<std::int64_t>(case_entries[entry_position].statement_index);
            if (static_cast<std::int32_t>(first_statement) >= statement_count_low) {
                return false;
            }
            auto assigned = false;
            auto position = first_statement;
            auto assigns = false;
            do {
                auto const* const child = statements[static_cast<std::size_t>(position)];
                if (child->breaks_before_assignment(compiler, variable)) {
                    return false;
                }
                assigns = child->assigns_definitely(compiler, variable);
                if (assigns) {
                    assigned = true;
                }
                ++position;
            } while (!assigns && position < static_cast<std::int64_t>(statement_count));
            if (!assigned) {
                return false;
            }
        }
        paths_assign = true;
    }
    if (full_coverage) {
        return paths_assign;
    }
    if (default_index == -1 || default_index >= statement_count_low) {
        return false;
    }
    auto position = static_cast<std::int64_t>(default_index);
    auto remaining = static_cast<std::uint32_t>(statement_count_low) - static_cast<std::uint32_t>(default_index);
    do {
        auto const* const child = statements[static_cast<std::size_t>(position)];
        if (child->breaks_before_assignment(compiler, variable)) {
            return false;
        }
        if (child->assigns_definitely(compiler, variable)) {
            return true;
        }
        ++position;
        --remaining;
    } while (remaining != 0);
    return false;
}

bool SwitchStmtList::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    ConstantValue constant;
    case_entries.clear();
    default_index = -1;
    full_coverage = false;
    selector_matches_single_case = false;
    resolve_passed = 1;
    compiler->push_flow_scope();
    for (auto* const child : statements) {
        if (child->starts_label_group()) {
            compiler->pop_flow_scope();
            compiler->push_flow_scope();
        }
        if (!child->resolve(compiler)) {
            resolve_passed = 0;
        }
    }
    compiler->pop_flow_scope();
    if (!statements.empty()) {
        auto* const first = statements.front();
        if (!first->starts_label_group()) {
            compiler->add_error(CompilerMessageCode::unreachable_statement, nullptr, first->location);
            resolve_passed = 0;
        }
    }
    auto const statement_count = statements.size();
    ASSERT(statement_count < INT32_MAX);
    if (statement_count != 0) {
        for (std::size_t index = 0; index != statement_count; ++index) {
            auto const* const child = statements[index];
            if (!child->completes_abruptly && !child->contains_break) {
                continue;
            }
            auto const next = index + 1;
            if (static_cast<std::int64_t>(next) >= static_cast<std::int64_t>(statement_count)) {
                continue;
            }
            auto* const following = statements[next];
            if (!following->starts_label_group()) {
                compiler->add_error(CompilerMessageCode::unreachable_statement, nullptr, following->location);
                resolve_passed = 0;
            }
        }
        for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(statement_count); ++index) {
            auto* const default_label = statements[index]->query_default_label();
            if (default_label == nullptr) {
                continue;
            }
            if (default_index != -1) {
                compiler->add_error(CompilerMessageCode::multiple_default_labels, nullptr, default_label->location);
                resolve_passed = 0;
                return false;
            }
            default_index = static_cast<std::int32_t>(index);
        }
    }
    if (resolve_passed == 0) {
        return false;
    }
    for (auto* const child : statements) {
        auto* const label = static_cast<CaseLabelStmt*>(child->query_case_label());
        if (label == nullptr) {
            continue;
        }
        auto* expression = label->expression;
        if (compiler->convert_for_assignment(&expression->location, &expression, &selector->value_type)) {
            label->expression = expression;
        } else {
            resolve_passed = 0;
        }
    }
    if (resolve_passed == 0) {
        return false;
    }
    auto const convert_count = statements.size();
    ASSERT(convert_count < INT32_MAX);
    case_entries.reserve(convert_count);
    if (static_cast<std::int32_t>(static_cast<std::uint32_t>(convert_count)) >= 1) {
        for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(convert_count); ++index) {
            auto* const label = static_cast<CaseLabelStmt*>(statements[index]->query_case_label());
            if (label == nullptr) {
                continue;
            }
            auto* const expression = label->expression;
            expression->compute_constant_value(compiler, &constant);
            auto const value = selector_value(constant);
            for (auto const& entry : case_entries) {
                if (entry.value == value) {
                    auto const text = std::to_string(value);
                    compiler->add_error(CompilerMessageCode::duplicate_case_constant, text.c_str(), expression->location);
                    resolve_passed = 0;
                }
            }
            case_entries.push_back({.value = value, .statement_index = static_cast<std::int32_t>(index)});
        }
    }
    if (covers_selector_range(selector, case_entries.size())) {
        full_coverage = true;
    }
    if (full_coverage && default_index != -1) {
        compiler->add_error(CompilerMessageCode::unreachable_case_label, nullptr, statements[static_cast<std::size_t>(default_index)]->location);
        resolve_passed = 0;
        return false;
    }
    if (resolve_passed == 0 || !selector->checked || case_entries.empty()) {
        return resolve_passed != 0;
    }
    selector_constant = 0;
    selector->compute_constant_value(compiler, &constant);
    selector_constant = selector_value(constant);
    auto found = false;
    for (auto const& entry : case_entries) {
        if (entry.value == selector_constant) {
            found = true;
            continue;
        }
        compiler->add_error(CompilerMessageCode::unreachable_case_label, nullptr,
                            statements[static_cast<std::size_t>(entry.statement_index)]->location);
        resolve_passed = 0;
    }
    if (default_index != -1 && found) {
        compiler->add_error(CompilerMessageCode::unreachable_case_label, nullptr, statements[static_cast<std::size_t>(default_index)]->location);
        resolve_passed = 0;
        return false;
    }
    if (found && case_entries.size() == 1) {
        selector_matches_single_case = true;
    }
    return resolve_passed != 0;
}

bool SwitchStmtList::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) {
    if (resolve_passed == 0) {
        return false;
    }
    std::vector<std::int32_t> labels;
    std::string case_text;
    std::int32_t default_label = *first_label;
    auto default_goes_to_break = true;
    if (default_index != -1 && statements.size() > static_cast<std::uint64_t>(static_cast<std::int64_t>(default_index))) {
        for (auto position = static_cast<std::size_t>(default_index); position != statements.size(); ++position) {
            auto* const child = statements[position];
            if (child->query_break() != nullptr) {
                break;
            }
            if (child->starts_label_group()) {
                continue;
            }
            default_goes_to_break = false;
            default_label = ++assembler->label_count;
            break;
        }
    }
    if (default_goes_to_break) {
        for (auto remaining = case_entries.size(); remaining != 0; --remaining) {
            auto const first_statement = static_cast<std::uint64_t>(static_cast<std::int64_t>(case_entries[remaining - 1].statement_index));
            auto removable = true;
            if (statements.size() > first_statement) {
                for (auto position = static_cast<std::size_t>(first_statement); position != statements.size(); ++position) {
                    auto* const child = statements[position];
                    if (child->query_break() != nullptr) {
                        break;
                    }
                    if (child->starts_label_group()) {
                        continue;
                    }
                    removable = false;
                    break;
                }
            }
            if (removable) {
                case_entries.erase(case_entries.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
            }
        }
    }
    std::sort(case_entries.begin(), case_entries.end(), CaseEntryLess{});
    auto const entry_count = case_entries.size();
    ASSERT(entry_count < UINT32_MAX);
    auto const entry_count_low = static_cast<std::uint32_t>(entry_count);
    labels.resize(entry_count);
    if (entry_count_low != 0) {
        for (std::uint32_t index = 0; index != entry_count_low; ++index) {
            labels[index] = ++assembler->label_count;
        }
    }
    SourceLocation const location = this->location;
    if (entry_count_low == 0) {
        assembler->append_command(IntermediateOpCode::pop, "empty switch", location);
    } else if (entry_count_low == 1) {
        assembler->add_push_int(case_entries[0].value, location);
        assembler->add_jump_command(default_label, IntermediateOpCode::if_int_not_equal, "check default case", location);
        assembler->add_jump_command(labels[0], IntermediateOpCode::jump, "goto single case", location);
    } else {
        auto const minimum = case_entries[0].value;
        auto const maximum = case_entries[entry_count_low - 1].value;
        auto const range = static_cast<std::uint32_t>(maximum) - static_cast<std::uint32_t>(minimum);
        auto use_table = false;
        if (range <= static_cast<std::uint32_t>(TABLE_RANGE_LIMIT)) {
            auto const density = static_cast<float>(entry_count_low) / static_cast<float>(range + 1);
            use_table = density >= 0.2f || entry_count_low >= 0x20;
        }
        if (!use_table) {
            assembler->add_lookup_switch(default_label, static_cast<std::int32_t>(entry_count), location, nullptr);
            for (std::uint32_t index = 0; index != entry_count_low; ++index) {
                assembler->add_lookup_switch_entry(case_entries[index].value, labels[index], location, nullptr);
            }
        } else {
            assembler->add_table_switch(default_label, minimum, maximum, location, nullptr);
            for (std::uint32_t offset = 0; offset != range + 1; ++offset) {
                auto const key = static_cast<std::int32_t>(offset + static_cast<std::uint32_t>(minimum));
                std::int32_t target = default_label;
                for (std::uint32_t index = 0; index != entry_count_low; ++index) {
                    if (case_entries[index].value == key) {
                        target = labels[index];
                        break;
                    }
                }
                assembler->add_jump_command(target, IntermediateOpCode::table_switch_entry, nullptr, location);
            }
        }
    }
    auto const statement_count = statements.size();
    ASSERT(statement_count < INT32_MAX);
    if (statement_count == 0) {
        return true;
    }
    auto generated = true;
    for (std::size_t index = 0; index != statement_count; ++index) {
        if (index == static_cast<std::uint32_t>(default_index)) {
            if (!default_goes_to_break) {
                assembler->add_jump_command(default_label, IntermediateOpCode::label, assembler->debug ? "default" : nullptr, location);
            }
        } else if (entry_count_low != 0) {
            for (std::size_t entry_position = 0; entry_position != entry_count_low; ++entry_position) {
                if (static_cast<std::uint32_t>(case_entries[entry_position].statement_index) != index) {
                    continue;
                }
                char const* comment = nullptr;
                if (assembler->debug) {
                    case_text.assign("case ");
                    std::array<char, CASE_VALUE_BUFFER_SIZE> buffer;
                    std::snprintf(buffer.data(), buffer.size(), "%d", case_entries[entry_position].value);
                    case_text.append(buffer.data());
                    comment = case_text.c_str();
                }
                assembler->add_jump_command(labels[static_cast<std::uint32_t>(entry_position)], IntermediateOpCode::label, comment, location);
                break;
            }
        }
        generated = statements[index]->generate_code(compiler, assembler, first_label, second_label) && generated;
    }
    return generated;
}

bool SwitchStmtList::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    return resolve_statements_body_calls(statements, compiler, is_constructor, depth, call_count);
}
}
