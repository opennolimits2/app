#include "engine/preprocessor/impl.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/material_shader.hpp"
#include "engine/preprocessor/block_reader.hpp"
#include "engine/preprocessor/preprocessor.hpp"
#include "engine/preprocessor/preprocessor_internal.hpp"
#include "engine/preprocessor/scratch_string.hpp"
#include "engine/preprocessor/source_entry.hpp"
#include "engine/preprocessor/tokenizer.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_file.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::preprocessor {
namespace {
constexpr std::size_t MAXIMUM_SOURCES = 0x100;

constexpr std::size_t BUFFER_SLACK = 10;
}

Impl::~Impl() = default;

void Impl::reset() {
    has_error = false;
    error_message.clear();
    warnings.clear();
}

void Impl::record_error(Location const& location, char const* message) {
    if (has_error) {
        return;
    }
    auto const* text = std::strcmp(message, "syntax error") == 0 ? "Syntax error" : message;
    auto const index = static_cast<std::uint64_t>(static_cast<std::int64_t>(location.source_index) - 1);
    if (location.source_index == 0 || index >= source_files.size() || source_files[index] == nullptr) {
        error_message.assign(text);
        if (location.line != 0 && reports_line) {
            error_message.append(" in line ");
            error_message.append(std::to_string(location.line));
        }
        has_error = true;
        return;
    }
    source_files[index]->get_text(error_message);
    if (starts_with(text, error_message.c_str())) {
        error_message.assign(text);
        has_error = true;
        return;
    }
    if (location.line != 0) {
        error_message.append("(");
        error_message.append(std::to_string(location.line));
        error_message.append(")");
    }
    error_message.append(" : ");
    error_message.append(text);
    has_error = true;
}

void Impl::record_error_text(Location const& location, std::string const& message) {
    record_error(location, message.c_str());
}

void Impl::record_error_format(Location const& location, char const* format, ...) {
    if (has_error) {
        return;
    }
    std::va_list arguments;
    va_start(arguments, format);
    std::string text;
    format_text_arguments(text, format, arguments);
    va_end(arguments);
    record_error(location, text.c_str());
}

void Impl::register_source(FilePath const& path) {
    if (path.text.empty()) {
        source_index = 0;
        return;
    }
    for (std::size_t index = 0; index < source_files.size(); ++index) {
        if (source_files[index]->text == path.text) {
            source_index = static_cast<std::int32_t>(index) + 1;
            return;
        }
    }
    source_files.push_back(std::make_unique<FilePath>(path));
    source_index = static_cast<std::int32_t>(source_files.size());
}

FilePath const* Impl::current_file() const {
    if (source_index == 0) {
        return nullptr;
    }
    auto const index = static_cast<std::size_t>(source_index) - 1;
    return index < source_files.size() ? source_files[index].get() : nullptr;
}

bool Impl::define_macro(std::string const& name, ShaderDefineValue const& value) {
    auto const [position, inserted] = defines.try_emplace(name);
    if (!inserted) {
        return value.same_value(position->second);
    }
    position->second = value;
    return true;
}

void Impl::report_define_conflict(std::string const& name) {
    Location const location{.line = current_source != nullptr ? current_source->line : 0, .source_index = source_index};
    record_error_format(location, "Macro %s already defined with different value", name.c_str());
}

bool Impl::push_text_source(std::string const& text, FilePath const& path) {
    if (static_cast<std::size_t>(source_count) == MAXIMUM_SOURCES) {
        record_error({.line = 0, .source_index = source_index}, "Include file nested too deeply: memoryfile");
        return false;
    }
    auto& entry = sources[static_cast<std::size_t>(source_count)];
    entry.buffer.clear();
    entry.length = 0;
    entry.position = 0;
    entry.line = 0;
    entry.path.clear();
    entry.buffer.resize(text.size() + BUFFER_SLACK);
    for (auto character : text) {
        if (character == '\r') {
            continue;
        }
        if (character == '\0') {
            break;
        }
        entry.buffer[entry.length] = character;
        ++entry.length;
    }
    entry.buffer[entry.length] = '\0';
    entry.line = 1;
    entry.path.assign(path);
    ++source_count;
    return true;
}

