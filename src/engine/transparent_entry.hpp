#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/shader_flag.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct EntityParameters;
struct GameObject;
struct IndexedGeometry;
struct TransparentBatch;
struct VertexInputLayout;

enum class TransparentEntryType : std::uint8_t {
    indexed = 0,
    batch = 1,
};

struct TransparentEntry {
    TransparentEntryType type = TransparentEntryType::indexed;
    VertexInputLayout const* layout = nullptr;
    TransparentBatch const* batch = nullptr;
    std::uint16_t const* indices = nullptr;
    EntityParameters* parameters = nullptr;
    void* current_render_state = nullptr;
    GameObject const* object = nullptr;
    float object_factor = 0;
    Matrix4x4<float> transform;
    std::int32_t item_count = 0;
    ShaderFlag flags{};
    std::uint8_t queue_index = 0;

    IndexedGeometry indexed_geometry() const;
};
}
