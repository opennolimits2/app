#pragma once

#include "engine/index_slice.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct IndexBuffer;
struct Shader;
struct VertexBuffer;
struct VertexInputLayout;
}

namespace nolimits {
struct PointLightVolume {
    engine::IndexSlice index_slice;
    std::shared_ptr<engine::VertexInputLayout> input_layout;
    std::shared_ptr<engine::IndexBuffer> owned_index_buffer;
    std::shared_ptr<engine::VertexBuffer> vertex_buffer;
    std::shared_ptr<engine::Shader> shader;

    PointLightVolume() = default;
    PointLightVolume(PointLightVolume const&) = delete;
    PointLightVolume& operator=(PointLightVolume const&) = delete;
    void clear();
    void build(std::shared_ptr<engine::Shader> const* shader, bool inside);
    void build_frustum(std::shared_ptr<engine::Shader> const* shader, bool inside);

private:
    void upload(std::shared_ptr<engine::Shader> const* shader, std::array<engine::Vector3<float>, 8> const& corners,
                std::array<std::uint8_t, 36> const& cube_indices);
};
}
