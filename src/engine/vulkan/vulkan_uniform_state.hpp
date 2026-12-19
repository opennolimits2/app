#pragma once

#include "engine/render_program.hpp"
#include "engine/vector.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_frame_ring.hpp"
#include "engine/vulkan/vulkan_state_block.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace engine {
struct GameObject;
struct RenderQueue;
}

namespace engine::vulkan {

struct VulkanRenderProgram;

struct VulkanUniformState {
    static constexpr std::size_t ENVIRONMENT_VECTORS = 0x400;
    static constexpr std::size_t BLOCK_COUNT = 4;
    static constexpr std::size_t ENVIRONMENT_RANGE_BLOCK = 3;
    static constexpr std::uint32_t FRAGMENT_BASE_SHIFT = 16;
    static constexpr std::uint32_t NOT_INSTANCED_BASES = UINT32_MAX;

    VulkanUniformState();

    void invalidate();
    void update_state_block(VulkanRenderProgram const& program);
    void write_group(UniformArrayGroup const& group, GameObject const* object, float fade);
    void write_entity_parameters(EntityParametersCommand const& command, RenderQueue const* queue);
    void write_fade(FadeCommand const& command, RenderQueue const* queue);
    void apply_light(LightCommand const& command);
    void apply_sun_light(SunLightCommand const& command);
    bool upload(VulkanFrameRing& ring, VulkanRenderProgram const& program);
    void push_environment_bases(VkCommandBuffer recording, VkPipelineLayout layout, VulkanRenderProgram const& program, bool instanced);
    std::uint32_t environment_bases() const;

    VkDescriptorSet descriptor_set = VK_NULL_HANDLE;
    std::array<std::uint32_t, BLOCK_COUNT> offsets = {};

private:
    template <typename Value>
    void store_state(Value& field, std::type_identity_t<Value> const& value) {
        store_state_bytes(&field, &value, sizeof(Value));
    }

    struct RangedEnvironment {
        std::uint32_t base = 0;
        std::int32_t copied_vectors = 0;
        bool written = true;
    };

    void store_state_bytes(void* field, void const* value, std::size_t bytes);
    void write_item(UniformArrayItem const& item, Vector4<float>* values, float fade);
    void mark_environment_written(std::uint32_t array);
    bool needs_upload(std::size_t block, VulkanRenderProgram const& program) const;
    std::size_t block_bytes(std::size_t block, VulkanRenderProgram const& program) const;
    std::byte const* block_data(std::size_t block) const;
    std::uint32_t environment_range_demand(VulkanRenderProgram const& program) const;
    bool blocks_current(VulkanRenderProgram const& program) const;
    void start_environment_range(std::byte* data, VkDeviceSize bytes);
    bool copy_to_environment_range(VulkanRenderProgram const& program);

    VulkanStateBlock state_block{};
    std::array<std::vector<Vector4<float>>, 2> environment;
    std::array<bool, BLOCK_COUNT> dirty = {true, true, true, true};
    std::array<std::int32_t, 2> uploaded_vectors = {};
    std::array<RangedEnvironment, 2> ranged;
    std::byte* range_data = nullptr;
    std::uint32_t range_used_vectors = 0;
    std::uint32_t range_capacity_vectors = 0;
    std::uint32_t pushed_bases = 0;
    bool bases_pushed = false;
    Vector4<float> light_direction = {.x = 0, .y = 0, .z = 0, .w = 1};
    Vector4<float> light_color = {};
};

}
