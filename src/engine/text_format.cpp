#include "engine/text_format.hpp"
#include "engine/fast_atof.hpp"
#include "engine/scalar_math.hpp"

#include "engine/allege.hpp"
#include "engine/float_classification.hpp"
#include "engine/utf8_encoding.hpp"
#include "engine/unicode.hpp"

#include <algorithm>
#include <array>
#include <clocale>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::size_t DIGIT_BUFFER_SIZE = 27;
constexpr std::int32_t UNSET_PRECISION = -1;
constexpr std::int32_t DEFAULT_FRACTION_DIGITS = 6;
constexpr std::int32_t MAXIMUM_ROUNDED_FRACTION_DIGITS = 17;
constexpr std::size_t STACK_GENERAL_BUFFER_SIZE = 100;
constexpr std::size_t FORMAT_BUFFER_SIZE = 0x100;
constexpr std::uint32_t REPLACEMENT_CHARACTER = '?';
constexpr std::int32_t FIRST_SUPPLEMENTARY_CODE_POINT = 0x10000;
constexpr std::int8_t PENDING_BYTE_CAPACITY = 6;
constexpr std::uint8_t FIRST_MULTIBYTE_BYTE = 0x80;
constexpr std::array<wchar_t, 7> NULL_WIDE_TEXT = {L'(', L'n', L'u', L'l', L'l', L')', 0};
constexpr std::array GENERAL_CONVERSIONS = {"%.*g", "%.*G", "%+.*g", "%+.*G"};

enum class FormatState {
    text,
    flags,
    width,
    dot,
    precision,
    length,
    conversion,
};

std::int32_t appended_decimal_digit(std::int32_t value, std::uint8_t character) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(value) * 10u + character - '0');
}

}

struct FormatOutput::ConversionSpecification {
    std::int32_t width = 0;
    std::int32_t precision = UNSET_PRECISION;
    std::int32_t precision_digits = 0;
    bool plus = false;
    bool zero_padded = false;
    bool left_aligned = false;
    bool long_size = false;
    bool long_long_size = false;
};

struct FormatOutput::DigitBuffer {
    std::array<char, DIGIT_BUFFER_SIZE> characters{};
    std::int32_t count = 0;

    void push(char character) {
        ASSERT(static_cast<std::size_t>(count) < DIGIT_BUFFER_SIZE);
        characters[static_cast<std::size_t>(count)] = character;
        ++count;
    }
};

std::uint32_t FormatOutput::character_code(char character) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<signed char>(character)));
}

char FormatOutput::digit_character(std::uint32_t digit, bool uppercase) {
    if (digit < 10) {
        return static_cast<char>('0' + digit);
    }
    return static_cast<char>(digit + (uppercase ? 'A' - 10 : 'a' - 10));
}

std::int32_t FormatOutput::minimum_digits(ConversionSpecification const& specification) {
    return specification.precision >= 0 ? specification.precision : 1;
}

void FormatOutput::put_digits(DigitBuffer const& digits) {
    for (auto index = digits.count; index > 0; --index) {
        put_character(character_code(digits.characters[static_cast<std::size_t>(index - 1)]));
    }
}

void FormatOutput::put_number(DigitBuffer const& digits, std::uint32_t sign, ConversionSpecification const& specification) {
    auto const sign_width = sign != 0 ? 1 : 0;
    auto const least_digits = minimum_digits(specification);
    if (specification.left_aligned) {
        auto const zeros = std::max(least_digits - digits.count, 0);
        if (sign != 0) {
            put_character(sign);
        }
        put_repeated('0', zeros);
        put_digits(digits);
        put_repeated(' ', specification.width - (sign_width + zeros + digits.count));
        return;
    }
    auto const zero_padded = specification.zero_padded && specification.precision < 0;
    auto const zeros = zero_padded ? std::max(specification.width - (digits.count + sign_width), 0) : std::max(least_digits - digits.count, 0);
    put_repeated(' ', specification.width - (zeros + digits.count + sign_width));
    if (sign != 0) {
        put_character(sign);
    }
    put_repeated('0', zeros);
    put_digits(digits);
}

