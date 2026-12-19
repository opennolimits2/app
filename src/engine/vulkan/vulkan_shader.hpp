#pragma once

#include "engine/glsl/shader_reflection.hpp"
#include "engine/shared_resource.hpp"
#include "engine/vulkan/vulkan_shader_proxy.hpp"
#include "engine/vulkan/vulkan_texture_kind.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace engine::vulkan {

struct VulkanShader : SharedResource {
    static constexpr std::size_t TEXTURE_UNIT_COUNT = 16;

    explicit VulkanShader(std::shared_ptr<VulkanShaderProxy> shader_proxy);

    std::optional<std::int32_t> queue_location(std::int32_t parameter_index) const;
    std::int32_t uniform_vector_count() const;

    std::shared_ptr<VulkanShaderProxy> proxy;
    glsl::ShaderReflection reflection;
    std::array<VulkanTextureKind, TEXTURE_UNIT_COUNT> texture_kinds = {};
    std::uint32_t attribute_mask = 0;
    std::uint32_t color_output_count = 0;
};

}
