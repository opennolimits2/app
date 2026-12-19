#include "engine/nlvm/parser_context.hpp"

#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/nlvm/array_initializer_expression_view.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/field_variable_declaration.hpp"
#include "engine/nlvm/formal_parameter_declaration.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/initializer_block.hpp"
#include "engine/nlvm/instance_of_expression_view.hpp"
#include "engine/nlvm/local_variable_decl_stmt.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/new_array_expression_view.hpp"
#include "engine/nlvm/new_expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_import_statement.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/nlvm/nlvm_parser_tables.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/nlvm/scanner.hpp"
#include "engine/nlvm/statement.hpp"
#include "engine/nlvm/statement_list.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/symbol_list.hpp"
#include "engine/nlvm/variable_decl_item.hpp"
#include "engine/nlvm/variable_decl_item_list.hpp"
#include "engine/nlvm/vm_flex_lexer.hpp"
#include "engine/string_tools.hpp"
#include "engine/unicode.hpp"
#include "engine/utf8_encoding.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::nlvm {
namespace {
constexpr std::size_t SINCE_TEXT = 4;

constexpr std::uint8_t LAST_BLANK_CHARACTER = 0x20;

constexpr std::size_t DEPRECATED_PREFIX_LENGTH = 12;

constexpr std::size_t SINCE_PREFIX_LENGTH = 7;

constexpr std::size_t PARAMETER_PREFIX_LENGTH = 7;

constexpr std::size_t RETURN_PREFIX_LENGTH = 8;

constexpr std::size_t RESOURCE_FILE_PREFIX_LENGTH = 14;

bool starts_with_blank(std::string const& text) {
    return !text.empty() && static_cast<std::uint8_t>(text[0]) <= LAST_BLANK_CHARACTER;
}

void erase_leading_blanks(std::string& text) {
    while (starts_with_blank(text)) {
        text.erase(0, 1);
    }
}

void erase_line(std::vector<std::string>& lines, std::size_t index) {
    lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(index));
}
}

void ParserContext::scan_documentation() {
    auto& extras = source->extras;
    auto& documentation = extras.texts[0];
    if (documentation.empty()) {
        return;
    }
    if (documentation.back() == '*') {
        documentation.erase(documentation.size() - 1, 1);
    }
    std::vector<std::string> lines;
    std::string line;
    std::string parameter_name;
    for (auto const character : documentation) {
        auto const code = static_cast<std::uint8_t>(character);
        if (code == '\n') {
            if (!line.empty()) {
                lines.push_back(line);
                line.clear();
            }
            continue;
        }
        line.push_back(static_cast<char>(code > LAST_BLANK_CHARACTER ? code : LAST_BLANK_CHARACTER));
    }
    if (!line.empty()) {
        lines.push_back(line);
    }
    for (auto& entry : lines) {
        trim(entry);
    }
    for (auto& entry : lines) {
        if (!entry.empty() && entry[0] == '*') {
            entry.erase(0, 1);
        }
        erase_leading_blanks(entry);
    }
    for (auto index = lines.size(); index != 0; --index) {
        if (lines[index - 1].empty()) {
            erase_line(lines, index - 1);
        }
    }
    for (std::size_t index = 0; index < lines.size(); ++index) {
        auto& entry = lines[index];
        if (entry == "@deprecated") {
            erase_line(lines, index);
            extras.flags = (extras.flags & ApiDocumentationFlag::documentation_mask) | ApiDocumentationFlag::deprecated;
            break;
        }
        if (!starts_with(entry.c_str(), "@deprecated ")) {
            continue;
        }
        extras.flags = (extras.flags & ApiDocumentationFlag::documentation_mask) | ApiDocumentationFlag::deprecated;
        auto& deprecated = extras.texts[5];
        deprecated = entry;
        deprecated.erase(0, DEPRECATED_PREFIX_LENGTH);
        erase_line(lines, index);
        while (index < lines.size()) {
            auto& following = lines[index];
            if (following.empty() || starts_with(following.c_str(), "@")) {
                break;
            }
            deprecated.push_back(' ');
            deprecated.append(following);
            erase_line(lines, index);
        }
        break;
    }
    for (std::size_t index = 0; index < lines.size(); ++index) {
        if (lines[index] == "@nodocumentation") {
            erase_line(lines, index);
            extras.flags = (extras.flags & ApiDocumentationFlag::deprecation_mask) | ApiDocumentationFlag::no_documentation;
            break;
        }
    }
    for (auto index = lines.size(); index != 0; --index) {
        auto& entry = lines[index - 1];
        if (entry == "@since") {
            erase_line(lines, index - 1);
            extras.texts[SINCE_TEXT].clear();
            continue;
        }
        if (!starts_with(entry.c_str(), "@since ")) {
            continue;
        }
        auto& since = extras.texts[SINCE_TEXT];
        since = entry;
        since.erase(0, SINCE_PREFIX_LENGTH);
        trim(since);
        erase_line(lines, index - 1);
    }
    for (std::size_t index = 0; index < lines.size();) {
        auto& entry = lines[index];
        if (!starts_with(entry.c_str(), "@param ")) {
            ++index;
            continue;
        }
        entry.erase(0, PARAMETER_PREFIX_LENGTH);
        parameter_name.clear();
        erase_leading_blanks(entry);
        while (!entry.empty() && static_cast<std::uint8_t>(entry[0]) > LAST_BLANK_CHARACTER) {
            parameter_name.push_back(entry[0]);
            entry.erase(0, 1);
        }
        erase_leading_blanks(entry);
        extras.pairs.emplace_back(parameter_name, entry);
        erase_line(lines, index);
    }
    for (auto index = lines.size(); index != 0; --index) {
        auto& entry = lines[index - 1];
        if (!starts_with(entry.c_str(), "@return ")) {
            continue;
        }
        entry.erase(0, RETURN_PREFIX_LENGTH);
        trim(entry);
        extras.texts[3] = entry;
        erase_line(lines, index - 1);
        break;
    }
    for (std::size_t index = 0; index < lines.size();) {
        if (!starts_with(lines[index].c_str(), "@resourcefile ")) {
            ++index;
            continue;
        }
        line = lines[index];
        line.erase(0, RESOURCE_FILE_PREFIX_LENGTH);
        trim(line);
        extras.list.push_back(line);
        erase_line(lines, index);
    }
    if (!lines.empty()) {
        extras.texts[1] = lines[0];
        for (std::size_t index = 1; index < lines.size(); ++index) {
            auto& description = extras.texts[2];
            if (!description.empty()) {
                description.push_back(' ');
            }
            description.append(lines[index]);
        }
    }
    documentation.clear();
}

