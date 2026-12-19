#pragma once

#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct CreationMeshBuilder;

struct BandMRingFrame {
    engine::Matrix4x3rm<float> matrix;
    std::uint32_t color = 0;
    std::int32_t variant = 0;
};

struct BandMRingList {
    std::vector<engine::Vector3<float>> positions;
    std::vector<engine::Vector3<float>> normals;
    std::vector<engine::Vector2<float>> texture_coordinates;
    std::vector<BandMRingFrame> frames;
    float half_width = 0;
    float texture_scale = 0;
    std::int32_t sky_light_alpha = 0xff;
    std::int32_t previous_variant = -1;
    std::int32_t ring_mode = 0;
    bool chamfered_profile = false;
    bool rounded_profile = false;
    bool mirrored = false;
    bool inverted = false;
    bool smooth_normals = false;
    bool alternate_texture_layout = false;
    bool linear_texture = false;
    bool start_cap = false;
    bool end_cap = false;

    engine::Vector2<float> texture_coordinate(engine::Vector2<float> const* coordinate, std::int32_t side, std::int32_t quadrant,
                                            bool at_end) const;
    void append_ring(engine::Matrix4x3rm<float> const* frame, float horizontal_offset, float vertical_center, float vertical_extent);
    void build_mesh(CreationMeshBuilder* builder, engine::RefObject* material, engine::RefObject* alternate_material);
    void append_frame_entry(engine::Matrix4x3rm<float> const& frame, float horizontal_offset, float vertical_center, std::uint64_t group_remainder);
    void add_start_cap(CreationMeshBuilder* builder, engine::RefObject* material, std::uint64_t ring_size, engine::Vector3<float>& second_current);
    void add_end_cap(CreationMeshBuilder* builder, engine::RefObject* material, std::uint64_t ring_size, std::uint64_t ring_count,
                     engine::Vector3<float>& second_current);

private:
    static float quadrant_shifted(float coordinate, std::int32_t quadrant);
    void apply_smooth_normal(CreationMeshBuilder* builder, std::uint64_t normal_index, engine::Matrix4x3rm<float> const& frame, bool flipped) const;
    void apply_texture(CreationMeshBuilder* builder, std::uint64_t texture_index, std::uint64_t column, BandMRingFrame const& frame, bool at_end,
                       float second_coordinate) const;
    void add_cap_texture(CreationMeshBuilder* builder, engine::Matrix4x3rm<float> const& inverse, engine::Vector3<float> const& point, float random_u,
                         float random_v, engine::Vector3<float>& transformed) const;

private:
    static std::uint64_t unsigned_remainder(std::uint64_t dividend, std::uint32_t divisor);
};

struct BandMRingListScope {
    BandMRingList list = {};
};

}
