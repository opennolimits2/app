#pragma once

#include <mutex>
#include <set>
#include <string_view>

namespace engine::vulkan {

struct VulkanNotImplemented {
    static void report(std::string_view function_name);

private:
    static std::mutex& reported_mutex();
    static std::set<std::string_view>& reported_names();
};

}
