#pragma once

#include "engine/allege.hpp"
#include "engine/base_object.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/shared_resource_key_less.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <type_traits>
#include <vector>

namespace engine {
struct Mutex;
struct RenderBuffer;
struct SharedResourceClass;
struct Texture;

struct SharedResource : BaseObject {
    ~SharedResource() override;

    bool registered = false;
};

using SharedResourceRegistry = std::map<SharedResourceKey, std::weak_ptr<SharedResource>, SharedResourceKeyLess>;

SharedResourceRegistry& shared_resource_registry();
Mutex& shared_resource_registry_mutex();
std::array<SharedResourceClass, 18>& engine_resource_classes();
std::shared_ptr<SharedResource> get_shared_resource(SharedResourceKey const& key);
std::shared_ptr<Texture> get_shared_texture(SharedResourceKey const& key);
void register_shared_resource(SharedResourceKey const& key, std::shared_ptr<SharedResource> const& resource);
void build_shared_resource_key(SharedResourceKey& key, char const* class_name, std::size_t size, void const* data);

struct ScopedSharedResourceKey {
    SharedResourceKey key;
};

template <typename... Values>
std::vector<std::uint8_t> shared_resource_key_data(Values const&... values) {
    static_assert(((std::has_unique_object_representations_v<Values> || std::is_floating_point_v<Values>) && ...));
    std::vector<std::uint8_t> data((sizeof(Values) + ... + 0));
    auto* destination = data.data();
    auto const append = [&destination](auto const& value) {
        auto const bytes = std::bit_cast<std::array<std::uint8_t, sizeof(value)>>(value);
        destination = std::ranges::copy(bytes, destination).out;
    };
    (append(values), ...);
    return data;
}

template <typename Resource>
std::shared_ptr<Resource> get_shared_resource_as(SharedResourceKey const& key) {
    auto base = get_shared_resource(key);
    if (base == nullptr) {
        return {};
    }
    auto result = std::dynamic_pointer_cast<Resource>(base);
    if (result == nullptr) {
        Tools::intern_error("getSharedResource: Invalid class");
    }
    return result;
}

}
