#include "engine/v_string_w.hpp"

#include "engine/float_classification.hpp"
#include "engine/locale_scope.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/text_format.hpp"
#include "engine/unicode.hpp"
#include "engine/utf16_encoding.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/utf8_encoding.hpp"
#include "engine/wide_string.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <string>

namespace engine {
namespace {
void append_formatted_character(void* text, std::uint32_t character, bool finished) {
    static_cast<VStringW*>(text)->append_character_unless(static_cast<wchar_t>(character), finished);
}

constexpr auto NOT_FOUND = ~std::size_t{0};

constexpr wchar_t EXPONENT_CHARACTER = L'E';
}

void VStringW::append_utf8_as_utf16(char const* text) {
    Utf8Decoder decoder{.cursor = text};
    Utf16Encoding encoding;
    for (auto code_point = decoder.next(); code_point != 0; code_point = decoder.next()) {
        auto count = encoding.encode_utf16(code_point);
        if (count == 0) {
            append_character(L'?');
            continue;
        }
        for (std::int32_t unit = 0; unit < count; ++unit) {
            append_character(static_cast<wchar_t>(encoding.units[unit]));
        }
    }
}

void VStringW::complete_general_text() {
    if (find_character(L'.', 0) == NOT_FOUND) {
        auto const exponent = find_character(EXPONENT_CHARACTER, 0);
        if (exponent == NOT_FOUND) {
            append(L".0");
        } else {
            insert(exponent, L".0");
        }
    }
    auto const exponent = find_character(EXPONENT_CHARACTER, 0);
    if (exponent == NOT_FOUND) {
        return;
    }
    auto position = exponent + 1;
    if (size() > position) {
        if (c_str()[exponent + 1] == L'+') {
            erase(position, 1);
        } else {
            position = (c_str()[exponent + 1] == L'-' ? position : exponent) + 1;
        }
    }
    while (size() > position && c_str()[position] == L'0') {
        erase(position, 1);
    }
}

VStringW& VStringW::append_character(wchar_t character) {
    auto count = size();
    resize(count + 1);
    set_character(count, character);
    return *this;
}

void VStringW::append_character_unless(wchar_t character, bool skip) {
    if (skip) {
        return;
    }
    append_character(character);
}

bool VStringW::ends_with_type_marker() const {
    if (size() == 0) {
        return false;
    }
    auto const* const text = c_str();
    auto const last = text[size() - 1];
    return last == 0x44 || last == 0x46 || last == 0x64 || last == 0x66;
}

bool VStringW::equals(wchar_t const* text) const {
    auto const* data = c_str();
    std::size_t matched = 0;
    for (; text[matched] != 0; ++matched) {
        if (text[matched] != data[matched]) {
            return false;
        }
    }
    return matched == size();
}

bool VStringW::is_less_than(VStringW const& other) const {
    auto const own_size = size();
    auto const other_size = other.size();
    for (std::size_t index = 0;; ++index) {
        if (own_size == index) {
            return own_size != other_size;
        }
        if (other_size == index) {
            return false;
        }
        auto const own_character = c_str()[index];
        auto const other_character = other.c_str()[index];
        if (own_character != other_character) {
            return own_character < other_character;
        }
    }
}

void VStringW::remove_null_characters() {
    auto count = size();
    for (auto index = count; index-- > 0;) {
        if (c_str()[index] == 0) {
            erase(index, 1);
        }
    }
}

void VStringW::trim() {
    auto length = size();
    if (length == 0) {
        return;
    }
    std::size_t trailing = 0;
    while (trailing != length && static_cast<std::uint32_t>(c_str()[length - 1 - trailing]) <= 0x20) {
        ++trailing;
    }
    if (trailing != 0) {
        length -= trailing;
        erase(length, trailing);
    }
    if (length == 0) {
        return;
    }
    std::size_t leading = 0;
    while (leading != length && static_cast<std::uint32_t>(c_str()[leading]) <= 0x20) {
        ++leading;
    }
    if (leading != 0) {
        erase(0, leading);
    }
}

void VStringW::convert_to_lower_case() {
    auto const length = size();
    for (std::size_t index = 0; index != length; ++index) {
        auto const character = static_cast<std::uint32_t>(c_str()[index]);
        if (std::iswupper(static_cast<std::wint_t>(character)) != 0) {
            set_character(index, static_cast<wchar_t>(std::towlower(static_cast<std::wint_t>(character))));
        }
    }
}

std::size_t VStringW::find_character(std::int32_t character, std::size_t start) const {
    auto const character_count = size();
    if (character_count <= start) {
        return NOT_FOUND;
    }
    for (auto index = start; index != character_count; ++index) {
        if (static_cast<std::int32_t>(c_str()[index]) == character) {
            return index;
        }
    }
    return NOT_FOUND;
}

void VStringW::format(char const* format_text, ...) {
    std::va_list arguments;
    va_start(arguments, format_text);
    resize(0);
    format_to_sink(this, &append_formatted_character, format_text, arguments);
    va_end(arguments);
}

void VStringW::assign_float_text(float value) {
    if (is_positive_infinity_float(value)) {
        assign(L"Infinity");
        return;
    }
    if (is_negative_infinity_float(value)) {
        assign(L"-Infinity");
        return;
    }
    if (value != value) {
        assign(L"NaN");
        return;
    }
    ClassicLocaleScope const locale;
    format("%.7G", static_cast<double>(value));
    complete_general_text();
}

void VStringW::assign_double_text(double value) {
    if (is_positive_infinity(value)) {
        assign(L"Infinity");
        return;
    }
    if (is_negative_infinity(value)) {
        assign(L"-Infinity");
        return;
    }
    if (value != value) {
        assign(L"NaN");
        return;
    }
    ClassicLocaleScope const locale;
    format("%.15G", value);
    complete_general_text();
}

void VStringW::assign_long_text(std::int64_t value) {
    std::int32_t digits = 1;
    std::int64_t divisor = 1;
    if (static_cast<std::uint64_t>(value) + 9 >= 0x13) {
        std::int64_t remaining = value;
        do {
            remaining /= 10;
            ++digits;
            divisor *= 10;
        } while (static_cast<std::uint64_t>(remaining) + 9 > 0x12);
    }
    if (value < 0) {
        resize(1);
        set_character(0, L'-');
    } else {
        resize(0);
    }
    ++digits;
    auto remaining = value;
    do {
        auto const quotient = remaining / divisor;
        auto const remainder = remaining - quotient * divisor;
        divisor /= 10;
        remaining = remainder < 0 ? -remainder : remainder;
        auto const digit = static_cast<std::int32_t>(quotient);
        append_character(static_cast<wchar_t>((digit < 0 ? -digit : digit) + 0x30));
        --digits;
    } while (digits > 1);
}

void VStringW::insert_character(std::size_t position, wchar_t character) {
    auto count = size();
    resize(count + 1);
    for (auto index = count; index > position; --index) {
        set_character(index, c_str()[index - 1]);
    }
    set_character(position, character);
}

void VStringW::insert(std::size_t position, wchar_t const* text) {
    for (auto const* cursor = text; *cursor != 0; ++cursor) {
        insert_character(position++, *cursor);
    }
}

VStringW& VStringW::assign_utf8(char const* text) {
    resize(0);
    append_utf8_as_utf16(text);
    return *this;
}

void VStringW::assign_utf8_string(std::string const& text) {
    reserve(text.size());
    auto const* data = text.data();
    resize(0);
    append_utf8_as_utf16(data);
}

void VStringW::to_ascii(std::string& ascii) const {
    auto const length = size();
    ascii.clear();
    ascii.reserve(length);
    for (std::size_t index = 0; index < length; ++index) {
        auto const code_point = static_cast<std::uint32_t>(c_str()[index]);
        ascii.push_back(code_point < 0x100 ? to_latin1(code_point) : '?');
    }
}

void VStringW::get_utf8_text(std::string& text) const {
    Utf8Encoding encoding;
    auto const count = size();
    text.clear();
    text.reserve(count);
    auto const* const code_points = c_str();
    for (std::size_t index = 0; index < count; ++index) {
        if (encoding.encode(static_cast<std::int32_t>(code_points[index])) < 1) {
            text.push_back('?');
            continue;
        }
        encoding.append_to(text);
    }
}

std::string VStringW::utf8_text() const {
    std::string text;
    get_utf8_text(text);
    return text;
}
}
