#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/file_path.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/simple_parser.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;

struct SimpleStringParser : SimpleParser {
    std::string error_message;
    std::vector<std::string> warnings;
    std::forward_list<std::string> interned_texts;
    std::vector<std::unique_ptr<FilePath>> source_paths;
    std::int32_t source_index = 0;
    bool has_error = false;
    bool reports_line = true;
    char const* input = nullptr;

    SimpleStringParser();
    ~SimpleStringParser() override;

    void reset();
    void report_messages(JobState& job) const;
    char const* intern_text(char const* text, std::size_t length, bool strips_quotes);
    void begin_input(char const* text, FilePath const& path);
    void end_input();
    void select_source(FilePath const& path);
    std::int32_t read_input(char* buffer, std::int32_t size);
    void record_error(lowlevelshader::parser::ParserLocation const* location, char const* message);
    lowlevelshader::parser::ParserLocation location_at(std::int32_t line) const;
    void record_error(lowlevelshader::parser::ParserLocation const* location, std::string const& message);
    void report_error(lowlevelshader::parser::ParserLocation const* location, char const* format, ...);
    void report_error_arguments(lowlevelshader::parser::ParserLocation const* location, char const* format, std::va_list arguments);

private:
    static void append_line_number(std::string& message, char const* format, std::int32_t line);
};
}
