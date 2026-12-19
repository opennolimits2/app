#include "engine/utf8_decoder.hpp"

#include "engine/unicode.hpp"
#include "engine/utf8_encoding.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

bool is_ascii(char const* text) {
    signed char character = 0;
    do {
        character = static_cast<signed char>(*text++);
    } while (character > 0);
    return character == 0;
}

namespace {

bool is_continuation_byte(char byte) {
    return static_cast<signed char>(byte) < -0x40;
}

}

bool is_valid_utf8(char const* text) {
    if (text == nullptr) {
        return false;
    }
    while (true) {
        auto const lead = static_cast<std::uint8_t>(*text);
        if (lead == '\t' || lead == '\n' || lead == '\r') {
            ++text;
            continue;
        }
        if (lead == 0) {
            return true;
        }
        if (lead >= 0x20 && lead <= 0x7e) {
            ++text;
            continue;
        }
        if (lead >= 0xc2 && lead <= 0xdf) {
            if (!is_continuation_byte(text[1])) {
                return false;
            }
            text += 2;
        } else if (lead == 0xe0) {
            if ((static_cast<std::uint8_t>(text[1]) & 0xe0) != 0xa0 || !is_continuation_byte(text[2])) {
                return false;
            }
            text += 3;
        } else if ((lead >= 0xe1 && lead <= 0xec) || lead == 0xee || lead == 0xef) {
            if (!is_continuation_byte(text[1]) || !is_continuation_byte(text[2])) {
                return false;
            }
            text += 3;
        } else if (lead == 0xed) {
            if (static_cast<signed char>(text[1]) > -0x61 || !is_continuation_byte(text[2])) {
                return false;
            }
            text += 3;
        } else if (lead == 0xf0) {
            if (static_cast<std::uint8_t>(static_cast<std::uint8_t>(text[1]) + 0x70) > 0x2f || !is_continuation_byte(text[2]) ||
                !is_continuation_byte(text[3])) {
                return false;
            }
            text += 4;
        } else if (lead >= 0xf1 && lead <= 0xf3) {
            if (!is_continuation_byte(text[1]) || !is_continuation_byte(text[2]) || !is_continuation_byte(text[3])) {
                return false;
            }
            text += 4;
        } else if (lead == 0xf4) {
            if (static_cast<signed char>(text[1]) > -0x71 || !is_continuation_byte(text[2]) || !is_continuation_byte(text[3])) {
                return false;
            }
            text += 4;
        } else {
            return false;
        }
    }
}

std::uint32_t latin1_to_unicode(char character) {
    return static_cast<std::uint8_t>(character);
}

std::uint32_t windows_1252_to_unicode(std::int32_t character) {
    static constexpr std::array<std::uint32_t, 0x20> table = {
        0x20ac, 0x3f,   0x201a, 0x192,  0x201e, 0x2026, 0x2020, 0x2021, 0x2c6,  0x2030, 0x160,  0x2039, 0x152,  0x3f,   0x17d,  0x3f,
        0x3f,   0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc,  0x2122, 0x161,  0x203a, 0x153,  0x3f,   0x17e,  0x178};
    auto const index = static_cast<std::uint32_t>(character) ^ 0xffffff80u;
    if (index >= table.size()) {
        return static_cast<std::uint8_t>(character);
    }
    return table[index];
}

std::uint32_t mac_roman_to_unicode(std::uint8_t character) {
    static constexpr std::array<std::uint16_t, 0x80> table = {
        0x00c4, 0x00c5, 0x00c7, 0x00c9, 0x00d1, 0x00d6, 0x00dc, 0x00e1, 0x00e0, 0x00e2, 0x00e4, 0x00e3, 0x00e5, 0x00e7, 0x00e9, 0x00e8,
        0x00ea, 0x00eb, 0x00ed, 0x00ec, 0x00ee, 0x00ef, 0x00f1, 0x00f3, 0x00f2, 0x00f4, 0x00f6, 0x00f5, 0x00fa, 0x00f9, 0x00fb, 0x00fc,
        0x2020, 0x00b0, 0x00a2, 0x00a3, 0x00a7, 0x2022, 0x00b6, 0x00df, 0x00ae, 0x00a9, 0x2122, 0x00b4, 0x00a8, 0x2260, 0x00c6, 0x00d8,
        0x221e, 0x00b1, 0x2264, 0x2265, 0x00a5, 0x00b5, 0x2202, 0x2211, 0x220f, 0x03c0, 0x222b, 0x00aa, 0x00ba, 0x03a9, 0x00e6, 0x00f8,
        0x00bf, 0x00a1, 0x00ac, 0x221a, 0x0192, 0x2248, 0x2206, 0x00ab, 0x00bb, 0x2026, 0x00a0, 0x00c0, 0x00c3, 0x00d5, 0x0152, 0x0153,
        0x2013, 0x2014, 0x201c, 0x201d, 0x2018, 0x2019, 0x00f7, 0x25ca, 0x00ff, 0x0178, 0x2044, 0x20ac, 0x2039, 0x203a, 0xfb01, 0xfb02,
        0x2021, 0x00b7, 0x201a, 0x201e, 0x2030, 0x00c2, 0x00ca, 0x00c1, 0x00cb, 0x00c8, 0x00cd, 0x00ce, 0x00cf, 0x00cc, 0x00d3, 0x00d4,
        0xf8ff, 0x00d2, 0x00da, 0x00db, 0x00d9, 0x0131, 0x02c6, 0x02dc, 0x00af, 0x02d8, 0x02d9, 0x02da, 0x00b8, 0x02dd, 0x02db, 0x02c7};
    if (character < 0x80) {
        return character;
    }
    return table[character - 0x80];
}