namespace {
constexpr std::int32_t final_state = 0x22;

constexpr std::int32_t empty_action = -0x144;

constexpr std::int32_t LAST_TABLE_INDEX = 0x7ae;

constexpr std::int32_t MAXIMUM_TOKEN = 0x15e;

constexpr std::int32_t EMPTY_TOKEN = -2;

constexpr std::int32_t TOKEN_SYMBOL_COUNT = 0x78;

constexpr std::size_t MAXIMUM_DEPTH = 10000;

constexpr std::int32_t accepted = 0;

constexpr std::int32_t ABORTED = 1;

struct LocationStart {
    std::int32_t line = 0;
    std::int32_t column = 0;
};
}

void ParserContext::reduce_rule(std::int32_t rule, ParserValue& result, ParserValue const* top, ParserLocation const* locations) {
    auto const value = [top](std::ptrdiff_t back) -> ParserValue const& { return *(top - back); };
    auto const location = [locations](std::ptrdiff_t back) { return locations - back; };
    auto const expression = [&](std::ptrdiff_t back) { return static_cast<ExpressionView*>(value(back).node); };
    auto const statement = [&](std::ptrdiff_t back) { return static_cast<Statement*>(value(back).node); };
    auto const symbol = [&](std::ptrdiff_t back) { return value(back).symbol; };
    auto const modifier = [&](std::ptrdiff_t back) { return value(back).modifiers; };
    switch (rule) {
        case 66:
        case 111:
        case 222:
            result.node = value(0).node;
            return;
        case 86:
        case 236:
            result.node = value(1).node;
            return;
        case 113:
            result.symbol = value(0).symbol;
            return;
        case 64:
            result.is_interface = false;
            return;
        case 65:
            result.is_interface = true;
            return;
        case 251:
            result.unary_operation = UnaryOperation::plus;
            return;
        case 294:
            result.assignment_operation = AssignmentOperation::assign;
            return;
        case 252:
            result.unary_operation = UnaryOperation::minus;
            return;
        case 295:
            result.assignment_operation = AssignmentOperation::multiply;
            return;
        case 104:
        case 160:
        case 162:
            result.node = nullptr;
            return;
        case 117:
        case 159:
        case 164: {
            auto* const list = static_cast<StatementList*>(statement_list(location(0)));
            result.node = prepend_statement(statement(0), list);
            return;
        }
        case 184:
        case 215:
        case 274:
            result.node = name_expression(location(0), symbol(0));
            return;
        case 271:
        case 272:
        case 273:
            result.node = cast_expression(location(3), expression(2), expression(0));
            return;
        case 2:
        case 100:
            result.dimensions = 0;
            return;
        case 52:
            result.modifiers = 1;
            return;
        case 237:
            result.dimensions = 1;
            return;
        case 92:
        case 105:
            add_error(CompilerMessageCode::unsupported_feature, "exceptions", location(3));
            return;
        case 148:
        case 149:
            result.node = if_else_statement(location(6), expression(4), statement(2), statement(0));
            return;
        case 151:
        case 152:
            result.node = while_statement(location(4), expression(2), statement(0));
            return;
        case 154:
        case 156:
            result.node = for_statement(location(6), statement(4), expression(3), statement(2), statement(0));
            return;
        case 155:
        case 157:
            result.node = for_statement(location(5), statement(3), expression(2), nullptr, statement(0));
            return;
        case 173:
        case 174:
            add_error(CompilerMessageCode::unsupported_feature, "exceptions", location(2));
            result.node = value(1).node;
            return;
        case 176:
        case 177:
            add_error(CompilerMessageCode::unsupported_feature, "synchronized block", location(4));
            result.node = value(0).node;
            return;
        case 206:
        case 207:
            result.node = dot_expression(location(2), expression(2), symbol(0));
            return;
        case 209:
        case 210: {
            auto* const type_expression = name_expression(location(2), symbol(2));
            auto* const class_name = class_keyword_name();
            result.node = dot_expression(location(1), type_expression, class_name);
            return;
        }
        case 219:
        case 234: {
            auto* const list = static_cast<ExpressionListView*>(argument_list());
            result.node = prepend_argument(expression(0), list);
            return;
        }
        case 245:
        case 248:
            result.node = unary_expression(location(1), value(1).unary_operation, expression(0));
            return;
        case 249:
            result.unary_operation = UnaryOperation::complement;
            return;
        case 297:
            result.assignment_operation = AssignmentOperation::modulo;
            return;
        case 250:
            result.unary_operation = UnaryOperation::logical_not;
            return;
        case 296:
            result.assignment_operation = AssignmentOperation::divide;
            return;
        case 275:
        case 276: {
            auto* const element_type = name_expression(location(1), symbol(1));
            result.node = array_type_expression(location(1), element_type, value(0).dimensions);
            return;
        }
        case 3:
            result.dimensions = value(0).dimensions;
            return;
        case 6: {
            auto* const list = static_cast<SymbolList*>(symbol_list(location(0)));
            result.node = prepend_symbol(symbol(0), list);
            return;
        }
        case 7:
            result.node = prepend_symbol(symbol(2), static_cast<SymbolList*>(value(0).node));
            return;
        case 8:
            result.symbol = bool_keyword_name();
            return;
        case 9:
            result.symbol = char_keyword_name();
            return;
        case 10:
            result.symbol = byte_keyword_name();
            return;
        case 11:
            result.symbol = short_keyword_name();
            return;
        case 12:
            result.symbol = int_keyword_name();
            return;
        case 13:
            result.symbol = long_keyword_name();
            return;
        case 14:
            result.symbol = float_keyword_name();
            return;
        case 15:
            result.symbol = double_keyword_name();
            return;
        case 16:
            result.symbol = void_keyword_name();
            return;
        case 27:
            set_resource(symbol(1));
            return;
        case 34:
            add_import(location(2), symbol(1), 0);
            return;
        case 35:
            add_import(location(4), symbol(3), 1);
            return;
        case 37:
            result.symbol = join_names(location(2), symbol(2), symbol(0));
            return;
        case 40:
            declare_class(location(4), modifier(4), value(3).is_interface, symbol(2), symbol(1), static_cast<SymbolList*>(value(0).node));
            return;
        case 41:
            declare_class(location(3), modifier(3), value(2).is_interface, symbol(1), symbol(0), nullptr);
            return;
        case 42:
            declare_class(location(3), modifier(3), value(2).is_interface, symbol(1), nullptr, static_cast<SymbolList*>(value(0).node));
            return;
        case 43:
            declare_class(location(2), modifier(2), value(1).is_interface, symbol(0), nullptr, nullptr);
            return;
        case 44:
            declare_class(location(3), 0, value(3).is_interface, symbol(2), symbol(1), static_cast<SymbolList*>(value(0).node));
            return;
        case 45:
            declare_class(location(2), 0, value(2).is_interface, symbol(1), symbol(0), nullptr);
            return;
        case 46:
            declare_class(location(2), 0, value(2).is_interface, symbol(1), nullptr, static_cast<SymbolList*>(value(0).node));
            return;
        case 47:
            declare_class(location(1), 0, value(1).is_interface, symbol(0), nullptr, nullptr);
            return;
        case 49:
            result.modifiers = combine_modifiers(location(0), modifier(1), modifier(0));
            return;
        case 50:
            result.modifiers = 0x400;
            return;
        case 51:
            result.modifiers = 0x10;
            return;
        case 53:
            result.modifiers = 4;
            return;
        case 54:
            result.modifiers = 2;
            return;
        case 55:
            result.modifiers = 8;
            return;
        case 56:
            add_error(CompilerMessageCode::unsupported_feature, "transient", location(0));
            result.modifiers = 0;
            return;
        case 57:
            add_error(CompilerMessageCode::unsupported_feature, "volatile", location(0));
            result.modifiers = 0;
            return;
        case 58:
            result.modifiers = 0x100;
            return;
        case 59:
            add_error(CompilerMessageCode::unsupported_feature, "synchronized", location(0));
            result.modifiers = 0;
            return;
        case 60:
            result.modifiers = 0x1000;
            return;
        case 61:
            result.modifiers = 0x8000;
            return;
        case 62:
            result.modifiers = 0x2000;
            return;
        case 63:
            result.modifiers = 0x10000;
            return;
        case 74:
            add_initializer_block(location(0), true, value(0).node);
            return;
        case 75:
            add_initializer_block(location(0), false, value(0).node);
            return;
        case 76:
            add_error(CompilerMessageCode::unsupported_feature, "nested classes", location(0));
            return;
        case 77:
            add_field_declarations(location(0), modifier(2), symbol(1), value(1).dimensions, static_cast<VariableDeclItemList*>(value(0).node));
            return;
        case 78:
            add_field_declarations(location(0), 0, symbol(1), value(1).dimensions, static_cast<VariableDeclItemList*>(value(0).node));
            return;
        case 79: {
            auto* const list = static_cast<VariableDeclItemList*>(variable_declaration_item_list(location(0)));
            result.node = prepend_variable_declaration_item(value(0).node, list);
            return;
        }
        case 80:
            result.node = prepend_variable_declaration_item(value(2).node, static_cast<VariableDeclItemList*>(value(0).node));
            return;
        case 81:
            result.node = variable_declaration_item(location(0), symbol(0), value(0).dimensions, nullptr);
            return;
        case 82:
            result.node = variable_declaration_item(location(2), symbol(2), value(2).dimensions, value(0).node);
            return;
        case 84:
            result.node = array_initializer_expression(location(1), nullptr);
            return;
        case 85:
            result.node = array_initializer_expression(location(2), nullptr);
            return;
        case 87:
            result.node = value(2).node;
            return;
        case 88:
            result.node = array_initializer_expression(location(0), expression(0));
            return;
        case 89:
            result.node = add_array_initializer_element(expression(2), expression(0));
            return;
        case 90:
            add_error(CompilerMessageCode::unsupported_feature, "exceptions", location(4));
            return;
        case 91:
            add_method(location(1), modifier(3), symbol(2), value(2).dimensions, symbol(1), value(1).parameters, value(0).node);
            return;
        case 93:
            add_method(location(1), 0, symbol(2), value(2).dimensions, symbol(1), value(1).parameters, value(0).node);
            return;
        case 94:
            result.parameters = static_cast<FormalParameterList*>(value(1).node);
            if (value(3).dimensions != 0) {
                add_error(CompilerMessageCode::syntax_error_with_text, "[]", location(3));
            }
            return;
        case 95:
            if (value(2).dimensions != 0) {
                add_error(CompilerMessageCode::syntax_error_with_text, "[]", location(2));
            }
            result.parameters = nullptr;
            return;
        case 96: {
            auto* const list = static_cast<FormalParameterList*>(formal_parameter_list());
            result.node = prepend_formal_parameter(value(0).node, list);
            return;
        }
        case 97:
            result.node = prepend_formal_parameter(value(2).node, static_cast<FormalParameterList*>(value(0).node));
            return;
        case 98:
            result.node = formal_parameter_declaration(location(1), 0, symbol(1), value(1).dimensions + value(0).dimensions, symbol(0));
            return;
        case 99:
            result.node = formal_parameter_declaration(location(1), 0x10, symbol(1), value(1).dimensions + value(0).dimensions, symbol(0));
            return;
        case 101:
            result.dimensions = value(1).dimensions + 1;
            return;
        case 106:
            add_constructor(location(1), modifier(2), symbol(1), value(1).parameters, value(0).node);
            return;
        case 107:
            add_error(CompilerMessageCode::unsupported_feature, "exceptions", location(2));
            return;
        case 108:
            add_constructor(location(1), 0, symbol(1), value(1).parameters, value(0).node);
            return;
        case 109:
            result.parameters = static_cast<FormalParameterList*>(value(1).node);
            return;
        case 110:
            result.parameters = nullptr;
            return;
        case 114:
            add_error(CompilerMessageCode::syntax_error_with_text, "{ expected", location(1));
            result.symbol = nullptr;
            return;
        case 115:
            result.node = compound_statement(location(2), statement(1));
            return;
        case 116:
            result.node = compound_statement(location(1), nullptr);
            return;
        case 118:
            result.node = prepend_statement(statement(1), static_cast<StatementList*>(value(0).node));
            return;
        case 121:
            result.node = local_variable_declaration(location(2), 0, symbol(2), value(2).dimensions, static_cast<VariableDeclItemList*>(value(1).node));
            return;
        case 122:
            result.node = local_variable_declaration(location(2), 0x10, symbol(2), value(2).dimensions, static_cast<VariableDeclItemList*>(value(1).node));
            return;
        case 142:
            result.node = empty_statement(location(0));
            return;
        case 143:
            add_error(CompilerMessageCode::unsupported_feature, "labels", location(0));
            result.node = empty_statement(location(1));
            return;
        case 144:
            result.node = case_label(location(2), expression(1));
            return;
        case 145:
            result.node = default_label(location(1));
            return;
        case 146:
            result.node = expression_statement(location(0), expression(0));
            return;
        case 147:
            result.node = if_else_statement(location(4), expression(2), statement(0), nullptr);
            return;
        case 150:
            result.node = switch_statement(location(4), expression(2), statement(0));
            return;
        case 153:
            result.node = do_while_statement(location(6), statement(5), expression(2));
            return;
        case 165:
            result.node = prepend_statement(statement(2), static_cast<StatementList*>(value(0).node));
            return;
        case 166:
            add_error(CompilerMessageCode::unsupported_feature, "break goto", location(1));
            result.node = empty_statement(location(2));
            return;
        case 167:
            result.node = break_statement(location(1));
            return;
        case 168:
            add_error(CompilerMessageCode::unsupported_feature, "continue goto", location(1));
            result.node = empty_statement(location(2));
            return;
        case 169:
            result.node = continue_statement(location(1));
            return;
        case 170:
            result.node = return_statement(location(2), expression(1));
            return;
        case 171:
            result.node = return_statement(location(1), nullptr);
            return;
        case 172:
            add_error(CompilerMessageCode::unsupported_feature, "exceptions", location(2));
            result.node = empty_statement(location(2));
            return;
        case 175:
            add_error(CompilerMessageCode::unsupported_feature, "exceptions", location(3));
            result.node = value(2).node;
            return;
        case 189:
            result.node = parentheses_expression(location(2), expression(1));
            return;
        case 196:
            result.node = constant_bool_expression(location(0), 1);
            return;
        case 197:
            result.node = constant_bool_expression(location(0), 0);
            return;
        case 198:
            result.node = constant_float_expression(location(0), symbol(0));
            return;
        case 199:
            result.node = constant_char_expression(location(0), symbol(0));
            return;
        case 200:
            result.node = hexadecimal_constant_expression(location(0), symbol(0));
            return;
        case 201:
            result.node = octal_constant_expression(location(0), symbol(0));
            return;
        case 202:
            result.node = decimal_constant_expression(location(0), symbol(0));
            return;
        case 203:
            result.node = constant_string_expression(location(0), symbol(0));
            return;
        case 204: {
            auto* const array = name_expression(location(3), symbol(3));
            result.node = array_access_expression(location(2), array, expression(1));
            return;
        }
        case 205:
            result.node = array_access_expression(location(3), expression(3), expression(1));
            return;
        case 208: {
            auto* const type_expression = name_expression(location(2), symbol(2));
            auto* const this_symbol = this_name();
            result.node = dot_expression(location(1), type_expression, this_symbol);
            return;
        }
        case 211:
            result.node = method_call_expression(location(2), expression(3), static_cast<ExpressionListView const*>(value(1).node));
            return;
        case 212:
            result.node = method_call_expression(location(1), expression(2), nullptr);
            return;
        case 216:
            result.node = name_expression(location(0), this_name());
            return;
        case 217:
            result.node = name_expression(location(0), super_name());
            return;
        case 218:
            result.node = name_expression(location(0), null_name());
            return;
        case 220:
            result.node = prepend_argument(expression(2), static_cast<ExpressionListView*>(value(0).node));
            return;
        case 225: {
            auto* const initializer = static_cast<ExpressionView*>(array_initializer_expression(location(1), nullptr));
            result.node = attach_array_initializer(expression(2), initializer);
            return;
        }
        case 226:
            add_error(CompilerMessageCode::unsupported_feature, "anonymous classes", location(1));
            result.node = constant_bool_expression(location(2), 0);
            return;
        case 227:
            result.node = attach_array_initializer(expression(3), expression(1));
            return;
        case 228:
            add_error(CompilerMessageCode::unsupported_feature, "anonymous classes", location(2));
            result.node = constant_bool_expression(location(3), 0);
            return;
        case 229:
            result.node = new_expression(location(4), symbol(3), static_cast<ExpressionListView const*>(value(1).node));
            return;
        case 230:
            result.node = new_expression(location(3), symbol(2), nullptr);
            return;
        case 231:
            result.node = new_array_expression(location(3), symbol(2), static_cast<ExpressionListView const*>(value(1).node), value(0).dimensions);
            return;
        case 232:
            result.node = new_array_expression(location(2), symbol(1), static_cast<ExpressionListView const*>(value(0).node), 0);
            return;
        case 233:
            result.node = new_array_expression(location(2), symbol(1), nullptr, value(0).dimensions);
            return;
        case 235:
            result.node = prepend_argument(expression(1), static_cast<ExpressionListView*>(value(0).node));
            return;
        case 238:
            result.dimensions = value(1).dimensions + 1;
            return;
        case 241:
            result.node = postfix_expression(location(1), expression(1), IncrementOperation::increment);
            return;
        case 242:
            result.node = postfix_expression(location(1), expression(1), IncrementOperation::decrement);
            return;
        case 243:
            result.node = prefix_expression(location(1), IncrementOperation::increment, expression(0));
            return;
        case 244:
            result.node = prefix_expression(location(1), IncrementOperation::decrement, expression(0));
            return;
        case 254:
            result.node = relational_expression(location(1), RelationalOperation::less, expression(2), expression(0));
            return;
        case 255:
            result.node = relational_expression(location(1), RelationalOperation::greater, expression(2), expression(0));
            return;
        case 256:
            result.node = relational_expression(location(1), RelationalOperation::less_equal, expression(2), expression(0));
            return;
        case 257:
            result.node = relational_expression(location(1), RelationalOperation::greater_equal, expression(2), expression(0));
            return;
        case 258:
            result.node = instance_of_expression(location(1), expression(2), symbol(0), value(0).dimensions);
            return;
        case 260:
            result.node = shift_expression(location(1), expression(2), ShiftOperation::shift_left, expression(0));
            return;
        case 261:
            result.node = shift_expression(location(1), expression(2), ShiftOperation::shift_right, expression(0));
            return;
        case 262:
            result.node = shift_expression(location(1), expression(2), ShiftOperation::unsigned_shift_right, expression(0));
            return;
        case 264:
            result.node = additive_expression(location(1), AdditiveOperation::add, expression(2), expression(0));
            return;
        case 265:
            result.node = additive_expression(location(1), AdditiveOperation::subtract, expression(2), expression(0));
            return;
        case 267:
            result.node = multiplicative_expression(location(1), MultiplicativeOperation::multiply, expression(2), expression(0));
            return;
        case 268:
            result.node = multiplicative_expression(location(1), MultiplicativeOperation::divide, expression(2), expression(0));
            return;
        case 269:
            result.node = multiplicative_expression(location(1), MultiplicativeOperation::modulo, expression(2), expression(0));
            return;
        case 278:
            result.node = equality_expression(location(1), EqualityOperation::equal, expression(2), expression(0));
            return;
        case 279:
            result.node = equality_expression(location(1), EqualityOperation::not_equal, expression(2), expression(0));
            return;
        case 281:
            result.node = bitwise_expression(location(1), expression(2), BitwiseOperation::bitwise_and, expression(0));
            return;
        case 283:
            result.node = bitwise_expression(location(1), expression(2), BitwiseOperation::bitwise_xor, expression(0));
            return;
        case 285:
            result.node = bitwise_expression(location(1), expression(2), BitwiseOperation::bitwise_or, expression(0));
            return;
        case 287:
            result.node = logic_and_expression(location(1), expression(2), expression(0));
            return;
        case 289:
            result.node = logic_or_expression(location(1), expression(2), expression(0));
            return;
        case 291:
            result.node = conditional_expression(location(3), expression(4), expression(2), expression(0));
            return;
        case 293:
            result.node = assignment_expression(location(1), value(1).assignment_operation, expression(2), expression(0));
            return;
        case 298:
            result.assignment_operation = AssignmentOperation::add;
            return;
        case 299:
            result.assignment_operation = AssignmentOperation::subtract;
            return;
        case 300:
            result.assignment_operation = AssignmentOperation::shift_left;
            return;
        case 301:
            result.assignment_operation = AssignmentOperation::shift_right;
            return;
        case 302:
            result.assignment_operation = AssignmentOperation::unsigned_shift_right;
            return;
        case 303:
            result.assignment_operation = AssignmentOperation::bitwise_and;
            return;
        case 304:
            result.assignment_operation = AssignmentOperation::bitwise_xor;
            return;
        case 305:
            result.assignment_operation = AssignmentOperation::bitwise_or;
            return;
        default:
            return;
    }
}

