#pragma once

#include <string>

namespace engine::gui {

struct TextPair {
    std::string narrow;
    std::wstring wide;

    bool assign(char const* text);
};

}