void windows_1252_to_utf8(char const* text, std::string& converted) {
    converted.clear();
    for (; *text != '\0'; ++text) {
        auto const code_point = windows_1252_to_unicode(static_cast<std::uint8_t>(*text));
        std::array<char, 3> bytes;
        std::size_t count = 1;
        if (code_point < 0x80) {
            bytes[0] = static_cast<char>(code_point);
        } else if (code_point < 0x800) {
            bytes[0] = static_cast<char>((code_point >> 6) | 0xc0);
            bytes[1] = static_cast<char>(0x80 | (code_point & 0x3f));
            count = 2;
        } else {
            bytes[0] = static_cast<char>(0xe2);
            bytes[1] = static_cast<char>(code_point >> 6);
            bytes[2] = static_cast<char>(code_point | 0x80);
            count = 3;
        }
        converted.insert(converted.size(), bytes.data(), count);
    }
}

char to_latin1(std::uint32_t code_point) {
    return static_cast<char>(code_point < 0x100 ? code_point : '?');
}

bool unicode_to_latin1(std::vector<std::uint32_t> const& characters, std::string& text, bool reserve) {
    if (reserve) {
        text.reserve(text.size() + characters.size());
    } else {
        text.clear();
        text.reserve(characters.size());
    }
    auto lossy = false;
    for (auto const code_point : characters) {
        lossy |= code_point > 0xff;
        text.push_back(to_latin1(code_point));
    }
    return !lossy;
}

namespace {

struct DecodedCharacter {
    std::uint32_t code_point = 0;
    std::int32_t consumed = 0;
    std::int32_t required = 0;
};

constexpr std::uint32_t REPLACEMENT_CHARACTER = '?';

bool is_continuation(std::uint32_t byte) {
    return (byte & 0xc0) == 0x80;
}

DecodedCharacter decoded_character(std::uint8_t const* bytes, std::int32_t count) {
    if (count < 1) {
        return {.code_point = 0, .consumed = 0, .required = 1};
    }
    std::uint32_t const lead = bytes[0];
    if (lead < 0x80) {
        return {.code_point = lead, .consumed = 1, .required = 0};
    }
    if ((lead & 0xe0) == 0xc0) {
        if (static_cast<std::uint32_t>(count) < 2) {
            return {.code_point = 0, .consumed = 0, .required = 2};
        }
        std::uint32_t const second = bytes[1];
        if (!is_continuation(second)) {
            return {.code_point = REPLACEMENT_CHARACTER, .consumed = 2, .required = 0};
        }
        return {.code_point = (lead << 6) + second - 0x3080, .consumed = 2, .required = 0};
    }
    if ((lead & 0xf0) == 0xe0) {
        if (static_cast<std::uint32_t>(count) < 3) {
            return {.code_point = 0, .consumed = 0, .required = 3};
        }
        std::uint32_t const second = bytes[1];
        std::uint32_t const third = bytes[2];
        if (!is_continuation(second) || !is_continuation(third)) {
            return {.code_point = REPLACEMENT_CHARACTER, .consumed = 3, .required = 0};
        }
        return {.code_point = (lead << 12) + (second << 6) + third - 0xe2080, .consumed = 3, .required = 0};
    }
    if ((lead & 0xf8) == 0xf0) {
        if (static_cast<std::uint32_t>(count) < 4) {
            return {.code_point = 0, .consumed = 0, .required = 4};
        }
        std::uint32_t const second = bytes[1];
        std::uint32_t const third = bytes[2];
        std::uint32_t const fourth = bytes[3];
        if (!is_continuation(second) || !is_continuation(third) || !is_continuation(fourth)) {
            return {.code_point = REPLACEMENT_CHARACTER, .consumed = 4, .required = 0};
        }
        return {.code_point = (lead << 18) + (second << 12) + (third << 6) + fourth - 0x3c82080, .consumed = 4, .required = 0};
    }
    return {.code_point = REPLACEMENT_CHARACTER, .consumed = 1, .required = 0};
}

}

std::uint32_t decode_utf8(char const* bytes, std::int32_t count, std::int32_t* consumed, std::int32_t* required) {
    auto const decoded = decoded_character(reinterpret_cast<std::uint8_t const*>(bytes), count);
    *consumed = decoded.consumed;
    if (required != nullptr) {
        *required = decoded.required;
    }
    return decoded.code_point;
}

bool utf8_to_unicode(char const* text, std::vector<std::uint32_t>& characters) {
    characters.clear();
    Utf8Decoder decoder = {.cursor = text};
    for (auto code_point = decoder.next(); code_point != 0; code_point = decoder.next()) {
        characters.push_back(code_point);
    }
    return !decoder.invalid;
}

bool unicode_to_utf8(std::vector<std::uint32_t> const& characters, std::string& text) {
    text.clear();
    Utf8Encoding encoding;
    for (auto const code_point : characters) {
        auto const count = encoding.encode_code_point(code_point);
        if (count == 0) {
            return false;
        }
        for (std::int32_t index = 0; index < count && encoding.bytes[static_cast<std::size_t>(index)] != 0; ++index) {
            text.push_back(static_cast<char>(encoding.bytes[static_cast<std::size_t>(index)]));
        }
    }
    return true;
}

}