bool Impl::push_file_source(FilePath const& path) {
    std::string path_text;
    if (static_cast<std::size_t>(source_count) == MAXIMUM_SOURCES) {
        path.get_text(path_text);
        record_error_format({.line = 0, .source_index = source_index}, "Include file nested too deeply: %s", path_text.c_str());
        return false;
    }
    auto& entry = sources[static_cast<std::size_t>(source_count)];
    entry.buffer.clear();
    entry.length = 0;
    entry.position = 0;
    entry.line = 0;
    entry.path.clear();
    auto file = open_file(path);
    if (file == nullptr) {
        path.get_text(path_text);
        record_error_format({.line = 0, .source_index = source_index}, "Cannot find file %s", path_text.c_str());
        return false;
    }
    entry.buffer.resize(static_cast<std::size_t>(file->size()) + BUFFER_SLACK);
    std::size_t length = 0;
    if (read_file_text(file.get(), entry.buffer.data(), entry.buffer.size() - 1, &length, true)) {
        entry.length = length;
        entry.buffer[entry.length] = '\0';
        entry.line = 1;
        entry.path.assign(path);
        ++source_count;
        return true;
    }
    std::string last_error(System::take_last_error());
    std::string message("Preprocessor Error!\n");
    path.get_text(path_text);
    message.append(path_text);
    message.append(": Cannot read file (");
    message.append(last_error);
    message.push_back(')');
    record_error_text({.line = 0, .source_index = source_index}, message);
    entry.length = 0;
    return false;
}

void Impl::activate_source(SourceEntry& source) {
    if (!omit_line_directives || output == nullptr || !output->empty()) {
        ScratchString directive(*this);
        if (omit_line_directives) {
            format_text(directive.text(), "#line %d\n", source.line);
        } else {
            format_text(directive.text(), "#line %d \"%s\"\n", source.line, source.path.text.c_str());
        }
        if (output != nullptr) {
            output->append(directive.text());
        }
    }
    current_source = &source;
    register_source(source.path);
}

void Impl::run() {
    auto* source = current_source;
    if (source == nullptr) {
        return;
    }
    Tokenizer tokenizer;
    BlockReader reader;
    TokenList expanded;
    for (;;) {
        auto& block = reader.next(tokenizer, *source);
        if (block.error) {
            record_error_text({.line = block.line, .source_index = source_index}, block.error_text);
            return;
        }
        if (!block.directive) {
            if (condition.enabled == ConditionState::active) {
                expanded.clear();
                expanded.reserve(block.tokens.size());
                expand(expanded, block.tokens);
                if (has_error) {
                    return;
                }
                join_string_literals(expanded);
                ScratchString text(*this);
                tokens_to_text(expanded, text.text());
                if (output != nullptr) {
                    output->append(text.text());
                }
            } else {
                emit_newlines(count_token_newlines(block.tokens));
            }
        } else {
            auto& tokens = block.tokens;
            auto const lines = count_token_newlines(tokens);
            trim_trailing_whitespace(tokens);
            if (!tokens.empty() && tokens.front().type == TokenType::whitespace) {
                tokens.erase(tokens.begin());
            }
            ASSERT(!tokens.empty() && tokens.front().type == TokenType::stringize);
            ASSERT(tokens.size() >= 2);
            if (tokens[1].type == TokenType::whitespace) {
                tokens.erase(tokens.begin() + 1);
            }
            ASSERT(tokens.size() >= 2);
            ASSERT(tokens[1].type == TokenType::identifier);
            auto const name = tokens[1].text;
            auto const enabled = condition.enabled == ConditionState::active;
            if (name == "ifdef") {
                emit_newlines(lines);
                handle_conditional_definition(tokens, "Syntax error #ifdef", true);
            } else if (name == "ifndef") {
                emit_newlines(lines);
                handle_conditional_definition(tokens, "Syntax error #ifndef", false);
            } else if (name == "endif") {
                emit_newlines(lines);
                handle_endif(tokens);
            } else if (name == "else") {
                emit_newlines(lines);
                handle_else(tokens);
            } else if (name == "if") {
                emit_newlines(lines);
                handle_if(tokens);
            } else if (name == "elif") {
                emit_newlines(lines);
                handle_elif(tokens);
            } else if (name == "error") {
                emit_newlines(lines);
                if (enabled) {
                    handle_error(tokens);
                }
            } else if (name == "define") {
                emit_newlines(lines);
                if (enabled) {
                    handle_define(tokens);
                }
            } else if (name == "undef") {
                emit_newlines(lines);
                if (enabled) {
                    handle_undef(tokens);
                }
            } else if (name == "import") {
                emit_newlines(lines);
                if (enabled) {
                    handle_import(tokens);
                }
            } else if (name == "line") {
                handle_line(tokens);
                emit_newlines(lines);
            } else if (omit_line_directives && name == "version") {
                handle_version(tokens);
                emit_newlines(lines);
            } else {
                report_block_error(tokens, "Not implemented preprocessor directive: #" + name);
                return;
            }
        }
        if (block.last) {
            if (source_count < 2) {
                return;
            }
            --source_count;
            source = &sources[static_cast<std::size_t>(source_count) - 1];
            activate_source(*source);
            reader = BlockReader{};
            tokenizer.state = LexState::normal;
            tokenizer.finished = false;
        }
        source = current_source;
        if (source == nullptr) {
            return;
        }
    }
}