void ParserContext::report_syntax_error(ParserLocation const* location, char const* message) {
    auto const error_location = location->source_location();
    if (compare_case_insensitive(message, "syntax error") != 0) {
        compiler->add_internal_error(message, error_location);
        return;
    }
    compiler->add_error(CompilerMessageCode::syntax_error, nullptr, error_location);
}

bool ParserContext::parse_source() {
    read_position = 0;
    return run_grammar() == 0;
}

std::int32_t ParserContext::run_grammar() {
    auto const& tables = NlvmParserTables::instance();
    std :: size_t depth = 200;
    std::vector<std::int16_t> states(depth);
    std::vector<ParserValue> values(depth);
    std::vector<ParserLocation> locations(depth);
    ParserValue token_value;
    ParserLocation token_location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    locations[0] = token_location;
    std::int32_t error_status = 0;
    std::int32_t state = 0;
    std::int32_t token = EMPTY_TOKEN;
    std::size_t top = 0;
    for (;;) {
        states[top] = static_cast<std::int16_t>(state);
        if (top >= depth - 1) {
            if (depth > MAXIMUM_DEPTH - 1) {
                report_syntax_error(&token_location, "memory exhausted");
                return 2;
            }
            depth = std::min(depth * 2, MAXIMUM_DEPTH);
            states.resize(depth);
            values.resize(depth);
            locations.resize(depth);
            if (depth <= top + 1) {
                return ABORTED;
            }
        }
        if (state == final_state) {
            return accepted;
        }
        auto const action = std::int32_t{tables.actions[state]};
        auto rule = std::int32_t{0};
        auto reduces = false;
        auto recovers = false;
        LocationStart error_start;
        if (action != empty_action) {
            if (token == EMPTY_TOKEN) {
                auto* const token_scanner = scanner.get();
                token = token_scanner->scan();
                token_value = {.symbol = token_scanner->token_symbol};
                token_location = token_scanner->token_location;
            }
            auto symbol = std::int32_t{0};
            if (token < 1) {
                token = 0;
            } else if (token == 0x100) {
                token = 0x101;
                error_start = {.line = token_location.first_line, .column = token_location.first_column};
                recovers = true;
            } else {
                symbol = token > MAXIMUM_TOKEN ? 2 : std::int32_t{tables.translations[token]};
            }
            if (!recovers) {
                auto const index = symbol + action;
                if (static_cast<std::uint32_t>(index) <= static_cast<std::uint32_t>(LAST_TABLE_INDEX) && tables.checks[index] == symbol) {
                    auto const entry = std::int32_t{tables.entries[index]};
                    if (entry > 0) {
                        if (error_status != 0) {
                            --error_status;
                        }
                        ++top;
                        values[top] = token_value;
                        locations[top] = token_location;
                        token = EMPTY_TOKEN;
                        state = entry;
                        continue;
                    }
                    rule = -entry;
                    reduces = true;
                }
            }
        }
        if (!recovers && !reduces) {
            rule = tables.default_rules[state];
            if (rule == 0) {
                if (error_status == 0) {
                    report_syntax_error(&token_location, "syntax error");
                } else if (error_status == 3) {
                    if (token < 1) {
                        if (token == 0) {
                            return ABORTED;
                        }
                    } else {
                        token = EMPTY_TOKEN;
                    }
                }
                error_start = {.line = token_location.first_line, .column = token_location.first_column};
                recovers = true;
            }
        }
        if (recovers) {
            auto pact = action;
            for (;;) {
                if (pact >= -1 && static_cast<std::uint16_t>(tables.checks[pact + 1]) == 1 && tables.entries[pact + 1] > 0) {
                    break;
                }
                if (top == 0) {
                    return ABORTED;
                }
                error_start = {.line = locations[top].first_line, .column = locations[top].first_column};
                --top;
                pact = tables.actions[static_cast<std::uint16_t>(states[top])];
            }
            auto const shifted = std::int32_t{tables.entries[pact + 1]};
            ++top;
            values[top] = token_value;
            locations[top] = {.first_line = error_start.line,
                              .first_column = error_start.column,
                              .last_line = token_location.last_line,
                              .last_column = token_location.last_column};
            error_status = 3;
            state = shifted & 0xffff;
            continue;
        }
        auto const length = std::ptrdiff_t{tables.rule_lengths[rule]};
        auto result = values[top + 1 - length];
        ParserLocation result_location;
        if (rule == 0) {
            result_location = {.first_line = locations[top].last_line,
                               .first_column = locations[top].last_column,
                               .last_line = locations[top].last_line,
                               .last_column = locations[top].last_column};
        } else {
            auto const& first = locations[top + 1 - length];
            result_location = {.first_line = first.first_line,
                               .first_column = first.first_column,
                               .last_line = locations[top].last_line,
                               .last_column = locations[top].last_column};
            reduce_rule(rule, result, &values[top], &locations[top]);
        }
        top -= static_cast<std::size_t>(length);
        ++top;
        values[top] = result;
        locations[top] = result_location;
        auto const nonterminal = std::int32_t{tables.rule_symbols[rule]} - TOKEN_SYMBOL_COUNT;
        auto const exposed = std::int32_t{states[top - 1]};
        auto const index = std::int32_t{tables.goto_offsets[nonterminal]} + exposed;
        if (static_cast<std::uint32_t>(index) <= static_cast<std::uint32_t>(LAST_TABLE_INDEX) &&
            static_cast<std::uint16_t>(tables.checks[index]) == static_cast<std::uint16_t>(exposed)) {
            state = tables.entries[index];
        } else {
            state = tables.default_gotos[nonterminal];
        }
    }
}

