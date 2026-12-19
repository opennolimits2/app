#include "engine/vertex.hpp"

#include <array>
#include <cstddef>

namespace engine {

std::array<float, 10> Vertex::components() const {
    auto const& [first, second] = texture_coordinates;
    return {position.x, position.y, position.z, normal.x, normal.y, normal.z, first.x, first.y, second.x, second.y};
}

bool Vertex::has_normal() const {
    return normal.x != 0.0f || normal.y != 0.0f || normal.z != 0.0f;
}

bool Vertex::is_opposite(Vertex const& other) const {
    if (position.x != other.position.x) {
        return false;
    }
    if (position.y != other.position.y) {
        return false;
    }
    if (position.z != other.position.z) {
        return false;
    }
    return normal.x * other.normal.x + normal.y * other.normal.y + normal.z * other.normal.z < 0.0f;
}

void Vertex::clear() {
    *this = {};
}

bool Vertex::operator==(Vertex const& other) const {
    auto const left = components();
    auto const right = other.components();
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (left[index] != right[index]) {
            return false;
        }
    }
    return color == other.color;
}

bool Vertex::operator<(Vertex const& other) const {
    auto const left = components();
    auto const right = other.components();
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (left[index] < right[index]) {
            return true;
        }
        if (left[index] != right[index]) {
            return false;
        }
    }
    return color < other.color;
}
}
