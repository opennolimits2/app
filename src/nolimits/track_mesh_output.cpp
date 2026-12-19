#include "nolimits/track_mesh_output.hpp"

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto MAIN_MATERIAL_NAME = "AUTOMAIN";

constexpr std::size_t MAIN_MATERIAL_REFERENCE = 4;
}

engine::RefObject* TrackMeshOutput::main_material() {
    if (references[MAIN_MATERIAL_REFERENCE] != nullptr) {
        return references[MAIN_MATERIAL_REFERENCE].get();
    }
    std::uint16_t const flags = 0;
    references[MAIN_MATERIAL_REFERENCE] = render_style->cached_named_material(MAIN_MATERIAL_NAME, &flags);
    return references[MAIN_MATERIAL_REFERENCE].get();
}

namespace {
constexpr std::size_t MATERIAL_REFERENCE = 3;
}

engine::RefObject* TrackMeshOutput::railroad_plank_material() {
    if (references[MATERIAL_REFERENCE] != nullptr) {
        return references[MATERIAL_REFERENCE].get();
    }
    std::uint16_t const flags = 0;
    references[MATERIAL_REFERENCE] = render_style->cached_named_material("AUTOTIERAILROADPLANK", &flags);
    return references[MATERIAL_REFERENCE].get();
}

engine::RefObject* TrackMeshOutput::tie_material() {
    if (references[0] != nullptr) {
        return references[0].get();
    }
    std::uint16_t const flags = 0;
    references[0] = render_style->cached_named_material("AUTOTIE", &flags);
    return references[0].get();
}
}