bool Impl::process(std::string& input, std::string& output_text, FilePath const& path) {
    ScratchString scratch(*this);
    auto const in_place = &input == &output_text;
    output = in_place ? &scratch.text() : &output_text;
    output->clear();
    source_count = 0;
    condition = {};
    condition_stack.clear();
    if (!has_error && push_text_source(input, path)) {
        activate_source(sources[0]);
        run();
    }
    if (in_place && !has_error) {
        input.swap(scratch.text());
    }
    return !has_error;
}

bool Impl::process_file(FilePath const& path, std::string& output_text) {
    output = &output_text;
    output->clear();
    source_count = 0;
    condition = {};
    condition_stack.clear();
    if (!has_error && push_file_source(path)) {
        activate_source(sources[0]);
        run();
    }
    return !has_error;
}

namespace {
constexpr std::size_t MINIMUM_DEFINE_TOKENS = 4;

constexpr std::size_t FUNCTION_MARKER_INDEX = 4;

constexpr std::size_t FIRST_VALUE_INDEX = 5;

constexpr std::size_t NAME_INDEX = 3;

constexpr std::size_t SEPARATOR_INDEX = 2;

constexpr std::size_t CONDITIONAL_TOKENS = 4;

constexpr std::size_t BARE_DIRECTIVE_TOKENS = 2;

constexpr std::size_t FIRST_IMPORT_TEXT_INDEX = 3;

constexpr std::int32_t IMPORT_DEPTH_LIMIT = 0x100;

bool parameters_are_unique(std::vector<std::string> const& names) {
    for (std::size_t index = 1; index < names.size(); ++index) {
        for (std::size_t earlier = 0; earlier < index; ++earlier) {
            if (names[earlier] == names[index]) {
                return false;
            }
        }
    }
    return true;
}

void remove_whitespace_around_concatenation(TokenList& tokens, std::size_t start) {
    for (auto count = tokens.size(); start < count;) {
        auto last = count - 1;
        if (last < tokens.size() && tokens[last].type == TokenType::concatenate) {
            if (count < tokens.size() && tokens[count].type == TokenType::whitespace) {
                erase_token(tokens, count);
            }
            if (start < last && count >= 2 && count - 2 < tokens.size() && tokens[count - 2].type == TokenType::whitespace) {
                erase_token(tokens, count - 2);
                last = count - 2;
            }
        }
        count = last;
    }
}
}

bool Impl::has_name_argument(TokenList const& tokens) {
    return tokens.size() == CONDITIONAL_TOKENS && tokens[SEPARATOR_INDEX].type == TokenType::whitespace &&
           tokens[NAME_INDEX].type == TokenType::identifier;
}

bool Impl::has_if_arguments(TokenList const& tokens) {
    return tokens.size() >= CONDITIONAL_TOKENS && tokens[0].type == TokenType::stringize && tokens[1].type == TokenType::identifier &&
           tokens[2].type == TokenType::whitespace;
}

void Impl::handle_conditional_definition(TokenList& tokens, char const* syntax_error, bool wanted) {
    if (!has_name_argument(tokens)) {
        report_block_error(tokens, syntax_error);
        return;
    }
    condition_stack.push_back(condition);
    auto const defined = defines.contains(tokens[NAME_INDEX].text);
    condition.enabled = condition.enabled == ConditionState::active && defined == wanted ? ConditionState::active : ConditionState::inactive;
    condition.else_seen = false;
}

void Impl::strip_if_prefix(TokenList& tokens) {
    erase_token(tokens, 2);
    erase_token(tokens, 1);
    erase_token(tokens, 0);
}

TokenList Impl::expanded_condition(TokenList& tokens) {
    replace_defined(tokens);
    TokenList expanded;
    expand(expanded, tokens);
    return expanded;
}

Evaluation Impl::evaluate_expanded(TokenList const& expanded) {
    ScratchString error(*this);
    ScratchString text(*this);
    tokens_to_text(expanded, text.text());
    FilePath path;
    Evaluation evaluation;
    evaluation.value = evaluate_expression(text.text().c_str(), path, error.text());
    evaluation.error = error.text();
    return evaluation;
}

