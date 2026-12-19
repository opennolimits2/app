#include "engine/shared_resource_key.hpp"
#include "engine/shared_resource_key_less.hpp"
#include "engine/shared_resource.hpp"

#include "engine/allege.hpp"
#include "engine/engine_textures.hpp"
#include "engine/mutex.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/render_targets.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/texture.hpp"
#include "engine/texture_load_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

namespace engine {
void build_shared_resource_key(SharedResourceKey& key, char const* class_name, std::size_t size, void const* data) {
    key.bytes.reserve(std::strlen(class_name) + size * 2 + 3);
    key.append_text(class_name, true);
    if (data == nullptr) {
        return;
    }
    key.append(size, data, true);
}

SharedResource::~SharedResource() {
    MutexScope const scope(shared_resource_registry_mutex());
    std::erase_if(shared_resource_registry(), [](auto const& entry) { return entry.second.expired(); });
}

void register_shared_resource(SharedResourceKey const& key, std::shared_ptr<SharedResource> const& resource) {
    if (resource == nullptr || key.bytes.size() == 0) {
        return;
    }
    MutexScope const scope(shared_resource_registry_mutex());
    shared_resource_registry()[key] = resource;
    resource->registered = true;
}

std::shared_ptr<SharedResource> get_shared_resource(SharedResourceKey const& key) {
    MutexScope const scope(shared_resource_registry_mutex());
    auto const found = shared_resource_registry().find(key);
    if (found == shared_resource_registry().end()) {
        return {};
    }
    return found->second.lock();
}

std::shared_ptr<Texture> get_shared_texture(SharedResourceKey const& key) {
    return get_shared_resource_as<Texture>(key);
}

SharedResourceRegistry& shared_resource_registry() {
    static auto* const registry = new SharedResourceRegistry();
    return *registry;
}

Mutex& shared_resource_registry_mutex() {
    static Mutex mutex;
    return mutex;
}

std::array<SharedResourceClass, 18>& engine_resource_classes() {
    static std::array<SharedResourceClass, 18> classes;
    return classes;
}

char const* texture_resource_type() {
    return engine_resource_classes()[1].name.data();
}

char const* cube_map_resource_type() {
    return engine_resource_classes()[2].name.data();
}

char const* cube_map_faces_resource_type() {
    return engine_resource_classes()[3].name.data();
}

char const* combined_texture_resource_class() {
    return engine_resource_classes()[5].name.data();
}

char const* colored_texture_resource_type() {
    return engine_resource_classes()[6].name.data();
}

char const* constant_color_resource_class() {
    return engine_resource_classes()[7].name.data();
}

char const* bump_texture_resource_type() {
    return engine_resource_classes()[9].name.data();
}

char const* modulated_texture_resource_class() {
    return engine_resource_classes()[10].name.data();
}

char const* radial_falloff_resource_class() {
    return engine_resource_classes()[11].name.data();
}

char const* random_noise_resource_class() {
    return engine_resource_classes()[12].name.data();
}

char const* ambient_occlusion_kernel_resource_class() {
    return engine_resource_classes()[13].name.data();
}

char const* placeholder_texture_resource_class() {
    return engine_resource_classes()[15].name.data();
}

char const* render_buffer_resource_class() {
    return engine_resource_classes()[16].name.data();
}

char const* render_texture_resource_class() {
    return engine_resource_classes()[17].name.data();
}
}
