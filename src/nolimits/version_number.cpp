#include "nolimits/version_number.hpp"

#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t LAST_COMPONENT = 3;
constexpr std::int64_t MAXIMUM_COMPONENT = 0xff;
constexpr std::int32_t MAXIMUM_FRACTION_INDEX = 3;
constexpr std::uint32_t MAXIMUM_DIGIT = 9;
}

bool VersionNumber::parse_four_components(char const* text) {
    *this = {};
    std::array<std::uint8_t*, 4> const targets = {&major_version, &minor_version, &revision, &build};
    std::string digits;
    auto const* cursor = reinterpret_cast<unsigned char const*>(text);
    for (std::int32_t component = 0; component <= LAST_COMPONENT; ++component) {
        digits.clear();
        for (;; ++cursor) {
            auto const character = *cursor;
            if (character == '\0') {
                if (component != LAST_COMPONENT) {
                    return false;
                }
                break;
            }
            if (character == '.') {
                if (component == LAST_COMPONENT) {
                    return false;
                }
                break;
            }
            if (static_cast<std::uint32_t>(character) - '0' > MAXIMUM_DIGIT) {
                return false;
            }
            digits.push_back(static_cast<char>(character));
        }
        if (digits.empty()) {
            return false;
        }
        char* end = nullptr;
        std::int64_t const value = std::strtoll(digits.c_str(), &end, 10);
        if (value > MAXIMUM_COMPONENT || *end != '\0') {
            return false;
        }
        *targets[component] = static_cast<std::uint8_t>(value);
        if (component != LAST_COMPONENT) {
            ++cursor;
        }
    }
    return true;
}

bool VersionNumber::parse_two_components(char const* text) {
    *this = {};
    std::array<std::uint8_t*, 4> const bytes = {&major_version, &minor_version, &revision, &build};
    auto in_major = true;
    std::int32_t fraction_index = 0;
    for (auto const* cursor = text; *cursor != '\0'; ++cursor) {
        auto const character = static_cast<std::uint8_t>(*cursor);
        if (character == '.') {
            in_major = false;
            fraction_index = 1;
            continue;
        }
        auto const digit = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(character)) - '0');
        if (digit > MAXIMUM_DIGIT) {
            return false;
        }
        if (fraction_index > MAXIMUM_FRACTION_INDEX) {
            return false;
        }
        if (!in_major) {
            *bytes[fraction_index] = static_cast<std::uint8_t>(digit);
            ++fraction_index;
            continue;
        }
        auto const value = static_cast<std::uint32_t>(*bytes[0]) * 10 + digit;
        if (value > MAXIMUM_COMPONENT) {
            return false;
        }
        *bytes[0] = static_cast<std::uint8_t>(value);
    }
    return true;
}

bool VersionNumber::parse(char const* text) {
    std::int32_t dots = 0;
    for (auto const* cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == '.') {
            ++dots;
        }
    }
    if (dots == 3) {
        return parse_four_components(text);
    }
    if (dots == 1) {
        return parse_two_components(text);
    }
    return false;
}

std::string VersionNumber::text() const {
    std::string result;
    engine::format_text(result, "%d.%d.%d.%d", major_version, minor_version, revision, build);
    return result;
}

bool VersionNumber::is_newer_than(VersionNumber const& other) const {
    if (major_version != other.major_version) {
        return major_version > other.major_version;
    }
    if (minor_version != other.minor_version) {
        return minor_version > other.minor_version;
    }
    if (revision != other.revision) {
        return revision > other.revision;
    }
    return build > other.build;
}
}