std::string Impl::joined_text_from(TokenList const& tokens, std::size_t first) {
    std::string text;
    auto const end = std::max<std::size_t>(tokens.size(), first + 1);
    for (auto index = first; index < end; ++index) {
        ASSERT(index < tokens.size());
        append_token_text(text, tokens[index]);
    }
    return text;
}

bool Impl::parse_import_path(std::int32_t line, std::string& text, bool& relative) {
    Location const location{.line = line, .source_index = source_index};
    auto const quoted = text.size() >= 3 && ((text.front() == '"' && text.back() == '"') || (text.front() == '<' && text.back() == '>'));
    if (!quoted) {
        record_error(location, "invalid path");
        return false;
    }
    relative = text.front() == '<';
    text.pop_back();
    text.erase(0, 1);
    std::string result;
    bool escaped = false;
    for (auto character : text) {
        if (character == '\n') {
            record_error(location, "character not allowed in path: \\n");
            return false;
        }
        if (escaped) {
            switch (character) {
            case '"':
            case '\'':
            case '\\':
                break;
            case '0':
                character = '\0';
                break;
            case 'n':
                character = '\n';
                break;
            case 'r':
                character = '\r';
                break;
            case 't':
                character = '\t';
                break;
            case 'v':
                character = '\v';
                break;
            default:
                record_error_format(location, "unknown escape sequence \\%c", character);
                return false;
            }
            result.push_back(character);
            escaped = false;
            continue;
        }
        if (character == '\\') {
            escaped = true;
            continue;
        }
        if (character == '>' || character == '"') {
            record_error_format(location, "character not allowed in path: %c", character);
            return false;
        }
        result.push_back(character);
    }
    text = std::move(result);
    return true;
}

bool Impl::resolve_import(bool relative_to_base, char const* name, FilePath& path) {
    path.set_text(name);
    if (path.text.c_str()[0] != '/' && path.protocol_separator() == -1) {
        auto const* current = current_file();
        if (current != nullptr && current->component_count() > 0) {
            FilePath base;
            if (relative_to_base) {
                base.assign(base_path);
            } else {
                base.assign(*current);
                base.reduce_to_directory();
            }
            base.append_path(path);
            path.assign_moved(base);
        }
    }
    if (std::ranges::find(imported_paths, path.text) != imported_paths.end()) {
        return false;
    }
    imported_paths.push_back(path.text);
    return true;
}

bool Impl::define_parameters(TokenList& tokens, std::size_t& start, std::vector<std::string>& names) {
    enum class Expectation {
        first,
        name,
        separator,
    };
    auto expectation = Expectation::first;
    for (std::size_t index = FIRST_VALUE_INDEX;; ++index) {
        auto const available = index < tokens.size();
        auto const type = available ? tokens[index].type : TokenType::none;
        switch (expectation) {
        case Expectation::first:
            if (type == TokenType::identifier) {
                names.push_back(tokens[index].text);
                expectation = Expectation::separator;
            } else if (type == TokenType::close_parenthesis) {
                if (index + 1 < tokens.size() && tokens[index + 1].type != TokenType::whitespace) {
                    report_block_error(tokens, "Syntax error #define white space expected");
                    return false;
                }
                start = index + 2;
                return true;
            } else if (type != TokenType::whitespace) {
                report_block_error(tokens, "Syntax error #define: identifier or ) expected");
                return false;
            }
            break;
        case Expectation::name:
            if (type == TokenType::identifier) {
                names.push_back(tokens[index].text);
                expectation = Expectation::separator;
            } else if (type != TokenType::whitespace) {
                report_block_error(tokens, "Syntax error #define: identifier expected");
                return false;
            }
            break;
        case Expectation::separator:
            if (type == TokenType::comma) {
                expectation = Expectation::name;
            } else if (type == TokenType::close_parenthesis) {
                if (index + 1 < tokens.size() && tokens[index + 1].type != TokenType::whitespace) {
                    report_block_error(tokens, "Syntax error #define white space expected");
                    return false;
                }
                start = index + 2;
                return true;
            } else if (type != TokenType::whitespace) {
                report_block_error(tokens, "Syntax error #define: ) or , expected");
                return false;
            }
            break;
        }
    }
}

bool Impl::stringize_follows_parameters(TokenList& tokens, std::size_t start, std::vector<std::string> const& names) {
    for (auto count = tokens.size(); start < count;) {
        auto const last = count - 1;
        if (last < tokens.size() && tokens[last].type == TokenType::stringize) {
            if (count < tokens.size() && tokens[count].type == TokenType::whitespace) {
                erase_token(tokens, count);
            }
            auto const named = count < tokens.size() && tokens[count].type == TokenType::identifier && !names.empty() &&
                               std::ranges::find(names, tokens[count].text) != names.end();
            if (!named) {
                report_block_error(tokens, "Syntax error: # needs to be followed by parameter");
                return false;
            }
        }
        count = last;
    }
    return true;
}

