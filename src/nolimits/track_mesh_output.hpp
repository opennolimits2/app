#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>

namespace nolimits {
struct PathTable;

struct TrackMeshOutput {
    PathTable* render_style;
    std::array<engine::IntrusivePointer<engine::RefObject>, 5> references;

    explicit TrackMeshOutput(PathTable* style) : render_style(style) {}

    TrackMeshOutput(TrackMeshOutput const&) = delete;
    TrackMeshOutput& operator=(TrackMeshOutput const&) = delete;

    engine::RefObject* railroad_plank_material();
    engine::RefObject* minetrain_tie_material();
    engine::RefObject* main_material();
    engine::RefObject* tie_material();
};
}