void FormatOutput::format_unsigned(std::uint64_t value, std::uint32_t base, bool uppercase, ConversionSpecification const& specification) {
    DigitBuffer digits;
    if (minimum_digits(specification) != 0 || value != 0) {
        auto remaining = value;
        do {
            digits.push(digit_character(static_cast<std::uint32_t>(remaining % base), uppercase));
            remaining /= base;
        } while (remaining != 0);
    }
    put_number(digits, 0, specification);
}

template <typename Character>
std::int32_t FormatOutput::bounded_length(Character const* text, std::int32_t precision) {
    std::int32_t length = 0;
    if (precision == UNSET_PRECISION) {
        while (text[length] != 0) {
            ++length;
        }
        return length;
    }
    while (length < precision && text[length] != 0) {
        ++length;
    }
    return length;
}

void FormatOutput::put_bytes(std::uint8_t const* bytes, std::int32_t count) {
    for (std::int32_t index = 0; index < count; ++index) {
        put_byte(bytes[index]);
    }
}

void FormatOutput::format_string(char const* text, ConversionSpecification const& specification) {
    auto const* const bytes = reinterpret_cast<std::uint8_t const*>(text != nullptr ? text : "(null)");
    if (specification.width == 0 && specification.precision == UNSET_PRECISION) {
        for (auto const* cursor = bytes; *cursor != 0; ++cursor) {
            put_byte(*cursor);
        }
        return;
    }
    auto const length = bounded_length(bytes, specification.precision);
    if (specification.left_aligned) {
        put_bytes(bytes, length);
        put_repeated(' ', specification.width - length);
    } else {
        put_repeated(' ', specification.width - length);
        put_bytes(bytes, length);
    }
    flush_if_pending();
}

void FormatOutput::put_wide_characters(wchar_t const* characters, std::int32_t count) {
    for (std::int32_t index = 0; index < count; ++index) {
        put_wide_character(characters[index]);
    }
}

void FormatOutput::put_text(char const* text) {
    for (auto const* cursor = text; *cursor != 0; ++cursor) {
        put_character(static_cast<std::uint8_t>(*cursor));
    }
}

void FormatOutput::put_integer_digits(double integer_part) {
    if (!(integer_part >= 1.0)) {
        put_character('0');
        return;
    }
    auto exponent = static_cast<std::int32_t>(std::floor(std::log10(integer_part)));
    if (exponent < 0) {
        return;
    }
    auto remaining = integer_part;
    while (true) {
        auto const power = std::pow(10.0, static_cast<double>(exponent));
        auto const digit = static_cast<std::int32_t>(remaining / power);
        remaining -= static_cast<double>(digit) * power;
        put_character(character_code(static_cast<char>('0' + digit)));
        if (exponent <= 0) {
            return;
        }
        --exponent;
    }
}

void FormatOutput::format_fixed(double value, ConversionSpecification const& specification) {
    auto const* const locale = std::localeconv();
    auto const fraction_digits = specification.precision == UNSET_PRECISION ? DEFAULT_FRACTION_DIGITS : specification.precision;
    if (std::isnan(value)) {
        put_text("NaN");
        return;
    }
    auto const decimal_point = static_cast<std::uint8_t>(locale->decimal_point[0]);
    if (is_positive_infinity(value)) {
        if (specification.plus) {
            put_character('+');
        }
        put_text("INF");
        return;
    }
    if (is_negative_infinity(value)) {
        put_text("-INF");
        return;
    }
    auto magnitude_value = value;
    if (value < 0.0) {
        put_character('-');
        magnitude_value = -value;
    } else if (specification.plus) {
        put_character('+');
    }
    double integral = 0.0;
    auto const fraction = std::modf(magnitude_value, &integral);
    if (fraction >= std::numeric_limits<double>::epsilon()) {
        auto const scale = std::pow(10.0, static_cast<double>(std::min(fraction_digits, MAXIMUM_ROUNDED_FRACTION_DIGITS)));
        auto const scaled = fraction * scale;
        auto const rounded = scaled - std::floor(scaled) >= 0.5 ? scaled + 1.0 : scaled;
        magnitude_value = integral + rounded / scale;
    }
    auto const integer_part = std::floor(magnitude_value);
    put_integer_digits(integer_part);
    if (fraction_digits < 1) {
        return;
    }
    put_character(decimal_point >= FIRST_MULTIBYTE_BYTE ? '.' : decimal_point);
    auto const fraction_part = magnitude_value - integer_part;
    if (!(fraction_part > 0.0)) {
        put_repeated('0', fraction_digits);
        return;
    }
    auto remaining = fraction_part;
    for (std::int32_t index = 0; index < fraction_digits; ++index) {
        auto const scaled = remaining * 10.0;
        auto const digit = static_cast<std::int32_t>(scaled);
        remaining = scaled - static_cast<double>(digit);
        put_character(character_code(static_cast<char>('0' + digit)));
    }
}

