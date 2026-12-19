#pragma once

#include "engine/file_path.hpp"
#include "engine/lowlevelshader/simple_parser.hpp"
#include "engine/preprocessor/preprocessor.hpp"
#include "engine/preprocessor/source_entry.hpp"
#include "engine/shader_defines.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::preprocessor {
struct Impl : SimpleParser {
    std::string error_message;
    std::vector<std::string> warnings;
    std::vector<std::unique_ptr<FilePath>> source_files;
    std::int32_t source_index = 0;
    bool has_error = false;
    bool reports_line = true;
    std::string* output = nullptr;
    std::vector<std::unique_ptr<StringNode>> free_strings;
    std::map<std::string, ShaderDefineValue> defines;
    FilePath base_path;
    std::vector<std::string> imported_paths;
    bool omit_line_directives = false;
    bool high_level_shader = false;
    std::int32_t source_count = 0;
    std::array<SourceEntry, 0x100> sources;
    SourceEntry* current_source = nullptr;
    std::vector<Condition> condition_stack;
    Condition condition;
    std::vector<std::string> expanding;

    ~Impl() override;

    void reset();
    void record_error(Location const& location, char const* message);
    void record_error_text(Location const& location, std::string const& message);
    void record_error_format(Location const& location, char const* format, ...);
    void register_source(FilePath const& path);
    FilePath const* current_file() const;
    bool process(std::string& input, std::string& output_text, FilePath const& path);
    bool process_file(FilePath const& path, std::string& output_text);
    bool push_text_source(std::string const& text, FilePath const& path);
    bool push_file_source(FilePath const& path);
    void activate_source(SourceEntry& source);
    void run();
    bool define_macro(std::string const& name, ShaderDefineValue const& value);
    void report_define_conflict(std::string const& name);
    void handle_endif(TokenList& tokens);
    void handle_else(TokenList& tokens);
    void handle_if(TokenList& tokens);
    void handle_elif(TokenList& tokens);
    void handle_define(TokenList& tokens);
    void handle_undef(TokenList& tokens);
    void handle_error(TokenList& tokens);
    void handle_import(TokenList& tokens);
    void handle_line(TokenList& tokens);
    void handle_version(TokenList& tokens);
    void emit_newlines(std::int32_t count);
    void report_block_error(TokenList const& tokens, std::string const& message);
    void report_token_error(Token const& token, std::string const& message);
    void expand(TokenList& expanded, TokenList const& tokens);
    void replace_defined(TokenList& tokens);
    bool substitute_body(Token const& name_token, ShaderDefineValue const& macro, std::vector<TokenList> const& arguments, TokenList& result);
    void handle_conditional_definition(TokenList& tokens, char const* syntax_error, bool wanted);
    TokenList expanded_condition(TokenList& tokens);
    Evaluation evaluate_expanded(TokenList const& expanded);
    bool parse_import_path(std::int32_t line, std::string& text, bool& relative);
    bool resolve_import(bool relative_to_base, char const* name, FilePath& path);
    bool define_parameters(TokenList& tokens, std::size_t& start, std::vector<std::string>& names);
    bool stringize_follows_parameters(TokenList& tokens, std::size_t start, std::vector<std::string> const& names);

private:
    static bool has_name_argument(TokenList const& tokens);
    static bool has_if_arguments(TokenList const& tokens);
    static void strip_if_prefix(TokenList& tokens);
    static std::string joined_text_from(TokenList const& tokens, std::size_t first);
    static TokenType type_after(TokenList const& tokens, std::size_t index);
    static std::string stringized(TokenList const& argument);
    static void join_string_literals(TokenList& tokens);
    static std::int32_t count_token_newlines(TokenList const& tokens);
};
}
