#include "engine/sdl/sdl_vulkan_platform.hpp"

#include "engine/log_function.hpp"

#include <SDL3/SDL_vulkan.h>

namespace engine::sdl {

SDLVulkanPlatform::SDLVulkanPlatform() {
    library_loaded = SDL_Vulkan_LoadLibrary(nullptr);
    if (!library_loaded) {
        log_detail("Vulkan loader not available: %s\n", SDL_GetError());
    }
}

SDLVulkanPlatform::~SDLVulkanPlatform() {
    if (library_loaded) {
        SDL_Vulkan_UnloadLibrary();
    }
}

bool SDLVulkanPlatform::loaded() const {
    return library_loaded;
}

PFN_vkGetInstanceProcAddr SDLVulkanPlatform::instance_procedure_loader() const {
    if (!library_loaded) {
        return nullptr;
    }
    return reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
}

std::vector<char const*> SDLVulkanPlatform::required_instance_extensions() const {
    Uint32 count = 0;
    auto const* const names = SDL_Vulkan_GetInstanceExtensions(&count);
    if (names == nullptr) {
        return {};
    }
    return std::vector<char const*>(names, names + count);
}

bool SDLVulkanPlatform::supports_presentation(VkInstance instance, VkPhysicalDevice device, std::uint32_t queue_family) const {
    return SDL_Vulkan_GetPresentationSupport(instance, device, queue_family);
}

}
