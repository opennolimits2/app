#pragma once

#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
using CharacterSink = void (*)(void* context, std::uint32_t character, bool finished);

struct FormatOutput {
    void* context = nullptr;
    CharacterSink sink = nullptr;
    std::array<char, 6> pending_bytes{};
    std::int8_t pending_count = 0;

    void flush_pending();
    void flush_if_pending();
    void put_character(std::uint32_t character);
    void put_repeated(std::uint32_t character, std::int32_t count);
    void put_byte(std::uint8_t byte);
    void put_wide_character(std::int32_t character);

    struct ConversionSpecification;
    void convert(std::uint8_t conversion, ConversionSpecification const& specification, std::va_list& arguments);
    void format_general(bool uppercase, bool plus, std::int32_t precision, double value);

private:
    struct DigitBuffer;

    static std::uint32_t character_code(char character);
    static char digit_character(std::uint32_t digit, bool uppercase);
    static std::int32_t minimum_digits(ConversionSpecification const& specification);
    static std::uint64_t read_unsigned(std::va_list& arguments, ConversionSpecification const& specification);
    template <typename Character>
    static std::int32_t bounded_length(Character const* text, std::int32_t precision);
    void put_digits(DigitBuffer const& digits);
    void put_number(DigitBuffer const& digits, std::uint32_t sign, ConversionSpecification const& specification);
    void format_unsigned(std::uint64_t value, std::uint32_t base, bool uppercase, ConversionSpecification const& specification);
    void put_bytes(std::uint8_t const* bytes, std::int32_t count);
    void format_string(char const* text, ConversionSpecification const& specification);
    void put_wide_characters(wchar_t const* characters, std::int32_t count);
    void put_text(char const* text);
    void put_integer_digits(double integer_part);
    void format_fixed(double value, ConversionSpecification const& specification);
};

void format_to_sink(void* context, CharacterSink sink, char const* format, std::va_list arguments);
void append_text_character(void* text, std::uint32_t character, bool finished);
void format_text(std::string& text, char const* format, ...);
void format_text_arguments(std::string& text, char const* format, std::va_list arguments);
std::string formatted_text(char const* format, ...);
void append_formatted_text(std::string& text, char const* format, ...);
void format_with_thousands_separators(std::int64_t value, std::string* result);
}