void Impl::handle_endif(TokenList& tokens) {
    if (tokens.size() != BARE_DIRECTIVE_TOKENS) {
        report_block_error(tokens, "unexpected tokens after #endif");
        return;
    }
    if (condition_stack.empty()) {
        report_block_error(tokens, "#endif without matching #if");
        return;
    }
    condition = condition_stack.back();
    condition_stack.pop_back();
}

void Impl::handle_else(TokenList& tokens) {
    if (tokens.size() != BARE_DIRECTIVE_TOKENS) {
        report_block_error(tokens, "unexpected tokens after #else");
        return;
    }
    if (condition_stack.empty()) {
        report_block_error(tokens, "#else without matching #if");
        return;
    }
    if (!condition.else_seen) {
        condition.else_seen = true;
    } else {
        report_block_error(tokens, "#else after #else");
    }
    if (condition_stack.back().enabled != ConditionState::active) {
        return;
    }
    if (condition.enabled == ConditionState::active) {
        condition.enabled = ConditionState::branch_taken;
        return;
    }
    if (condition.enabled == ConditionState::inactive) {
        condition.enabled = ConditionState::active;
    }
}

void Impl::handle_if(TokenList& tokens) {
    bool satisfied = false;
    if (condition.enabled == ConditionState::active) {
        if (!has_if_arguments(tokens)) {
            report_block_error(tokens, "Syntax error #if");
            return;
        }
        strip_if_prefix(tokens);
        auto const expanded = expanded_condition(tokens);
        if (!has_error) {
            auto const evaluation = evaluate_expanded(expanded);
            if (!evaluation.error.empty()) {
                report_block_error(tokens, evaluation.error);
            }
            satisfied = evaluation.error.empty() && evaluation.value != 0;
        }
    }
    condition_stack.push_back(condition);
    condition.enabled = condition.enabled == ConditionState::active && satisfied ? ConditionState::active : ConditionState::inactive;
    condition.else_seen = false;
}

void Impl::handle_elif(TokenList& tokens) {
    if (condition_stack.empty()) {
        report_block_error(tokens, "#elif without matching #if");
        return;
    }
    if (condition.else_seen) {
        report_block_error(tokens, "#elif after #else");
    }
    if (condition_stack.back().enabled == ConditionState::active && condition.enabled == ConditionState::inactive) {
        if (!has_if_arguments(tokens)) {
            report_block_error(tokens, "Syntax error #if");
            return;
        }
        strip_if_prefix(tokens);
        if (has_error) {
            return;
        }
        auto const expanded = expanded_condition(tokens);
        auto const evaluation = evaluate_expanded(expanded);
        if (!evaluation.error.empty()) {
            report_block_error(tokens, evaluation.error);
            return;
        }
        if (evaluation.value == 0) {
            return;
        }
        condition.enabled = ConditionState::active;
        return;
    }
    if (condition.enabled == ConditionState::active) {
        condition.enabled = ConditionState::branch_taken;
    }
}

void Impl::handle_define(TokenList& tokens) {
    if (tokens.size() < MINIMUM_DEFINE_TOKENS) {
        report_block_error(tokens, "Syntax error 1 #define");
        return;
    }
    if (tokens[SEPARATOR_INDEX].type != TokenType::whitespace || tokens[NAME_INDEX].type != TokenType::identifier) {
        report_block_error(tokens, "Syntax error 2 #define");
        return;
    }
    auto const& name = tokens[NAME_INDEX].text;
    if (name == "defined") {
        report_block_error(tokens, "defined cannot be used as a macro name");
        return;
    }
    ShaderDefineValue value;
    if (tokens.size() == MINIMUM_DEFINE_TOKENS) {
        if (!define_macro(name, value)) {
            report_define_conflict(name);
        }
        return;
    }
    if (tokens.size() <= FIRST_VALUE_INDEX) {
        report_block_error(tokens, "Syntax error 4 #define");
        return;
    }
    auto const marker = tokens[FUNCTION_MARKER_INDEX].type;
    std::size_t start = FIRST_VALUE_INDEX;
    if (marker == TokenType::open_parenthesis) {
        if (!define_parameters(tokens, start, value.names)) {
            return;
        }
        value.function_like = true;
    } else if (marker != TokenType::whitespace) {
        report_block_error(tokens, "Syntax error #define");
        return;
    }
    if (!parameters_are_unique(value.names)) {
        report_block_error(tokens, "Syntax error #define: formal parameters not unique");
        return;
    }
    if (start < tokens.size()) {
        remove_whitespace_around_concatenation(tokens, start);
        if (marker != TokenType::whitespace && !stringize_follows_parameters(tokens, start, value.names)) {
            return;
        }
        trim_trailing_whitespace(tokens);
        trim_leading_whitespace(tokens);
        if (!tokens.empty() && (tokens.front().type == TokenType::concatenate || tokens.back().type == TokenType::concatenate)) {
            report_block_error(tokens, "Syntax error: ## not allowed here");
            return;
        }
        for (auto index = start; index < tokens.size(); ++index) {
            auto const& source = tokens[index];
            if (source.type == TokenType::none) {
                continue;
            }
            auto& copied = value.tokens.emplace_back();
            copied.type = source.type;
            auto const code = static_cast<std::uint32_t>(source.type);
            if (code - 1 < 4) {
                copied.text = source.text;
            }
        }
    }
    if (!define_macro(name, value)) {
        report_define_conflict(name);
    }
}