void ParserContext::append_import(ImportStmt* statement) {
    if (last_import != nullptr) {
        last_import->next_import = statement;
    } else if (first_import == nullptr) {
        first_import = statement;
    }
    last_import = statement;
}

void ParserContext::add_error(CompilerMessageCode code, char const* text, ParserLocation const* location) {
    compiler->add_error(code, text, location->source_location());
}

void ParserContext::set_resource(Symbol* replacement) {
    if (source->resource.get() != replacement) {
        source->resource = IntrusivePointer<Symbol>::retained(replacement);
    }
}

void ParserContext::add_import(ParserLocation const* location, Symbol* name, std::uint8_t wildcard) {
    auto* const statement = compiler->create_object<ImportStmt>(location->source_location(), name, wildcard);
    append_import(statement);
}

void ParserContext::declare_class(ParserLocation const* location, std::int32_t modifiers, bool interface_flag, Symbol* name,
                                  Symbol* super_name_value, SymbolList* implemented_symbols) {
    auto* const parser_source = source.get();
    auto const class_location = location->source_location();
    if (result != nullptr) {
        compiler->add_error(CompilerMessageCode::multiple_class_definitions, nullptr, class_location);
    } else {
        if (parser_source->resource == nullptr) {
            set_resource(compiler->intern_name(""));
        }
        auto* const language_name = compiler->intern_name("nlvm.lang");
        auto* const statement = compiler->create_object<ImportStmt>(class_location, language_name, 1);
        append_import(statement);
        scan_documentation();
        result = compiler->create_object<ClassDeclaration>(class_location, &parser_source->path, &parser_source->base_path, parser_source->resource.get(),
                                                           &parser_source->package_name, first_import, modifiers, interface_flag, name,
                                                           super_name_value, implemented_symbols, &parser_source->extras);
        result->documented = documented;
    }
    parser_source->extras.reset();
}

