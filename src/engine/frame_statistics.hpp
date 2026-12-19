#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace engine {
struct FrameStatistics {
    std::uint64_t temp_memory = 0;
    std::uint64_t copied_index_count = 0;
    std::uint64_t triangle_count = 0;
    std::uint64_t transparent_polygon_count = 0;
    std::array<std::uint64_t, 2> occluder_polygon_totals = {};
    std::int32_t octree_node_count = 0;
    std::uint32_t draw_call_count = 0;
    std::uint32_t array_buffer_bind_count = 0;
    std::uint32_t element_buffer_bind_count = 0;
    std::uint32_t vertex_array_bind_count = 0;
    std::uint32_t render_state_reset_count = 0;
    std::uint32_t progressive_mesh_level_change_total = 0;
    std::uint32_t progressive_mesh_level_selection_count = 0;
    std::uint32_t global_state_flush_count = 0;
    std::uint32_t local_state_flush_count = 0;
    std::uint32_t texture_bind_count = 0;
    std::uint32_t program_switch_count = 0;
    std::uint32_t framebuffer_bind_count = 0;
    std::uint32_t dynamic_buffer_discard_count = 0;
    std::uint32_t dynamic_buffer_no_orphan_count = 0;
    std::uint32_t garbage_collection_milliseconds = 0;
    std::uint64_t sound_update_microseconds = 0;
    std::int64_t texture_and_render_buffer_memory = 0;
    std::int64_t vertex_buffer_memory = 0;
    std::int64_t index_buffer_memory = 0;
    std::uint64_t sound_layer_value = 0;
};

std::uint32_t& progressive_mesh_level_change_total();
inline std::uint32_t progressive_mesh_level_selection_count = 0;
inline std::uint32_t draw_call_count = 0;
inline std::uint32_t vertex_array_bind_count = 0;
inline std::uint64_t drawn_index_count = 0;
inline std::uint32_t program_switch_count = 0;
inline std::uint32_t texture_bind_count = 0;
inline std::uint32_t framebuffer_bind_count = 0;
inline std::uint32_t array_buffer_bind_count = 0;
inline std::uint32_t element_buffer_bind_count = 0;
inline std::uint32_t render_state_reset_count = 0;
inline std::int64_t index_buffer_memory = 0;
inline std::int64_t vertex_buffer_memory = 0;

std::int32_t debug_variable();
void collect_frame_statistics(FrameStatistics* statistics);
}