void Impl::handle_undef(TokenList& tokens) {
    if (!has_name_argument(tokens)) {
        report_block_error(tokens, "Syntax error #undef");
        return;
    }
    defines.erase(tokens[NAME_INDEX].text);
}

void Impl::handle_error(TokenList& tokens) {
    if (tokens.size() < MINIMUM_DEFINE_TOKENS) {
        report_block_error(tokens, "Syntax error #error");
        return;
    }
    report_block_error(tokens, joined_text_from(tokens, FIRST_IMPORT_TEXT_INDEX));
}

void Impl::handle_import(TokenList& tokens) {
    if (tokens.size() < MINIMUM_DEFINE_TOKENS) {
        report_block_error(tokens, "Syntax error #import");
        return;
    }
    auto text = joined_text_from(tokens, FIRST_IMPORT_TEXT_INDEX);
    bool relative = false;
    auto const line = tokens.empty() ? 0 : tokens.front().line;
    if (!parse_import_path(line, text, relative)) {
        report_block_error(tokens, "Syntax error in #import. File path expected.");
        return;
    }
    if (source_count < IMPORT_DEPTH_LIMIT) {
        FilePath path;
        if (resolve_import(relative, text.c_str(), path) && push_file_source(path)) {
            activate_source(sources[static_cast<std::size_t>(source_count) - 1]);
        }
        return;
    }
    record_error_format({.line = line, .source_index = source_index}, "Import file nested too deeply: %s", text.c_str());
}

void Impl::handle_line(TokenList& tokens) {
    if (omit_line_directives || output == nullptr) {
        return;
    }
    for (auto const& token : tokens) {
        append_token_text(*output, token);
    }
}

void Impl::handle_version(TokenList& tokens) {
    if (tokens.size() < MINIMUM_DEFINE_TOKENS) {
        report_block_error(tokens, "Syntax error #ifndef");
        return;
    }
    if (output != nullptr) {
        output->append("#version");
    }
    for (std::size_t index = SEPARATOR_INDEX; index < tokens.size(); ++index) {
        if (output != nullptr) {
            append_token_text(*output, tokens[index]);
        }
    }
}

std::string Impl::stringized(TokenList const& argument) {
    std::string raw;
    tokens_to_text(argument, raw);
    std::string result("\"");
    for (auto character : raw) {
        if (character == '\n') {
            result.append("\\n");
        } else if (character == '\\') {
            result.append("\\\\");
        } else if (character == '"') {
            result.append("\\\"");
        } else {
            result.push_back(character);
        }
    }
    result.push_back('"');
    return result;
}

