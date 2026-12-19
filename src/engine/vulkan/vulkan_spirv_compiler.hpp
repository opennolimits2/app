#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engine::vulkan {

struct VulkanSpirvCompiler {
    static std::optional<std::vector<std::uint32_t>> compile(VkShaderStageFlagBits stage, std::string_view source, std::string& messages);

private:
    static void initialize_process();
};

}
