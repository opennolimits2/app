#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct ConvertedTriangle {
    std::array<std::array<std::int32_t, 3>, 5> corner_indices;
    std::uint32_t smoothing_group;
    bool reversed;
    IntrusivePointer<RefObject> material;

    ConvertedTriangle() {}
    ConvertedTriangle(ConvertedTriangle const& other) = default;
    ConvertedTriangle& operator=(ConvertedTriangle const&) = delete;

    void set_material(RefObject* replacement);
};

}