namespace {
struct ArgumentCollection {
    std::vector<TokenList> arguments;
    std::int64_t newlines = 0;
    std::size_t last_index = 0;
};

enum class CollectionResult {
    collected,
    failed,
};

CollectionResult collect_arguments(Impl& impl, TokenList const& tokens, std::size_t name_index, ArgumentCollection& collection) {
    auto const& name_token = tokens[name_index];
    auto const count = tokens.size();
    std::size_t current = name_index + 1;
    bool found_parenthesis = false;
    for (; current < count; ++current) {
        auto const& candidate = tokens[current];
        if (candidate.type != TokenType::whitespace) {
            if (candidate.type != TokenType::open_parenthesis) {
                impl.report_token_error(name_token, "Syntax error: ( expected");
                return CollectionResult::failed;
            }
            found_parenthesis = true;
            break;
        }
        collection.newlines += static_cast<std::int32_t>(std::ranges::count(candidate.text, '\n'));
    }
    if (!found_parenthesis) {
        impl.report_token_error(name_token, "Syntax error: function like macro expects ( )");
        return CollectionResult::failed;
    }
    collection.arguments.emplace_back();
    std::int64_t depth = 0;
    for (std::size_t index = current + 1; index < count; ++index) {
        auto const& token = tokens[index];
        auto& argument = collection.arguments.back();
        switch (token.type) {
        case TokenType::whitespace: {
            auto const newlines = static_cast<std::int32_t>(std::ranges::count(token.text, '\n'));
            if (argument.empty() || argument.back().type != TokenType::whitespace) {
                auto& separator = argument.emplace_back();
                separator.type = TokenType::whitespace;
                separator.line = token.line;
                separator.text.push_back(' ');
            }
            collection.newlines += newlines;
            break;
        }
        case TokenType::open_parenthesis:
            argument.push_back(token);
            ++depth;
            break;
        case TokenType::close_parenthesis:
            if (depth == 0) {
                collection.last_index = index;
                return CollectionResult::collected;
            }
            argument.push_back(token);
            --depth;
            break;
        case TokenType::comma:
            if (depth != 0) {
                argument.push_back(token);
            } else {
                collection.arguments.emplace_back();
            }
            break;
        default:
            argument.push_back(token);
            break;
        }
    }
    impl.report_token_error(name_token, "Syntax error: function like macro expects ( )");
    return CollectionResult::failed;
}
}

TokenType Impl::type_after(TokenList const& tokens, std::size_t index) {
    return index < tokens.size() ? tokens[index].type : TokenType::none;
}

bool Impl::substitute_body(Token const& name_token, ShaderDefineValue const& macro, std::vector<TokenList> const& arguments, TokenList& result) {
    auto const& body = macro.tokens;
    for (std::size_t index = 0; index < body.size(); ++index) {
        auto const& token = body[index];
        if (token.type != TokenType::identifier) {
            result.push_back(token);
            continue;
        }
        auto const after_stringize = index != 0 && body[index - 1].type == TokenType::stringize;
        auto const after_paste = index != 0 && body[index - 1].type == TokenType::concatenate;
        auto const before_paste = index + 1 < body.size() && body[index + 1].type == TokenType::concatenate;
        auto const parameter = static_cast<std::size_t>(std::ranges::find(macro.names, token.text) - macro.names.begin());
        if (parameter < macro.names.size() && parameter < arguments.size()) {
            TokenList value;
            if (after_stringize || after_paste || before_paste) {
                value = arguments[parameter];
            } else {
                expand(value, arguments[parameter]);
            }
            if (after_stringize) {
                if (!result.empty() && result.back().type == TokenType::stringize) {
                    auto& marker = result.back();
                    marker.type = TokenType::string_literal;
                    marker.line = 0;
                    marker.text = stringized(value);
                }
            } else if (after_paste) {
                if (!paste_tokens(result, value)) {
                    report_token_error(name_token, "Pasting invalid preprocessing token");
                    return false;
                }
            } else {
                result.insert(result.end(), value.begin(), value.end());
            }
            continue;
        }
        if (!after_paste) {
            result.push_back(token);
            continue;
        }
        TokenList single;
        single.push_back(token);
        paste_tokens(result, single);
    }
    return true;
}

void Impl::report_block_error(TokenList const& tokens, std::string const& message) {
    Location location{.line = tokens.empty() ? 0 : tokens.front().line, .source_index = source_index};
    record_error_text(location, message);
}

void Impl::report_token_error(Token const& token, std::string const& message) {
    Location location{.line = token.line, .source_index = source_index};
    record_error_text(location, message);
}

void Impl::join_string_literals(TokenList& tokens) {
    if (tokens.size() < 2) {
        return;
    }
    std::size_t count = tokens.size();
    while (count > 1) {
        auto const last = count - 1;
        if (tokens[last].type == TokenType::string_literal) {
            if (tokens[last - 1].type == TokenType::string_literal) {
                tokens[last - 1].merge_string_literals(tokens[last]);
                tokens.erase(tokens.begin() + static_cast<std::ptrdiff_t>(last));
            } else if (last >= 2 && tokens[last - 1].type == TokenType::whitespace && tokens[last - 2].type == TokenType::string_literal) {
                std::swap(tokens[last - 1], tokens[last]);
            }
        }
        count = last;
    }
}

