#include "engine/string_w.hpp"

#include "engine/runtime_exception.hpp"
#include "engine/scoped_temp_string.hpp"
#include "engine/v_string_w.hpp"
#include "engine/wide_string.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <string>

namespace engine {
namespace {
constexpr std::size_t MINIMUM_CAPACITY = 10;
}

std::size_t StringW::grown_capacity(std::size_t current_capacity, std::size_t needed) {
    auto grown = static_cast<std::size_t>(static_cast<double>(current_capacity) * 1.5);
    if (grown <= needed) {
        grown = needed;
    }
    return grown > MINIMUM_CAPACITY ? grown : MINIMUM_CAPACITY;
}

std::size_t StringW::initial_capacity(std::size_t needed) {
    return needed <= MINIMUM_CAPACITY ? MINIMUM_CAPACITY : needed;
}

StringW::StringW() {
    characters = empty_wide_characters();
}

StringW::StringW(std::string const& text) {
    characters = empty_wide_characters();
    ScopedTempString converted;
    converted.string().assign_utf8_string(text);
    append(converted.string().characters);
}

StringW::StringW(VStringW const& other) {
    auto count = other.size();
    length = count;
    if (count == 0) {
        characters = empty_wide_characters();
        capacity = 0;
        return;
    }
    capacity = initial_capacity(count + 1);
    characters = new wchar_t[capacity];
    std::memcpy(characters, other.characters, count * sizeof(wchar_t) + sizeof(wchar_t));
}

StringW::StringW(StringW&& other) noexcept {
    characters = other.characters;
    capacity = other.capacity;
    length = other.length;
    other.capacity = 0;
    other.length = 0;
    other.characters = empty_wide_characters();
}

StringW::~StringW() {
    auto* data = characters;
    if (data != empty_wide_characters() && data != nullptr) {
        delete[] data;
    }
}

std::size_t StringW::size() const {
    return length;
}

wchar_t* StringW::c_str() const {
    return characters;
}

void StringW::reserve(std::size_t requested) {
    if (requested == 0 || capacity > requested) {
        return;
    }
    capacity = requested + 1;
    auto* old = characters;
    auto* buffer = new wchar_t[capacity];
    if (old == empty_wide_characters()) {
        characters = buffer;
        buffer[0] = 0;
        return;
    }
    std::memcpy(buffer, old, length * sizeof(wchar_t) + sizeof(wchar_t));
    if (old != nullptr) {
        delete[] old;
    }
    characters = buffer;
}

void StringW::erase(std::size_t position, std::size_t count) {
    auto current_length = length;
    auto end = count + position;
    if (end == current_length) {
        resize(position);
        return;
    }
    if (end < current_length) {
        auto* data = characters;
        for (auto index = end; index <= current_length; ++index) {
            data[index - count] = data[index];
        }
    }
    length = current_length - count;
}

void StringW::resize(std::size_t new_length) {
    auto old_length = length;
    if (new_length < old_length) {
        length = new_length;
        characters[new_length] = 0;
        return;
    }
    if (new_length == old_length) {
        return;
    }
    auto* buffer = characters;
    if (capacity <= new_length) {
        auto grown = grown_capacity(capacity, new_length + 1);
        capacity = grown;
        auto* old = characters;
        buffer = new wchar_t[grown];
        if (old != empty_wide_characters()) {
            std::memcpy(buffer, old, old_length * sizeof(wchar_t));
            if (old != nullptr) {
                delete[] old;
                old_length = length;
            }
        }
        characters = buffer;
    }
    std::memset(buffer + old_length, 0, (new_length - old_length) * sizeof(wchar_t) + sizeof(wchar_t));
    length = new_length;
}

void StringW::set_character(std::size_t index, wchar_t character) {
    characters[index] = character;
}

void StringW::insert_character(std::size_t position, wchar_t character) {
    auto old_length = length;
    if (capacity >= old_length + 2) {
        std::memmove(characters + position + 1, characters + position, (old_length - position) * sizeof(wchar_t) + sizeof(wchar_t));
        characters[position] = character;
        length = length + 1;
        return;
    }
    auto grown = old_length + 2 > MINIMUM_CAPACITY ? old_length + 2 : MINIMUM_CAPACITY;
    capacity = grown;
    auto* buffer = new wchar_t[grown];
    auto* old = characters;
    std::memcpy(buffer, old, position * sizeof(wchar_t));
    buffer[position] = character;
    std::memcpy(buffer + position + 1, old + position, (old_length + 1 - position) * sizeof(wchar_t));
    length = old_length + 1;
    if (old != empty_wide_characters() && old != nullptr) {
        delete[] old;
    }
    characters = buffer;
}

void StringW::insert(std::size_t position, wchar_t const* text) {
    auto count = std::wcslen(text);
    if (count == 0) {
        return;
    }
    auto old_length = length;
    auto new_length = old_length + count;
    if (capacity >= new_length + 1) {
        std::memmove(characters + count + position, characters + position, (old_length - position) * sizeof(wchar_t) + sizeof(wchar_t));
        std::memcpy(characters + position, text, count * sizeof(wchar_t));
        length = length + count;
        return;
    }
    auto grown = new_length + 1 > MINIMUM_CAPACITY ? new_length + 1 : MINIMUM_CAPACITY;
    capacity = grown;
    auto* buffer = new wchar_t[grown];
    auto* old = characters;
    std::memcpy(buffer, old, position * sizeof(wchar_t));
    std::memcpy(buffer + position, text, count * sizeof(wchar_t));
    std::memcpy(buffer + position + count, old + position, (old_length - position) * sizeof(wchar_t) + sizeof(wchar_t));
    length = new_length;
    if (old != empty_wide_characters() && old != nullptr) {
        delete[] old;
    }
    characters = buffer;
}

StringW& StringW::assign_moved(StringW& other) {
    if (other.capacity < capacity) {
        std::memcpy(characters, other.characters, other.length * sizeof(wchar_t) + sizeof(wchar_t));
        length = other.length;
        return *this;
    }
    auto const own_length = length;
    length = other.length;
    other.length = own_length;
    auto const own_characters = characters;
    auto const own_capacity = capacity;
    characters = other.characters;
    capacity = other.capacity;
    other.characters = own_characters;
    other.capacity = own_capacity;
    return *this;
}

StringW& StringW::assign(wchar_t const* text) {
    auto* data = characters;
    if (data == text) {
        return *this;
    }
    auto old_length = length;
    auto count = std::wcslen(text);
    length = count;
    if (count == 0) {
        if (data != empty_wide_characters()) {
            data[0] = 0;
        }
        return *this;
    }
    auto aliased = data <= text && data + old_length >= text;
    if (data == empty_wide_characters()) {
        auto capacity_needed = initial_capacity(count + 1);
        capacity = capacity_needed;
        auto* buffer = new wchar_t[capacity_needed];
        characters = buffer;
        std::memcpy(buffer, text, count * sizeof(wchar_t) + sizeof(wchar_t));
        return *this;
    }
    if (count < capacity) {
        if (aliased) {
            std::memmove(data, text, count * sizeof(wchar_t) + sizeof(wchar_t));
        } else {
            std::memcpy(data, text, count * sizeof(wchar_t) + sizeof(wchar_t));
        }
        return *this;
    }
    auto grown = grown_capacity(capacity, count + 1);
    capacity = grown;
    if (aliased) {
        auto* buffer = new wchar_t[grown];
        std::memcpy(buffer, text, count * sizeof(wchar_t) + sizeof(wchar_t));
        if (data != nullptr) {
            delete[] data;
        }
        characters = buffer;
        return *this;
    }
    if (data != nullptr) {
        delete[] data;
        grown = capacity;
    }
    auto* buffer = new wchar_t[grown];
    characters = buffer;
    std::memcpy(buffer, text, length * sizeof(wchar_t) + sizeof(wchar_t));
    return *this;
}

StringW& StringW::assign_utf8(char const* text) {
    resize(0);
    append_utf8_as_utf16(text);
    return *this;
}

StringW& StringW::append_character(wchar_t character) {
    auto old_length = length;
    auto new_length = old_length + 1;
    auto* old = characters;
    auto* buffer = old;
    if (new_length >= capacity) {
        if (old == empty_wide_characters()) {
            auto capacity_needed = old_length + 2 > MINIMUM_CAPACITY ? old_length + 2 : MINIMUM_CAPACITY;
            capacity = capacity_needed;
            buffer = new wchar_t[capacity_needed];
            characters = buffer;
            buffer[0] = 0;
        } else {
            auto grown = grown_capacity(capacity, old_length + 2);
            capacity = grown;
            buffer = new wchar_t[grown];
            std::memcpy(buffer, old, old_length * sizeof(wchar_t) + sizeof(wchar_t));
            if (old != nullptr) {
                delete[] old;
            }
            characters = buffer;
        }
    }
    length = new_length;
    buffer[old_length] = character;
    buffer[old_length + 1] = 0;
    return *this;
}

StringW& StringW::append(wchar_t const* text) {
    auto count = std::wcslen(text);
    if (count == 0) {
        return *this;
    }
    auto old_length = length;
    auto* old = characters;
    auto new_length = old_length + count;
    if (new_length < capacity) {
        std::memcpy(old + old_length, text, count * sizeof(wchar_t) + sizeof(wchar_t));
        length = length + count;
        return *this;
    }
    if (old == empty_wide_characters()) {
        auto capacity_needed = initial_capacity(count + 1);
        capacity = capacity_needed;
        auto* buffer = new wchar_t[capacity_needed];
        characters = buffer;
        std::memcpy(buffer, text, (count + 1) * sizeof(wchar_t));
        length = count;
        return *this;
    }
    auto grown = grown_capacity(capacity, new_length + 1);
    capacity = grown;
    auto* buffer = new wchar_t[grown];
    std::memcpy(buffer, old, old_length * sizeof(wchar_t));
    if (old <= text && old + old_length >= text) {
        std::memcpy(buffer + old_length, text, count * sizeof(wchar_t) + sizeof(wchar_t));
        if (old != nullptr) {
            delete[] old;
            old_length = length;
        }
        characters = buffer;
        length = old_length + count;
        return *this;
    }
    if (old != nullptr) {
        delete[] old;
        old_length = length;
    }
    characters = buffer;
    std::memcpy(buffer + old_length, text, count * sizeof(wchar_t) + sizeof(wchar_t));
    length = old_length + count;
    return *this;
}
}
