#include "engine/vulkan/vulkan_shader.hpp"

#include "engine/lowlevelshader/low_level_shader_program.hpp"

#include <algorithm>
#include <utility>

namespace engine::vulkan {

VulkanShader::VulkanShader(std::shared_ptr<VulkanShaderProxy> shader_proxy) : proxy(std::move(shader_proxy)) {}

std::optional<std::int32_t> VulkanShader::queue_location(std::int32_t parameter_index) const {
    for (auto const& group : reflection.uniform_groups) {
        for (auto const& item : group.items) {
            if (item.type != lowlevelshader::ProgramParameterBinding::program_env || item.parameter_index > parameter_index ||
                item.vector_count + item.parameter_index <= parameter_index) {
                continue;
            }
            return item.uniform_array_start_index + (parameter_index - item.parameter_index);
        }
    }
    return std::nullopt;
}

std::int32_t VulkanShader::uniform_vector_count() const {
    std::int32_t count = 0;
    for (auto const& group : reflection.uniform_groups) {
        count = std::max(count, group.total_vector_count);
    }
    return count;
}

}
