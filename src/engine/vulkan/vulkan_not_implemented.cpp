#include "engine/vulkan/vulkan_not_implemented.hpp"

#include "engine/log_function.hpp"

namespace engine::vulkan {

std::mutex& VulkanNotImplemented::reported_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::set<std::string_view>& VulkanNotImplemented::reported_names() {
    static std::set<std::string_view> names;
    return names;
}

void VulkanNotImplemented::report(std::string_view function_name) {
    std::scoped_lock const lock(reported_mutex());
    if (!reported_names().insert(function_name).second) {
        return;
    }
    log_warning("%.*s: not implemented in Vulkan yet\n", static_cast<int>(function_name.size()), function_name.data());
}

}
