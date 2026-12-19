#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct CatwalkParameters;
struct CoasterIntern;
struct CoasterStyleSettings;
struct PathTable;

struct CatwalkRailingLine {
    std::vector<engine::Vector3<float>> points;
    engine::Vector2<float> offset;

    void add_point(engine::Matrix4x3rm<float> const& frame);
    void add_point_at(float x, engine::Matrix4x3rm<float> const& frame);
    void subdivide(std::size_t index, std::uint32_t segment_count);
};

struct CatwalkRailingFrames {
    engine::Matrix4x3rm<float> entry;
    engine::Matrix4x3rm<float> first_branch_near;
    engine::Matrix4x3rm<float> first_branch_far;
    engine::Matrix4x3rm<float> second_branch_near;
    engine::Matrix4x3rm<float> second_branch_far;
};

struct CatwalkRailingBuilder {
    engine::JobState* job_state;
    CoasterIntern* intern;
    PathTable* table;
    CatwalkParameters const* catwalk;
    CoasterStyleSettings const* settings;

    void build(CatwalkRailingFrames const& frames, bool transparent) const;

private:
    void add_handrail(CatwalkRailingLine const& line, float roll) const;
    void add_posts(CatwalkRailingLine const& line) const;
    void add_floor(CatwalkRailingFrames const& frames, bool transparent) const;
    static void pull_towards(engine::Vector3<float>& point, engine::Vector3<float> const& target, float distance);
};
}
