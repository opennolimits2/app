#include "nolimits/paths.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/item_list.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/path_geometry.hpp"
#include "nolimits/terrain.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace nolimits {
void PathMaterial::load_resources(engine::JobState* job) {
    if (resources_loaded) {
        return;
    }
    resources_loaded = true;
    {
        auto fresh = surface.load_resource(job, PathMaterialVariant::blank);
        std::swap(loaded_resources[1], fresh);
    }
    {
        auto fresh = surface.load_resource(job, PathMaterialVariant::decal);
        std::swap(loaded_resources[0], fresh);
    }
    {
        auto fresh = surface.load_resource(job, PathMaterialVariant::lit);
        std::swap(loaded_resources[2], fresh);
    }
}

bool PathMaterial::read(engine::JobState& job, engine::FilePath const& path) {
    auto const properties = surface.read_properties(job, path);
    if (properties == nullptr) {
        return false;
    }
    auto value = 0.0f;
    if (properties->get_float_by_name("uvscale", value)) {
        uv_scale[0] = value;
        uv_scale[1] = value;
        return true;
    }
    if (properties->get_float_by_name("uscale", value)) {
        uv_scale[0] = value;
    }
    if (properties->get_float_by_name("vscale", value)) {
        uv_scale[1] = value;
    }
    return true;
}

PathMaterial::PathMaterial(PathMaterial&& other) noexcept
    : surface(std::move(other.surface)),
      loaded_resources(std::move(other.loaded_resources)),
      uv_scale(other.uv_scale),
      index(other.index),
      resources_loaded(other.resources_loaded) {
}

PathMaterial& PathMaterial::operator=(PathMaterial&& other) noexcept {
    surface = std::move(other.surface);
    std::swap(loaded_resources, other.loaded_resources);
    uv_scale = other.uv_scale;
    index = other.index;
    resources_loaded = other.resources_loaded;
    return *this;
}

PathMaterial::~PathMaterial() = default;
}