std::uint64_t FormatOutput::read_unsigned(std::va_list& arguments, ConversionSpecification const& specification) {
    if (specification.long_long_size || specification.long_size) {
        return va_arg(arguments, std::uint64_t);
    }
    return va_arg(arguments, std::uint32_t);
}

void FormatOutput::convert(std::uint8_t conversion, ConversionSpecification const& specification, std::va_list& arguments) {
    switch (conversion) {
    case 'd':
    case 'i': {
        auto const value = specification.long_long_size || specification.long_size ? va_arg(arguments, std::int64_t) : va_arg(arguments, std::int32_t);
        DigitBuffer digits;
        if (minimum_digits(specification) != 0 || value != 0) {
            auto remaining = value;
            do {
                auto const digit = remaining % 10;
                digits.push(static_cast<char>('0' + (digit < 0 ? -digit : digit)));
                remaining /= 10;
            } while (remaining != 0);
        }
        std::uint32_t sign = 0;
        if (value < 0) {
            sign = '-';
        } else if (specification.plus) {
            sign = '+';
        }
        put_number(digits, sign, specification);
        return;
    }
    case 'u':
        format_unsigned(read_unsigned(arguments, specification), 10, false, specification);
        return;
    case 'x':
    case 'X':
        format_unsigned(read_unsigned(arguments, specification), 16, conversion == 'X', specification);
        return;
    case 'c': {
        auto const character = va_arg(arguments, std::int32_t);
        if (specification.long_size) {
            put_wide_character(character);
            return;
        }
        if ((character & FIRST_MULTIBYTE_BYTE) != 0) {
            put_character(REPLACEMENT_CHARACTER);
            return;
        }
        put_character(character_code(static_cast<char>(character)));
        return;
    }
    case 's':
        if (specification.long_size) {
            auto const* const text = va_arg(arguments, wchar_t const*);
            auto const* const characters = text != nullptr ? text : NULL_WIDE_TEXT.data();
            auto const length = bounded_length(characters, specification.precision);
            if (specification.left_aligned) {
                put_wide_characters(characters, length);
                put_repeated(' ', specification.width - length);
            } else {
                put_repeated(' ', specification.width - length);
                put_wide_characters(characters, length);
            }
            flush_if_pending();
            return;
        }
        format_string(va_arg(arguments, char const*), specification);
        return;
    case 'p': {
        auto const address = reinterpret_cast<std::uintptr_t>(va_arg(arguments, void const*));
        put_character('0');
        put_character('x');
        auto started = false;
        for (auto shift = 60; shift >= 0; shift -= 4) {
            auto const digit = static_cast<std::uint32_t>((address >> shift) & 0xf);
            started = started || digit != 0;
            if (started) {
                put_character(static_cast<std::uint8_t>(digit_character(digit, false)));
            }
        }
        return;
    }
    case 'f':
        format_fixed(va_arg(arguments, double), specification);
        return;
    case 'g':
        format_general(false, specification.plus, specification.precision, va_arg(arguments, double));
        return;
    case 'G':
        format_general(true, specification.plus, specification.precision, va_arg(arguments, double));
        return;
    default:
        put_character(conversion >= FIRST_MULTIBYTE_BYTE ? REPLACEMENT_CHARACTER : conversion);
        return;
    }
}

