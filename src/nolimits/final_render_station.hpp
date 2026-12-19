#pragma once

#include "engine/matrix.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_pair.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct CreationMeshBuilder;
struct NLSection;
struct SectionOrSegment;
struct Terrain;
struct StationGateExtents;

void station_neighbor_matches(NLSection const* section, bool* previous_matches, bool* next_matches);

std::int32_t station_stairs(Terrain const* terrain, engine::Vector3<float> const& start, engine::Vector3<float> const& direction, engine::Vector3<float>& end,
                            float& adjusted_step_height, float step_length, float width, float step_height);

inline NLSection const* as_section(SectionOrSegment const* section) {
    return static_cast<NLSection const*>(section);
}

}
