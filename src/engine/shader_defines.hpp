#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine {

enum class ShaderDefineTokenType : std::uint8_t {
    none = 0,
    identifier = 1,
    text = 2,
    string_literal = 3,
    character_literal = 4,
    whitespace = 5,
    open_parenthesis = 6,
    close_parenthesis = 7,
    comma = 8,
    stringize = 9,
    concatenate = 10,
};

struct ShaderDefineToken {
    std::string text;
    ShaderDefineTokenType type = ShaderDefineTokenType::none;
    std::int32_t line = 0;

    void merge_string_literals(ShaderDefineToken const& second);
};

struct ShaderDefineValue {
    std::vector<ShaderDefineToken> tokens;
    std::vector<std::string> names;
    bool function_like = false;

    ShaderDefineValue() {}
    void tokenize(char const* text);
    std::string text() const;
    bool same_value(ShaderDefineValue const& other) const;
    ShaderDefineValue& cleared();

private:
    static bool is_whitespace(unsigned char code);
    bool last_token_is(ShaderDefineTokenType type) const;
    void push_token(ShaderDefineTokenType type);
    void push_text_token(ShaderDefineTokenType type, std::string const& text);
    void flush_text(std::string const& current);
    static void restart(std::string& current, char character);
};

struct ShaderDefines {
    std::map<std::string, ShaderDefineValue> values;

    void define(char const* name);
    void define_named(std::string const& name);
    void define_with_value(char const* name, std::string const& value);
    void define_with_text(char const* name, char const* value);
    void define_named_with_value(std::string const& name, std::string const& value);
    void define_named_with_text(std::string const& name, char const* value);
    void merge_defines_stack(std::vector<ShaderDefines> const& stack);
};

struct ShaderDefineSet {
    ShaderDefines vertex;
    ShaderDefines geometry;
    ShaderDefines fragment;
};

void add_msaa_mode_define(engine::ShaderDefineSet* defines, std::int32_t mode);

}
