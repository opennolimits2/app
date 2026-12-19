#include "engine/wide_string.hpp"

#include "engine/runtime_exception.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/v_string_w.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>

namespace engine {

namespace {

constexpr std::size_t TEMPORARY_MINIMUM_HEAP_CAPACITY = 0x200;
constexpr std::uint32_t UTF8_ONE_BYTE_LIMIT = 0x7f;
constexpr std::uint32_t UTF8_TWO_BYTE_LIMIT = 0x7ff;
constexpr std::uint32_t UTF8_CONTINUATION = 0x80;
constexpr std::uint32_t UTF8_CONTINUATION_MASK = 0x3f;

}

template <int inline_capacity>
TempStringTemplate<inline_capacity>::TempStringTemplate() {
    characters = inline_characters.data();
    inline_characters[0] = 0;
}

template <int inline_capacity>
TempStringTemplate<inline_capacity>::~TempStringTemplate() {
    if (capacity != 0 && characters != nullptr) {
        delete[] characters;
    }
}

template <int inline_capacity>
std::size_t TempStringTemplate<inline_capacity>::size() const {
    return length;
}

template <int inline_capacity>
wchar_t* TempStringTemplate<inline_capacity>::c_str() const {
    return characters;
}

template <int inline_capacity>
void TempStringTemplate<inline_capacity>::reserve(std::size_t) {
}

template <int inline_capacity>
void TempStringTemplate<inline_capacity>::erase(std::size_t position, std::size_t count) {
    auto current_length = length;
    auto end = count + position;
    if (end <= current_length) {
        auto* data = characters;
        for (auto index = end; index <= current_length; ++index) {
            data[index - count] = data[index];
        }
    }
    length = current_length - count;
}

template <int inline_capacity>
void TempStringTemplate<inline_capacity>::resize(std::size_t new_length) {
    auto old_length = length;
    if (new_length < old_length) {
        characters[new_length] = 0;
        length = new_length;
        return;
    }
    if (new_length == old_length) {
        return;
    }
    auto needed = new_length + 1;
    auto heap_capacity = capacity;
    if (heap_capacity != 0) {
        if (needed > heap_capacity) {
            auto doubled = heap_capacity * 2;
            auto grown = needed > doubled ? needed : doubled;
            capacity = grown;
            auto* buffer = new wchar_t[grown];
            auto* old = characters;
            std::memcpy(buffer, old, old_length * sizeof(wchar_t) + sizeof(wchar_t));
            if (old != nullptr) {
                delete[] old;
                old_length = length;
            }
            characters = buffer;
        }
    } else if (needed > static_cast<std::size_t>(inline_capacity)) {
        auto grown = needed > TEMPORARY_MINIMUM_HEAP_CAPACITY ? needed : TEMPORARY_MINIMUM_HEAP_CAPACITY;
        capacity = grown;
        characters = new wchar_t[grown];
        std::memcpy(characters, inline_characters.data(), old_length * sizeof(wchar_t) + sizeof(wchar_t));
    }
    std::memset(characters + old_length + 1, 0, (new_length - old_length) * sizeof(wchar_t));
    length = new_length;
}

template <int inline_capacity>
void TempStringTemplate<inline_capacity>::set_character(std::size_t index, wchar_t character) {
    characters[index] = character;
}

template <int inline_capacity>
TempStringTemplate<inline_capacity>& TempStringTemplate<inline_capacity>::append_character(wchar_t character) {
    VStringW::append_character(character);
    return *this;
}

template <int inline_capacity>
TempStringTemplate<inline_capacity>& TempStringTemplate<inline_capacity>::assign(wchar_t const* text) {
    auto* data = characters;
    auto heap_capacity = capacity;
    auto const addressable = heap_capacity == 0 ? static_cast<std::size_t>(inline_capacity) : heap_capacity;
    if (data <= text && data + addressable > text) {
        throw_runtime_exception("Overlapping of strings not supported");
    }
    auto const count = std::wcslen(text);
    length = count;
    auto const needed = count + 1;
    auto grown = std::size_t{0};
    if (heap_capacity != 0) {
        if (needed > heap_capacity) {
            if (data != nullptr) {
                delete[] data;
                heap_capacity = capacity;
            }
            grown = heap_capacity * 2;
        }
    } else if (needed >= static_cast<std::size_t>(inline_capacity) + 1) {
        grown = TEMPORARY_MINIMUM_HEAP_CAPACITY;
    }
    if (grown != 0) {
        grown = needed > grown ? needed : grown;
        capacity = grown;
        data = new wchar_t[grown];
        characters = data;
    }
    std::memcpy(data, text, needed * sizeof(wchar_t));
    return *this;
}

template <int inline_capacity>
TempStringTemplate<inline_capacity>& TempStringTemplate<inline_capacity>::assign_utf8(char const* text) {
    VStringW::assign_utf8(text);
    return *this;
}

template <int inline_capacity>
TempStringTemplate<inline_capacity>& TempStringTemplate<inline_capacity>::append(wchar_t const* text) {
    auto const count = std::wcslen(text);
    if (count == 0) {
        return *this;
    }
    auto* data = characters;
    auto const heap_capacity = capacity;
    auto const addressable = heap_capacity == 0 ? static_cast<std::size_t>(inline_capacity) : heap_capacity;
    if (data <= text && data + addressable > text) {
        throw_runtime_exception("Overlapping of strings not supported");
    }
    auto old_length = length;
    auto const needed = count + old_length + 1;
    auto* buffer = data;
    if (heap_capacity != 0) {
        if (needed > heap_capacity) {
            auto const doubled = heap_capacity * 2;
            auto const grown = needed > doubled ? needed : doubled;
            capacity = grown;
            buffer = new wchar_t[grown];
            std::memcpy(buffer, data, old_length * sizeof(wchar_t));
            if (data != nullptr) {
                delete[] data;
                old_length = length;
            }
            characters = buffer;
        }
    } else if (needed >= static_cast<std::size_t>(inline_capacity) + 1) {
        auto const grown = needed > TEMPORARY_MINIMUM_HEAP_CAPACITY ? needed : TEMPORARY_MINIMUM_HEAP_CAPACITY;
        capacity = grown;
        buffer = new wchar_t[grown];
        characters = buffer;
        std::memcpy(buffer, inline_characters.data(), old_length * sizeof(wchar_t));
    }
    std::memcpy(buffer + old_length, text, count * sizeof(wchar_t) + sizeof(wchar_t));
    length = length + count;
    return *this;
}

template struct TempStringTemplate<256>;

void assign_wide_from_utf8(std::wstring& target, char const* text) {
    target.clear();
    Utf8Decoder decoder{.cursor = text};
    for (auto character = decoder.next(); character != 0; character = decoder.next()) {
        target.push_back(static_cast<wchar_t>(character));
    }
}

void lowercase_wide(std::wstring& text) {
    for (auto& character : text) {
        if (std::iswupper(static_cast<std::wint_t>(character)) != 0) {
            character = static_cast<wchar_t>(std::towlower(static_cast<std::wint_t>(character)));
        }
    }
}

std::string utf8_from_wide(std::wstring const& text) {
    std::string result;
    for (auto const character : text) {
        auto const code_point = static_cast<std::uint32_t>(character);
        if (code_point <= UTF8_ONE_BYTE_LIMIT) {
            result.push_back(static_cast<char>(code_point));
            continue;
        }
        if (code_point <= UTF8_TWO_BYTE_LIMIT) {
            result.push_back(static_cast<char>(0xc0 | (code_point >> 6)));
            result.push_back(static_cast<char>(UTF8_CONTINUATION | (code_point & UTF8_CONTINUATION_MASK)));
            continue;
        }
        if ((code_point >> 16) == 0) {
            result.push_back(static_cast<char>(0xe0 | (code_point >> 12)));
            result.push_back(static_cast<char>(UTF8_CONTINUATION | ((code_point >> 6) & UTF8_CONTINUATION_MASK)));
            result.push_back(static_cast<char>(UTF8_CONTINUATION | (code_point & UTF8_CONTINUATION_MASK)));
            continue;
        }
        if ((code_point >> 16) > 0x10) {
            result.push_back('?');
            continue;
        }
        result.push_back(static_cast<char>(0xf0 | (code_point >> 18)));
        result.push_back(static_cast<char>(UTF8_CONTINUATION | ((code_point >> 12) & UTF8_CONTINUATION_MASK)));
        result.push_back(static_cast<char>(UTF8_CONTINUATION | ((code_point >> 6) & UTF8_CONTINUATION_MASK)));
        result.push_back(static_cast<char>(UTF8_CONTINUATION | (code_point & UTF8_CONTINUATION_MASK)));
    }
    return result;
}

wchar_t* empty_wide_characters() {
    static wchar_t empty_characters = 0;
    return &empty_characters;
}

}
