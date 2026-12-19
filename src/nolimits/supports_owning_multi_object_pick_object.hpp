#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/support.hpp"

#include <cstdint>
#include <map>

namespace nolimits {
struct Supports;

struct SupportsOwningMultiObjectPickObject : PickObject {
    ~SupportsOwningMultiObjectPickObject() override;
    template <typename Vector>
    static auto* supports_element(Vector const& vector, std::uint64_t index);
    template <auto Supports::*nodes>
    bool node_pick_available(std::uint64_t index) const;
    template <auto Supports::*nodes, std::int32_t line>
    void set_node_pick_selected(bool selected, std::uint64_t index);
    template <auto Supports::*nodes, std::int32_t line>
    bool node_pick_selected(std::uint64_t index) const;
    template <auto Supports::*nodes, std::int32_t line>
    Support* node_pick_at(std::uint64_t index) const;
    template <auto Supports::*nodes, std::int32_t line>
    engine::Vector3<float> node_pick_position(std::uint64_t index) const;

    Supports* owner_supports = nullptr;
};
}
