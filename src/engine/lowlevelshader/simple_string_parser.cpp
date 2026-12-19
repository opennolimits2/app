#include "engine/lowlevelshader/simple_string_parser.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_scanner.hpp"
#include "engine/material_shader.hpp"
#include "engine/shader_parser.hpp"
#include "engine/shader_scanner.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace engine {
namespace {
constexpr std::size_t LINE_TEXT_SIZE = 100;
}

void SimpleStringParser::append_line_number(std::string& message, char const* format, std::int32_t line) {
    std::array<char, LINE_TEXT_SIZE> text{};
    std::snprintf(text.data(), text.size(), format, line);
    message.append(text.data());
}

SimpleStringParser::SimpleStringParser() = default;

SimpleStringParser::~SimpleStringParser() = default;

void SimpleStringParser::reset() {
    has_error = false;
    error_message.clear();
    warnings.clear();
    interned_texts.clear();
}

void SimpleStringParser::report_messages(JobState& job) const {
    if (has_error) {
        job.add_error(error_message.c_str());
    }
    for (auto const& warning : warnings) {
        add_job_warning_formatted(job, "%s", warning.c_str());
    }
}

char const* SimpleStringParser::intern_text(char const* text, std::size_t length, bool strips_quotes) {
    if (strips_quotes) {
        if (length < 3) {
            return empty_interned_text();
        }
        length -= 2;
        ++text;
    } else if (length == 0) {
        return empty_interned_text();
    }
    for (auto const& stored : interned_texts) {
        std::size_t index = 0;
        while (index < length && stored[index] != 0 && stored[index] == text[index]) {
            ++index;
        }
        if (index == length && stored[length] == 0) {
            return stored.c_str();
        }
    }
    return interned_texts.emplace_front(text, length).c_str();
}

void SimpleStringParser::begin_input(char const* text, FilePath const& path) {
    input = text;
    select_source(path);
}

void SimpleStringParser::end_input() {
    input = nullptr;
}

void SimpleStringParser::select_source(FilePath const& path) {
    if (path.text.empty()) {
        source_index = 0;
        return;
    }
    auto const count = source_paths.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (source_paths[index]->text == path.text) {
            source_index = static_cast<std::int32_t>(index + 1);
            return;
        }
    }
    ASSERT(count < std::size_t(UINT32_MAX));
    source_paths.push_back(std::make_unique<FilePath>(path));
    source_index = static_cast<std::int32_t>(count + 1);
}

std::int32_t SimpleStringParser::read_input(char* buffer, std::int32_t size) {
    if (has_error || input == nullptr || size < 1) {
        return 0;
    }
    std::int32_t count = 0;
    while (count != size) {
        auto const character = *input;
        if (character == 0) {
            return count;
        }
        buffer[count] = character;
        ++count;
        ++input;
    }
    return size;
}

void SimpleStringParser::record_error(lowlevelshader::parser::ParserLocation const* location, char const* message) {
    if (has_error) {
        return;
    }
    if (std::strcmp(message, "syntax error") == 0) {
        message = "Syntax error";
    }
    auto const source = static_cast<std::uint32_t>(location->source_index - 1);
    if (location->source_index == 0 || source >= source_paths.size() || source_paths[source] == nullptr) {
        error_message.assign(message);
        if (location->line != 0 && reports_line) {
            append_line_number(error_message, " in line %d", location->line);
        }
        has_error = true;
        return;
    }
    source_paths[source]->get_text(error_message);
    std::string const text(message);
    if (starts_with(text.c_str(), error_message.c_str())) {
        error_message.assign(message);
        has_error = true;
        return;
    }
    if (location->line != 0) {
        append_line_number(error_message, "(%d)", location->line);
    }
    error_message.append(" : ");
    error_message.append(message);
    has_error = true;
}

void SimpleStringParser::record_error(lowlevelshader::parser::ParserLocation const* location, std::string const& message) {
    record_error(location, message.c_str());
}

void SimpleStringParser::report_error(lowlevelshader::parser::ParserLocation const* location, char const* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    report_error_arguments(location, format, arguments);
    va_end(arguments);
}

void SimpleStringParser::report_error_arguments(lowlevelshader::parser::ParserLocation const* location, char const* format,
                                                std::va_list arguments) {
    if (has_error) {
        return;
    }
    std::string message;
    format_text_arguments(message, format, arguments);
    record_error(location, message.c_str());
}

namespace {
using lowlevelshader::parser::ParserLocation;
}

ParserLocation SimpleStringParser::location_at(std::int32_t line) const {
    return {.line = line, .source_index = source_index};
}
}
