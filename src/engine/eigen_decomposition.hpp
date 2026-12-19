#pragma once

#include <array>
#include <cstdint>

namespace engine {

using EigenMatrix = std::array<std::array<float, 3>, 3>;


struct EigenDecomposition {
    std::int32_t size = 3;
    EigenMatrix matrix{};
    std::array<float, 3> diagonal{};
    std::array<float, 3> subdiagonal{};

    void decompose_symmetric3();

private:
    bool tridiagonal_ql();
};

}
