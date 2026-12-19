#pragma once

#include "engine/flags.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_style_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct CoasterIntern;
struct PathTable;
struct Track;

enum class SteelCatwalkSurface {
    catwalk_a,
    catwalk_c,
    catwalk_floor,
    catwalk_b,
    station_roof,
    corrugated_metal,
    corrugated_roof,
};

enum class SegmentQuadFlag {
    edge_first_second = 1u << 0,
    edge_second_third = 1u << 1,
    edge_third_fourth = 1u << 2,
    edge_fourth_first = 1u << 3,
    sides = edge_first_second | edge_second_third | edge_third_fourth | edge_fourth_first,
    raised = 1u << 4,
    explicit_texture_coordinates = 1u << 5,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::SegmentQuadFlag> = true;

namespace nolimits {

struct SegmentQuad {
    std::array<engine::Vector3<float>, 4> corners;
    std::array<engine::Vector3<float>, 4> normals;
    std::array<engine::Vector2<float>, 4> texture_coordinates;
    SegmentQuadFlag flags;
    bool computes_normals;
    bool flat_bottom_normals;
    bool triangle;
};

struct SegmentQuadBatch {
    engine::JobState* job_state;
    CoasterIntern* intern;
    PathTable* table;
    Track const* track;
    CoasterStyleSettings style_settings;
    std::vector<SegmentQuad> quads;
    std::uint64_t limit;
    std::uint32_t first_color;
    std::uint32_t second_color;
    SteelCatwalkSurface surface;
    std::array<engine::Vector2<float>, 4> texture_coordinates;
    bool reflective;
    bool builds_occluder;
    SegmentQuadFlag quad_flags;

    SegmentQuadBatch(engine::JobState* batch_job_state, CoasterIntern* batch_intern, PathTable* batch_table, Track const* batch_track,
                     SteelCatwalkSurface batch_surface, CoasterStyleSettings const* source_settings, std::uint64_t batch_first_color,
                     std::uint64_t batch_second_color, bool batch_reflective, std::uint64_t batch_limit, bool batch_builds_occluder);
    SegmentQuadBatch(SegmentQuadBatch const&) = delete;
    SegmentQuadBatch& operator=(SegmentQuadBatch const&) = delete;
    ~SegmentQuadBatch();

    CoasterStyleSettings& settings() {
        return style_settings;
    }

    CoasterStyleSettings const& settings() const {
        return style_settings;
    }
    void append_ribbon_quad(engine::Vector3<float> const* start, engine::Vector3<float> const* end, float width);
    void append_quad(engine::Vector3<float> const* first, engine::Vector3<float> const* second, engine::Vector3<float> const* third,
                     engine::Vector3<float> const* fourth);
    void append_quad_with_normals(engine::Vector3<float> const* first, engine::Vector3<float> const* first_normal, engine::Vector3<float> const* second,
                                  engine::Vector3<float> const* second_normal, engine::Vector3<float> const* third, engine::Vector3<float> const* third_normal,
                                  engine::Vector3<float> const* fourth, engine::Vector3<float> const* fourth_normal, bool flat_bottom_normals);
    void append_triangle(engine::Vector3<float> const* first, engine::Vector3<float> const* first_normal, engine::Vector3<float> const* second,
                         engine::Vector3<float> const* second_normal, engine::Vector3<float> const* third, engine::Vector3<float> const* third_normal, bool flat_bottom_normals);
    void set_texture_coordinates(engine::Vector2<float> const* first, engine::Vector2<float> const* second, engine::Vector2<float> const* third,
                                 engine::Vector2<float> const* fourth);
    void set_edges(bool first_second, bool second_third, bool third_fourth, bool fourth_first);
    void set_raised(bool enabled);
    void set_explicit_texture_coordinates(bool enabled);
    void build_entities();
    void flush();
};

float roll_search_up(engine::Vector3<float> const* start, engine::Vector3<float> const* end, engine::Vector3<float> const* axis);
float roll_search_down(engine::Vector3<float> const* start, engine::Vector3<float> const* end, engine::Vector3<float> const* axis);

struct Segment;
struct TrackStyle;
struct TrackAttachmentCollection;
struct TrackAttachmentMatch;

struct CatwalkParameters;
struct SupportBeam;

void build_catwalk_frame_run(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track,
                             CoasterStyleSettings* settings, std::uint64_t color, bool reflective,
                             std::vector<engine::Matrix4x3rm<float>>* frames, CatwalkParameters const* catwalk, bool left_active, bool right_active,
                             bool transparent);

struct SegmentExtentsQuadruple {
    double first = 0;
    double second = 0;
    double third = 0;
    double fourth = 0;
};

}