void ParserContext::add_field_declarations(ParserLocation const* location, std::int32_t modifiers, Symbol* type_name, std::int32_t dimensions,
                                           VariableDeclItemList* items) {
    auto* const parser_source = source.get();
    scan_documentation();
    if (result != nullptr) {
        auto* const type_expression = name_expression(location, type_name);
        for (auto* const entry : items->items) {
            auto* const item = static_cast<VariableDeclItem*>(entry);
            auto const item_dimensions = item->dimension_count;
            if (item->initializer != nullptr) {
                static_cast<ExpressionView*>(item->initializer)->check(compiler);
            }
            auto const field_dimensions = item_dimensions + dimensions;
            auto* const field = compiler->create_object<FieldVariableDeclaration>(item->location, modifiers, type_expression, field_dimensions,
                                                                                  item->name.get(), item->initializer, &parser_source->extras);
            result->add_field_declaration(field);
        }
    }
    parser_source->extras.reset();
}

void ParserContext::add_initializer_block(ParserLocation const* location, bool static_flag, ASTObject* body) {
    auto* const parser_source = source.get();
    scan_documentation();
    if (result != nullptr) {
        auto* const block = compiler->create_object<InitializerBlock>(location->source_location(), static_flag, body, &parser_source->extras);
        result->add_initializer_block(block);
    }
    parser_source->extras.reset();
}

