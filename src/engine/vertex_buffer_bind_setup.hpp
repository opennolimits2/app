#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct VertexBufferBinding {
    std::uint8_t array = 0;
    std::uint8_t attribute = 0;
};

struct VertexBufferBindSetup {
    std::uint32_t attribute_mask = 0;
    std::uint8_t binding_count = 0;
    std::array<VertexBufferBinding, 32> bindings;
    std::array<std::uint8_t, 6> instance_attributes = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

    ~VertexBufferBindSetup();
    bool differs(VertexBufferBindSetup const& other) const;
    static std::shared_ptr<VertexBufferBindSetup> unique(std::shared_ptr<VertexBufferBindSetup> setup);
};

std::vector<std::weak_ptr<VertexBufferBindSetup>>& vertex_buffer_bind_setups();

}
