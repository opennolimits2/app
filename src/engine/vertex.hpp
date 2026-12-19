#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {

struct Vertex {
    Vector3<float> position;
    Vector3<float> normal;
    std::array<Vector2<float>, 2> texture_coordinates;
    std::uint32_t color = 0;

    void clear();
    bool operator==(Vertex const& other) const;
    bool operator<(Vertex const& other) const;
    bool has_normal() const;
    bool is_opposite(Vertex const& other) const;

private:
    std::array<float, 10> components() const;
};

}