void ParserContext::add_method(ParserLocation const* location, std::int32_t modifiers, Symbol* return_type_name,
                               std::int32_t return_dimensions, Symbol* name, FormalParameterList* parameters, ASTObject* body) {
    auto* const parser_source = source.get();
    scan_documentation();
    if (result != nullptr) {
        auto* const return_type = name_expression(location, return_type_name);
        current_method = compiler->create_object<MethodDeclaration>(location->source_location(), false, modifiers, return_type, return_dimensions,
                                                                    name, parameters, body, &parser_source->extras);
        result->add_method_declaration(current_method);
    }
    parser_source->extras.reset();
}

void ParserContext::add_constructor(ParserLocation const* location, std::int32_t modifiers, Symbol* name, FormalParameterList* parameters,
                                    ASTObject* body) {
    auto* const parser_source = source.get();
    scan_documentation();
    if (result != nullptr) {
        current_method = compiler->create_object<MethodDeclaration>(location->source_location(), true, modifiers, nullptr, 0, name, parameters, body,
                                                                    &parser_source->extras);
        result->add_method_declaration(current_method);
    }
    parser_source->extras.reset();
}

ASTObject* ParserContext::local_variable_declaration(ParserLocation const* location, std::int32_t modifiers, Symbol* type_name,
                                                     std::int32_t dimensions, VariableDeclItemList* items) {
    auto* const owner = compiler;
    auto const declaration_location = location->source_location();
    auto* const type_expression = name_expression(location, type_name);
    auto* const statement =
        compiler->create_object<LocalVariableDeclStmt>(owner, declaration_location, modifiers, static_cast<ASTObject*>(type_expression), dimensions, items);
    return static_cast<ASTObject*>(statement);
}

