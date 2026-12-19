#include "engine/vulkan/vulkan_input_layout_cache.hpp"

#include "engine/allege.hpp"

namespace engine::vulkan {

std::uint32_t VulkanInputLayoutCache::identify(VulkanInputLayout const& layout) {
    std::scoped_lock const lock(mutex);
    for (std::size_t index = 0; index < layouts.size(); ++index) {
        if (layouts[index] == layout) {
            return static_cast<std::uint32_t>(index);
        }
    }
    layouts.push_back(layout);
    return static_cast<std::uint32_t>(layouts.size() - 1);
}

VulkanInputLayout const& VulkanInputLayoutCache::layout(std::uint32_t identifier) {
    std::scoped_lock const lock(mutex);
    ASSERT_VECTOR_INDEX(identifier, layouts.size());
    return layouts[identifier];
}

void VulkanInputLayoutCache::clear() {
    std::scoped_lock const lock(mutex);
    layouts.clear();
}

}
