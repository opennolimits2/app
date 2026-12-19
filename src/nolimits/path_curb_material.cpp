#include "nolimits/paths.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/item_list.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/path_geometry.hpp"
#include "nolimits/support_beam_custom_material.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {

engine::IntrusivePointer<engine::RefObject> PathCurbMaterial::prepare_curb_resources(engine::JobState* job, BeamType* curb_beam_type) {
    *curb_beam_type = beam_type;
    if (beam_type != BeamType::hollow_beam) {
        return shared_object;
    }
    if (shared_object == nullptr) {
        if (surface.texture_paths[0].text.empty()) {
            return {};
        }
        shared_object.reset(new SupportBeamCustomMaterial);
        auto* const current = static_cast<SupportBeamCustomMaterial*>(shared_object.get());
        auto const margin = width * 0.06666667f;
        auto const remaining = height - margin;
        auto const reduced = margin * -2.0f + width;
        auto const total = remaining * 2.0f + reduced;
        auto const widened = margin * 0x1.6a09e6p1f + total;
        auto const first_scale = 1.0f / widened * 0.75f;
        current->first_scale = first_scale;
        current->second_scale = first_scale / 1.9f;
        static_cast<SupportBeamCustomMaterial*>(shared_object.get())->edge_width = margin;
        auto fresh = surface.load_resource(job, PathMaterialVariant::curb);
        auto* const holder = static_cast<SupportBeamCustomMaterial*>(shared_object.get());
        std::swap(holder->material, fresh);
    }
    return shared_object;
}

bool PathCurbMaterial::read(engine::JobState& job, engine::FilePath const& path) {
    auto const properties = surface.read_properties(job, path);
    if (properties == nullptr) {
        return false;
    }
    beam_type = BeamType::hollow_beam;
    properties->get_float_by_name("width", width);
    properties->get_float_by_name("height", height);
    properties->get_float_by_name("heightAbovePath", height_above_path);
    return true;
}

PathCurbMaterial::PathCurbMaterial(PathCurbMaterial&& other) noexcept
    : surface(std::move(other.surface)),
      shared_object(std::move(other.shared_object)),
      index(other.index),
      width(other.width),
      height(other.height),
      height_above_path(other.height_above_path),
      color(other.color),
      beam_type(other.beam_type) {
}

PathCurbMaterial& PathCurbMaterial::operator=(PathCurbMaterial&& other) noexcept {
    surface = std::move(other.surface);
    std::swap(shared_object, other.shared_object);
    index = other.index;
    width = other.width;
    height = other.height;
    height_above_path = other.height_above_path;
    color = other.color;
    beam_type = other.beam_type;
    return *this;
}

PathCurbMaterial::~PathCurbMaterial() = default;
}
