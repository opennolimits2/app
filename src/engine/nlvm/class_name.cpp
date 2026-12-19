#include "engine/nlvm/class_name.hpp"

#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/vm_exception.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string>

namespace engine::nlvm {
namespace {
constexpr std::size_t UNKNOWN_LENGTH = static_cast<std::size_t>(-1);
}

ClassName::ClassName(ClassNameText const& name) : text(name.text), length(name.length) {
    auto const counted = length == UNKNOWN_LENGTH ? std::strlen(text) : length;
    name_hash = java_name_hash(text, counted);
}

ClassName::ClassName(char const* source, std::size_t source_length) {
    auto const counted = source_length == UNKNOWN_LENGTH ? std::strlen(source) : source_length;
    cached_name.resize(counted, '\0');
    for (std::size_t index = 0; index < counted; ++index) {
        cached_name[index] = source[index];
    }
    text = cached_name.data();
    length = counted;
    name_hash = java_name_hash(text, counted);
}

ClassName::ClassName(std::string const& source, bool copy) {
    if (copy) {
        cached_name.assign(source);
        text = cached_name.data();
    } else {
        text = source.data();
    }
    length = source.size();
    name_hash = java_name_hash(text, length);
}

ClassName* ClassName::assign(ClassName const& other) {
    if (this == &other) {
        return this;
    }
    auto const* const source = other.text;
    auto const counted = other.length == UNKNOWN_LENGTH ? std::strlen(source) : other.length;
    cached_name.resize(counted, '\0');
    for (std::size_t index = 0; index < counted; ++index) {
        cached_name[index] = source[index];
    }
    text = cached_name.data();
    length = counted;
    name_hash = java_name_hash(text, counted);
    return this;
}

bool ClassName::equals(ClassName const& other) const {
    if (text == other.text) {
        return true;
    }
    if (length != other.length) {
        return false;
    }
    if (length == 0) {
        return true;
    }
    if (text[0] != other.text[0]) {
        return false;
    }
    std::size_t index = 1;
    while (index != length && text[index] == other.text[index]) {
        ++index;
    }
    return index >= length;
}

bool ClassName::equals_string(std::string const& other) const {
    if (length != other.size()) {
        return false;
    }
    if (length == 0) {
        return true;
    }
    auto const* const other_text = other.data();
    if (text[0] != other_text[0]) {
        return false;
    }
    std::size_t index = 1;
    while (index != length && text[index] == other_text[index]) {
        ++index;
    }
    return index >= length;
}

std::string ClassName::to_string() const {
    return std::string(text, length);
}

void slashes_to_dots(std::string& text) {
    auto const size = text.size();
    for (std::size_t index = 0; index < size; ++index) {
        if (text[index] == '/') {
            text[index] = '.';
        }
    }
}

void dots_to_slashes(std::string& text) {
    auto const size = text.size();
    for (std::size_t index = 0; index < size; ++index) {
        if (text[index] == '.') {
            text[index] = '/';
        }
    }
}
}