void FormatOutput::flush_pending() {
    std::int32_t consumed = 0;
    auto const code_point = decode_utf8(pending_bytes.data(), pending_count, &consumed, nullptr);
    sink(context, consumed == pending_count ? code_point : REPLACEMENT_CHARACTER, false);
    pending_count = 0;
}

void FormatOutput::flush_if_pending() {
    if (pending_count >= 1) {
        flush_pending();
    }
}

void FormatOutput::put_character(std::uint32_t character) {
    flush_if_pending();
    sink(context, character, false);
}

void FormatOutput::put_repeated(std::uint32_t character, std::int32_t count) {
    for (std::int32_t index = 0; index < count; ++index) {
        put_character(character);
    }
}

void FormatOutput::put_byte(std::uint8_t byte) {
    if (byte < FIRST_MULTIBYTE_BYTE) {
        put_character(byte);
        return;
    }
    auto const starts_sequence = byte >= 0xc0;
    if (starts_sequence ? pending_count >= 1 : pending_count == PENDING_BYTE_CAPACITY) {
        flush_pending();
    }
    pending_bytes[static_cast<std::size_t>(pending_count)] = static_cast<char>(byte);
    ++pending_count;
}

void FormatOutput::put_wide_character(std::int32_t character) {
    flush_if_pending();
    auto const unit = static_cast<std::uint16_t>(character);
    if (character >= FIRST_SUPPLEMENTARY_CODE_POINT || (unit & 0xfc00) == 0xd800 || (unit & 0xfc00) == 0xdc00) {
        sink(context, REPLACEMENT_CHARACTER, false);
        return;
    }
    sink(context, static_cast<std::uint32_t>(character), false);
}

void format_to_sink(void* context, CharacterSink sink, char const* format, std::va_list arguments) {
    FormatOutput output = {.context = context, .sink = sink};
    std::va_list remaining_arguments;
    va_copy(remaining_arguments, arguments);
    FormatOutput::ConversionSpecification specification;
    auto state = FormatState::text;
    std::int32_t position = 0;
    while (format[position] != 0) {
        auto const character = static_cast<std::uint8_t>(format[position]);
        switch (state) {
        case FormatState::text:
            ++position;
            if (character != '%') {
                output.put_byte(character);
                break;
            }
            output.flush_if_pending();
            specification = {};
            state = FormatState::flags;
            break;
        case FormatState::flags:
            switch (character) {
            case '%':
                output.put_character('%');
                state = FormatState::text;
                ++position;
                break;
            case '+':
                specification.plus = true;
                ++position;
                break;
            case '-':
                specification.left_aligned = true;
                ++position;
                break;
            case '0':
                specification.zero_padded = specification.zero_padded || !specification.left_aligned;
                ++position;
                break;
            default:
                state = FormatState::width;
                break;
            }
            break;
        case FormatState::width:
            if (is_digit(character)) {
                specification.width = appended_decimal_digit(specification.width, character);
                ++position;
                break;
            }
            state = FormatState::dot;
            if (character == '*') {
                auto const requested_width = va_arg(remaining_arguments, std::int32_t);
                specification.left_aligned = specification.left_aligned || requested_width < 0;
                specification.width = wrapped_absolute(requested_width);
                ++position;
            }
            break;
        case FormatState::dot:
            if (character != '.') {
                state = FormatState::length;
                break;
            }
            state = FormatState::precision;
            ++position;
            break;
        case FormatState::precision:
            if (character == '*') {
                auto const requested_precision = va_arg(remaining_arguments, std::int32_t);
                specification.precision = requested_precision < 0 ? UNSET_PRECISION : requested_precision;
                state = FormatState::length;
                ++position;
                break;
            }
            if (is_digit(character)) {
                specification.precision_digits = appended_decimal_digit(specification.precision_digits, character);
                ++position;
                break;
            }
            specification.precision = specification.precision_digits;
            state = FormatState::length;
            break;
        case FormatState::length:
            if (character == 'l') {
                state = specification.long_size ? FormatState::conversion : FormatState::length;
                specification.long_long_size = specification.long_long_size || specification.long_size;
                specification.long_size = true;
                ++position;
                break;
            }
            state = FormatState::conversion;
            if (character == 'z') {
                specification.long_long_size = true;
                ++position;
            }
            break;
        case FormatState::conversion:
            output.convert(character, specification, remaining_arguments);
            state = FormatState::text;
            ++position;
            break;
        }
    }
    va_end(remaining_arguments);
    output.flush_if_pending();
    sink(context, 0, true);
}

