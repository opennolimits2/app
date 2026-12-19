#include "engine/wavefront_text.hpp"

#include "engine/fast_atof.hpp"

#include <cstdint>
#include <string>

namespace engine {

namespace {

}

bool next_wavefront_token(std::string& line, std::string& token, bool skips_trailing_whitespace) {
    token.clear();
    while (!line.empty() && static_cast<std::uint8_t>(line.front()) <= 0x20) {
        line.erase(0, 1);
    }
    while (!line.empty() && static_cast<std::uint8_t>(line.front()) >= 0x20 + 1) {
        token.push_back(line.front());
        line.erase(0, 1);
    }
    if (skips_trailing_whitespace) {
        while (!line.empty() && static_cast<std::uint8_t>(line.front()) <= 0x20) {
            line.erase(0, 1);
        }
    }
    return !token.empty();
}

bool next_wavefront_float(std::string& line, std::string& token, float& value) {
    auto const found = next_wavefront_token(line, token, true);
    if (found) {
        value = static_cast<float>(fast_atof(token.c_str()));
    }
    return found;
}


}
