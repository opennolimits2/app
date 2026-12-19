#pragma once

#include "engine/vector.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/profile_point.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct RefObject;
}

namespace nolimits {
struct CapSetup;
struct CreationMeshBuilder;
struct Track;
struct RailSweepOutput;

struct RailProfile {
    std::vector<ProfilePoint> points;
    std::vector<ProfileVertex> vertices;
    std::vector<ProfileTriangle> triangles;
    std::vector<ProfileEdge> edges;
    float closing_texture_coordinate = 1.0F;
    bool forward_winding = false;

    std::int32_t add_point(engine::Vector2<float> const& position, engine::Vector2<float> const& mapped_position, float texture_coordinate);
    void add_triangle(std::int32_t first, std::int32_t second, std::int32_t third);
    void add_quad(std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth);
    void set_point_normal(std::int32_t index, engine::Vector2<float> const& normal);
    void translate(engine::Vector2<float> const& offset);
    void mirror();
    void map_positions(engine::Vector2<float> const& from, engine::Vector2<float> const& to);
    void assign_texture_coordinates(float texture_length, std::int32_t repeat_count);
    void prepare_edges(bool mirrored, bool flipped);
    double closed_length() const;
    void build_rail_road_bed(double bed_width, double scale, double base_height);
    void build_rail_road_render_rail(double width, double scale, bool mirrors_profile);
    void sweep(CreationMeshBuilder* builder, engine::RefObject* material, std::int32_t first_count, std::int32_t second_count, Track const* track,
               bool local_space, bool starts_with_cap, bool ends_with_cap, bool randomizes_texture_rows, RailSweepOutput* output, double track_length,
               double length, double start_position, double end_position, double first_offset, double second_offset, double profile_length);
    void add_cap(CreationMeshBuilder* builder, engine::RefObject* material, Track const* track, bool local_space, RailSweepOutput* output, float centroid_x,
                 float centroid_y, CapSetup const& setup);
    void add_ring_faces(CreationMeshBuilder* builder, engine::RefObject* material, std::int32_t second_count, std::int32_t vertex_start) const;
};
}
