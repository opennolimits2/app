#pragma once

#include <array>
#include <cstdint>

namespace engine {

struct SharedResourceClass {
    std::array<char, 19> name = {};

    SharedResourceClass();
};

}
