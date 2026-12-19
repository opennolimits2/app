#pragma once

#include "engine/dynamic_draw.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"
#include "engine/vulkan/vulkan_input_layout.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace engine {
struct VertexBufferBindSetup;
}

namespace engine::vulkan {

struct VulkanDynamicDraw : DynamicDraw {
    static constexpr std::uint32_t MINIMUM_STORAGE_LIMIT = 0x40000;
    static constexpr std::size_t INPUT_LAYOUT_CACHE_SIZE = 0x40;
    static constexpr std::uint32_t MAXIMUM_ATTRIBUTES = 6;

    struct Block {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        std::uint8_t* data = nullptr;
        std::uint64_t frame_serial = 0;
    };

    struct InputLayoutEntry {
        std::shared_ptr<VertexBufferBindSetup> bind_setup;
        std::uint32_t input_layout = 0;
        DynamicVertexFlag vertex_flags{};
    };

    std::uint32_t write_offset = 0;
    Block block;
    VulkanBuffer quad_index_buffer;
    VulkanBuffer sequential_index_buffer;
    std::array<InputLayoutEntry, INPUT_LAYOUT_CACHE_SIZE> input_layouts;

    VulkanDynamicDraw();
    ~VulkanDynamicDraw() override;
    void begin_primitives(DynamicPrimitiveType primitive) override;
    void end_primitives() override;

    bool set_primitive_mode(DynamicPrimitiveType primitive);
    std::optional<std::uint32_t> input_layout_for(std::shared_ptr<VertexBufferBindSetup> const& bind_setup);

private:
    std::optional<VulkanInputLayout> create_input_layout(VertexBufferBindSetup const& bind_setup) const;
};

}
