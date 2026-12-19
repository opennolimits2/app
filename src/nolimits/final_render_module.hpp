#pragma once

#include "nolimits/track_lod_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

enum class BeamType;
enum class SupportProfileShape;
struct SupportFooterColor;

inline constexpr std::size_t FINAL_RENDER_MODULE_LEVEL_COUNT = 4;

struct FinalRenderModule {
    std::int32_t index = -1;
    std::int32_t render_layers = 0;
    std::array<TrackLodMesh, FINAL_RENDER_MODULE_LEVEL_COUNT> levels;
    std::array<float, FINAL_RENDER_MODULE_LEVEL_COUNT> level_of_detail_distances;
    std::int8_t level_count = 0;
    bool tinted = false;

    FinalRenderModule();
    FinalRenderModule(FinalRenderModule const&) = delete;
    FinalRenderModule& operator=(FinalRenderModule const&) = delete;
    void reset();
    bool merge_if_equal(FinalRenderModule const* other);
    void build_support_profile_levels(engine::JobState* job_state, PathTable* table, std::int32_t cache_index, SupportProfileShape shape,
                                      SupportFooterColor const* color, engine::Vector3<float> const* start_axis, bool start_rounded, float start_angle,
                                      float end_angle, float width, float height, float thickness, float roll, float length, engine::Vector3<float> const* end_axis,
                                      bool end_rounded, engine::Vector3<float> const* start, engine::Vector3<float> const* end, bool start_cap, bool end_cap,
                                      bool lower_flag, bool absolute_roll, std::uint8_t group, std::uint32_t const* layers, engine::RefObject* pick_object);
    void build_support_tube_levels(engine::JobState* job_state, PathTable* table, std::int32_t cache_index, BeamType type, SupportFooterColor const* color,
                                   engine::Vector3<float> const* start, engine::Vector3<float> const* end, float diameter, float start_angle, float end_angle,
                                   bool start_cap, bool end_cap, bool lower_flag, engine::Vector3<float> const* start_axis, bool start_rounded,
                                   engine::Vector3<float> const* end_axis, bool end_rounded, std::uint8_t group, bool upper_flag, std::uint32_t const* layers);

private:
    static std::uint32_t even_step_count(std::uint32_t count);
    static std::uint32_t at_least_minimum_steps(std::uint32_t count);
};

}