StatementList* ParserContext::prepend_statement(Statement* statement, StatementList* list) {
    list->prepend_statement(statement);
    return list;
}

ASTObject* ParserContext::new_expression(ParserLocation const* location, Symbol* type_name, ExpressionListView const* arguments) {
    auto* const type = name_expression(location, type_name);
    return compiler->create_object<NewExpressionView>(location->source_location(), type, arguments);
}

ASTObject* ParserContext::new_array_expression(ParserLocation const* location, Symbol* type_name, ExpressionListView const* dimensions,
                                               std::int32_t extra_dimensions) {
    auto* const type = name_expression(location, type_name);
    return compiler->create_object<NewArrayExpressionView>(location->source_location(), type, dimensions, extra_dimensions);
}

ExpressionView* ParserContext::add_array_initializer_element(ExpressionView* initializer, ExpressionView* element) {
    if (initializer != nullptr) {
        auto* const array = dynamic_cast<ArrayInitializerExpressionView*>(initializer);
        if (array != nullptr) {
            array->append(element);
            return array;
        }
    }
    compiler->add_internal_error("not array initializer", SourceLocation{});
    return initializer;
}

ExpressionView* ParserContext::attach_array_initializer(ExpressionView* new_array, ExpressionView* initializer) {
    if (initializer != nullptr) {
        auto* const array_initializer = dynamic_cast<ArrayInitializerExpressionView*>(initializer);
        if (array_initializer != nullptr) {
            if (new_array != nullptr) {
                auto* const array = dynamic_cast<NewArrayExpressionView*>(new_array);
                if (array != nullptr) {
                    array->initializer = array_initializer;
                    return new_array;
                }
            }
            compiler->add_internal_error("not new array", SourceLocation{});
            return new_array;
        }
    }
    compiler->add_internal_error("not array initializer", SourceLocation{});
    return new_array;
}

ASTObject* ParserContext::instance_of_expression(ParserLocation const* location, ExpressionView* operand, Symbol* type_name,
                                                 std::int32_t dimensions) {
    auto* const type = name_expression(location, type_name);
    return compiler->create_object<InstanceOfExpressionView>(location->source_location(), operand, type, dimensions);
}

VariableDeclItemList* ParserContext::prepend_variable_declaration_item(ASTObject* item, VariableDeclItemList* list) {
    list->prepend(item);
    return list;
}

ASTObject* ParserContext::argument_list() {
    return compiler->create_object<ExpressionListView>();
}

ExpressionListView* ParserContext::prepend_argument(ExpressionView* argument, ExpressionListView* list) {
    list->prepend(argument);
    return list;
}

ASTObject* ParserContext::formal_parameter_list() {
    return compiler->create_object<FormalParameterList>();
}

FormalParameterList* ParserContext::prepend_formal_parameter(ASTObject* parameter, FormalParameterList* list) {
    list->prepend(parameter);
    return list;
}

ASTObject* ParserContext::formal_parameter_declaration(ParserLocation const* location, std::int32_t modifiers, Symbol* type_name,
                                                       std::int32_t dimensions, Symbol* name) {
    auto* const type = name_expression(location, type_name);
    return compiler->create_object<FormalParameterDeclaration>(location->source_location(), modifiers, static_cast<ASTObject*>(type), dimensions, name);
}

std::int32_t ParserContext::combine_modifiers(ParserLocation const* location, std::int32_t existing, std::int32_t added) {
    auto const modifier_location = location->source_location();
    if ((added & existing) != 0) {
        char const* name = nullptr;
        if ((added & 0x10) != 0) {
            name = "final";
        } else if ((added & 0x8) != 0) {
            name = "static";
        } else if ((added & 0x1) != 0) {
            name = "public";
        } else if ((added & 0x2) != 0) {
            name = "private";
        } else if ((added & 0x4) != 0) {
            name = "protected";
        } else if ((added & 0xb000) == 0) {
            compiler->add_internal_error("unknown modifier flag", modifier_location);
        }
        if (name != nullptr) {
            compiler->add_error(CompilerMessageCode::repeated_modifier, name, modifier_location);
        }
    }
    auto const combined = added | existing;
    if ((combined & 0x5) == 0x5) {
        compiler->add_error(CompilerMessageCode::invalid_modifier_combination, "public and protected", modifier_location);
    }
    if ((combined & 0x3) == 0x3) {
        compiler->add_error(CompilerMessageCode::invalid_modifier_combination, "public and private", modifier_location);
    }
    if ((combined & 0x6) == 0x6) {
        compiler->add_error(CompilerMessageCode::invalid_modifier_combination, "protected and private", modifier_location);
    }
    return combined;
}

Symbol* ParserContext::join_names(ParserLocation const*, Symbol* first, Symbol* second) {
    auto* const parser_source = source.get();
    parser_source->token_text = first->name;
    parser_source->token_text.push_back('.');
    parser_source->token_text.append(second->name);
    return compiler->intern_string(parser_source->token_text);
}

SymbolList* ParserContext::prepend_symbol(Symbol* symbol, SymbolList* list) {
    list->prepend(symbol);
    return list;
}

Symbol* ParserContext::null_name() const {
    return compiler->null_name;
}

Symbol* ParserContext::this_name() const {
    return compiler->this_name;
}

Symbol* ParserContext::class_keyword_name() const {
    return compiler->class_keyword_name;
}

Symbol* ParserContext::super_name() const {
    return compiler->super_name;
}

Symbol* ParserContext::void_keyword_name() const {
    return compiler->primitive_names[0];
}

Symbol* ParserContext::int_keyword_name() const {
    return compiler->primitive_names[1];
}

Symbol* ParserContext::bool_keyword_name() const {
    return compiler->primitive_names[2];
}

Symbol* ParserContext::byte_keyword_name() const {
    return compiler->primitive_names[3];
}

Symbol* ParserContext::short_keyword_name() const {
    return compiler->primitive_names[4];
}

Symbol* ParserContext::float_keyword_name() const {
    return compiler->primitive_names[5];
}

Symbol* ParserContext::double_keyword_name() const {
    return compiler->primitive_names[6];
}

Symbol* ParserContext::char_keyword_name() const {
    return compiler->primitive_names[7];
}