void FormatOutput::format_general(bool uppercase, bool plus, std::int32_t precision, double value) {
    auto const digits = precision < 0 ? DEFAULT_FRACTION_DIGITS : precision;
    auto const* const conversion = GENERAL_CONVERSIONS[(plus ? 2u : 0u) + (uppercase ? 1u : 0u)];
    std::array<char, STACK_GENERAL_BUFFER_SIZE> stack_buffer{};
    std::vector<char> heap_buffer;
    auto* buffer = stack_buffer.data();
    auto buffer_size = stack_buffer.size();
    if (static_cast<std::uint32_t>(digits) > 90) {
        buffer_size = static_cast<std::uint32_t>(digits + 10);
        heap_buffer.resize(buffer_size);
        buffer = heap_buffer.data();
    }
    std::snprintf(buffer, buffer_size, conversion, digits, value);
    flush_if_pending();
    for (auto const* cursor = buffer; *cursor != 0; ++cursor) {
        sink(context, character_code(*cursor), false);
    }
}

void append_text_character(void* text, std::uint32_t character, bool finished) {
    if (finished) {
        return;
    }
    auto& target = *static_cast<std::string*>(text);
    if (character < FIRST_MULTIBYTE_BYTE) {
        target.push_back(static_cast<char>(character));
        return;
    }
    Utf8Encoding encoding;
    auto const count = encoding.encode_code_point(character);
    for (std::int32_t index = 0; index < count; ++index) {
        target.push_back(static_cast<char>(encoding.bytes[static_cast<std::size_t>(index)]));
    }
}

void format_text(std::string& text, char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(text, format, arguments);
    va_end(arguments);
}

void format_text_arguments(std::string& text, char const* format, std::va_list arguments) {
    text.clear();
    format_to_sink(&text, &append_text_character, format, arguments);
}

std::string formatted_text(char const* format, ...) {
    std::string text;
    std::va_list arguments;
    va_start(arguments, format);
    format_to_sink(&text, &append_text_character, format, arguments);
    va_end(arguments);
    return text;
}

void append_formatted_text(std::string& text, char const* format, ...) {
    std::array<char, FORMAT_BUFFER_SIZE> buffer;
    std::va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer.data(), buffer.size(), format, arguments);
    va_end(arguments);
    text.append(buffer.data());
}

void format_with_thousands_separators(std::int64_t value, std::string* result) {
    std::string current;
    std::string accumulated;
    std::int64_t remaining = value;
    std::size_t previous_length = 0;
    bool continues = true;
    while (continues) {
        auto const quotient = remaining / 1000;
        format_text(current, "%d", remaining - quotient * 1000);
        auto const current_length = current.size();
        if (!accumulated.empty()) {
            current.append(previous_length == 1 ? ",00" : (previous_length == 2 ? ",0" : ","));
            current.append(accumulated.data(), accumulated.size());
        }
        std::swap(current, accumulated);
        continues = static_cast<std::uint64_t>(remaining) + 999 > 0x7ce;
        previous_length = current_length;
        remaining = quotient;
    }
    if (value < 0) {
        current.assign("-");
        current.append(accumulated.data(), accumulated.size());
        std::swap(current, accumulated);
    }
    *result = accumulated;
}

}