void Impl::replace_defined(TokenList& tokens) {
    auto const syntax_error = [&] { report_block_error(tokens, "Syntax error after defined"); };
    for (std::size_t count = tokens.size(); count != 0;) {
        auto const index = count - 1;
        count = index;
        ASSERT(index < tokens.size());
        if (tokens[index].type != TokenType::identifier || tokens[index].text != "defined") {
            continue;
        }
        auto const first = index + 1;
        if (first < tokens.size()) {
            if (tokens[first].type == TokenType::whitespace && first + 1 < tokens.size() && tokens[first + 1].type == TokenType::identifier) {
                auto const defined = defines.contains(tokens[first + 1].text);
                tokens[index].type = TokenType::text;
                tokens[index].text.assign("(");
                tokens[first].type = TokenType::text;
                tokens[first].text = std::to_string(defined ? 1 : 0);
                tokens[first + 1].type = TokenType::text;
                tokens[first + 1].text.assign(")");
                continue;
            }
            if (tokens[first].type == TokenType::whitespace) {
                erase_token(tokens, first);
            }
        }
        if (type_after(tokens, first) != TokenType::open_parenthesis) {
            syntax_error();
            return;
        }
        if (first + 1 < tokens.size() && tokens[first + 1].type == TokenType::whitespace) {
            erase_token(tokens, first + 1);
        }
        if (type_after(tokens, first + 1) != TokenType::identifier) {
            syntax_error();
            return;
        }
        if (first + 2 < tokens.size() && tokens[first + 2].type == TokenType::whitespace) {
            erase_token(tokens, first + 2);
        }
        if (type_after(tokens, first + 2) != TokenType::close_parenthesis) {
            syntax_error();
            return;
        }
        auto const defined = defines.contains(tokens[first + 1].text);
        tokens[first + 1].type = TokenType::text;
        tokens[first + 1].text = std::to_string(defined ? 1 : 0);
        erase_token(tokens, index);
    }
}

void Impl::emit_newlines(std::int32_t count) {
    if (output == nullptr) {
        return;
    }
    output->append(static_cast<std::size_t>(count), '\n');
}

void Impl::expand(TokenList& expanded, TokenList const& tokens) {
    auto const count = tokens.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto const& token = tokens[index];
        auto const type = static_cast<std::uint32_t>(token.type);
        if (type - 2 < 9) {
            expanded.push_back(token);
            continue;
        }
        if (token.type != TokenType::identifier) {
            record_error_text({.line = token.line, .source_index = source_index},
                                   "Unknown block token type: " + std::to_string(static_cast<int>(token.type)));
            return;
        }
        auto const found = defines.find(token.text);
        if (found == defines.end() || std::ranges::find(expanding, token.text) != expanding.end()) {
            expanded.push_back(token);
            continue;
        }
        expanding.push_back(token.text);
        auto const& macro = found->second;
        ArgumentCollection collection;
        if (macro.function_like) {
            if (collect_arguments(*this, tokens, index, collection) == CollectionResult::failed) {
                return;
            }
            index = collection.last_index;
            for (auto& argument : collection.arguments) {
                trim_trailing_whitespace(argument);
                trim_leading_whitespace(argument);
            }
            if (macro.names.empty() && collection.arguments.size() == 1 && collection.arguments.front().empty()) {
                collection.arguments.pop_back();
            }
            if (collection.arguments.size() != macro.names.size()) {
                std::string message = "Syntax error: ";
                message.append(collection.arguments.size() < macro.names.size() ? "not enough actual parameters for macro '"
                                                                                : "too many actual parameters for macro '");
                message.append(token.text);
                message.append("'");
                report_token_error(token, message);
                return;
            }
            for (std::int64_t newline = 0; newline < collection.newlines; ++newline) {
                if (expanded.empty() || expanded.back().type != TokenType::whitespace) {
                    auto& separator = expanded.emplace_back();
                    separator.type = TokenType::whitespace;
                    separator.line = 0;
                }
                expanded.back().text.push_back('\n');
            }
        }
        TokenList substituted;
        if (!substitute_body(token, macro, collection.arguments, substituted)) {
            return;
        }
        TokenList rescanned;
        rescanned.reserve(substituted.size());
        expand(rescanned, substituted);
        expanded.insert(expanded.end(), rescanned.begin(), rescanned.end());
        expanding.pop_back();
    }
}

std::int32_t Impl::count_token_newlines(TokenList const& tokens) {
    std::int32_t count = 0;
    for (auto const& token : tokens) {
        if (token.type == TokenType::whitespace) {
            count += static_cast<std::int32_t>(std::ranges::count(token.text, '\n'));
        }
    }
    return count;
}
}