Symbol* ParserContext::long_keyword_name() const {
    return compiler->primitive_names[8];
}

namespace {
constexpr std::int32_t ASCII_LIMIT = 0x7f;

constexpr std::int32_t NEWLINE = 10;

constexpr std::uint32_t unicode_mask = 0xffff;

constexpr std::int32_t HEXADECIMAL_DIGIT_COUNT = 6;

enum class EscapeState {
    plain,
    backslash_read,
    marker_read,
    first_digit_read,
    second_digit_read,
    third_digit_read,
};

bool is_hexadecimal_digit(std::uint8_t character, std::int32_t* value) {
    if (static_cast<std::uint32_t>(character) - '0' < 10) {
        *value = character - '0';
        return true;
    }
    if (static_cast<std::uint32_t>(character) - 'A' < HEXADECIMAL_DIGIT_COUNT) {
        *value = character - 'A' + 10;
        return true;
    }
    if (static_cast<std::uint32_t>(character) - 'a' < HEXADECIMAL_DIGIT_COUNT) {
        *value = character - 'a' + 10;
        return true;
    }
    return false;
}
}

ParserContext::ParserContext() : source(std::make_unique<ParserSource>()) {
    reset();
}

void ParserContext::reset() {
    auto* const parser_source = source.get();
    documented = true;
    parser_source->text.clear();
    read_position = 0;
    parser_source->path.clear();
    parser_source->package_name.clear();
    parser_source->base_path.path.clear();
    parser_source->base_path.is_class_root = false;
    parser_source->extras.reset();
}

ParserContext::~ParserContext() {
    reset();
    scanner.reset();
    source.reset();
}

ClassDeclaration* ParserContext::release_result() {
    scanner.reset();
    auto* const declaration = result;
    result = nullptr;
    current_method = nullptr;
    return declaration;
}

bool ParserContext::open_source(FilePath const& path, std::string const& package_name_text, ClassSourcePath const& base, bool latin1) {
    reset();
    scanner.reset();
    auto* const parser_source = source.get();
    parser_source->base_path.path.assign(base.path);
    parser_source->base_path.is_class_root = base.is_class_root;
    parser_source->path.assign(path);
    parser_source->package_name.assign(package_name_text);
    IntrusivePointer<File> file = open_file(path);
    auto const opened = file != nullptr;
    if (opened) {
        scanner = std::make_unique<Scanner>();
        scanner->context = this;
        read_source_text(file.get(), latin1);
    } else {
        std::string path_text;
        path.get_text(path_text);
        compiler->add_error(CompilerMessageCode::file_not_found, path_text.c_str(), SourceLocation{.line = 0, .column = 0});
    }
    return opened;
}

void ParserContext::read_source_text(File* file, bool latin1) {
    auto* const parser_source = source.get();
    auto& text = parser_source->text;
    if (!file->open_for_reading()) {
        std::string path_text;
        file->path().get_text(path_text);
        compiler->add_error(CompilerMessageCode::cannot_open_file, path_text.c_str(), SourceLocation{.line = 0, .column = 0});
        return;
    }
    std::array<char, 7> escape{};
    std::int32_t line = 1;
    auto const reserved = static_cast<std::size_t>(static_cast<double>(file->size()) * 1.1);
    text.reserve(reserved);
    auto const append_encoded = [&text](std::int32_t code_point) {
        Utf8Encoding encoding;
        auto const count = encoding.encode(code_point);
        for (std::int32_t index = 0; index < count; ++index) {
            text.push_back(static_cast<char>(encoding.bytes[static_cast<std::size_t>(index)]));
        }
    };
    auto state = EscapeState::plain;
    auto character = file->read_character();
    while (character != -1) {
        switch (state) {
        case EscapeState::plain:
            if (character == 0x5c) {
                state = EscapeState::backslash_read;
                break;
            }
            if (latin1 && character > ASCII_LIMIT) {
                append_encoded(static_cast<std::int32_t>(latin1_to_unicode(static_cast<char>(character)) & unicode_mask));
                break;
            }
            if (character == NEWLINE) {
                ++line;
            }
            text.push_back(static_cast<char>(character));
            break;
        case EscapeState::backslash_read:
            if (character != 0x75) {
                text.push_back('\\');
                text.push_back(static_cast<char>(character));
                state = EscapeState::plain;
                break;
            }
            escape[0] = '\\';
            escape[1] = 'u';
            escape[2] = 0;
            state = EscapeState::marker_read;
            break;
        case EscapeState::marker_read:
            escape[2] = static_cast<char>(character);
            escape[3] = 0;
            state = EscapeState::first_digit_read;
            break;
        case EscapeState::first_digit_read:
            escape[3] = static_cast<char>(character);
            escape[4] = 0;
            state = EscapeState::second_digit_read;
            break;
        case EscapeState::second_digit_read:
            escape[4] = static_cast<char>(character);
            escape[5] = 0;
            state = EscapeState::third_digit_read;
            break;
        case EscapeState::third_digit_read: {
            escape[5] = static_cast<char>(character);
            state = EscapeState::plain;
            std::array<std::int32_t, 4> digits{};
            auto const valid = escape[0] == '\\' && escape[1] == 'u' && is_hexadecimal_digit(static_cast<std::uint8_t>(escape[2]), &digits[0]) &&
                               is_hexadecimal_digit(static_cast<std::uint8_t>(escape[3]), &digits[1]) &&
                               is_hexadecimal_digit(static_cast<std::uint8_t>(escape[4]), &digits[2]) &&
                               is_hexadecimal_digit(static_cast<std::uint8_t>(character), &digits[3]);
            if (!valid) {
                compiler->add_error(CompilerMessageCode::invalid_unicode_escape, escape.data(), SourceLocation{.line = line, .column = 0});
                break;
            }
            auto const code_point = static_cast<std::int32_t>(
                static_cast<std::uint32_t>(((digits[0] * 16 + digits[1]) * 16 + digits[2]) * 16 + digits[3]) & unicode_mask);
            if (code_point == NEWLINE) {
                ++line;
            }
            append_encoded(code_point);
            break;
        }
        }
        character = file->read_character();
    }
    if (state == EscapeState::backslash_read) {
        text.push_back('\\');
    } else if (state != EscapeState::plain) {
        compiler->add_error(CompilerMessageCode::invalid_unicode_escape, escape.data(), SourceLocation{.line = line, .column = 0});
    }
    file->close();
}
}
