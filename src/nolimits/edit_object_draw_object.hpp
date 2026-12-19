#pragma once

#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/edit_object_draw_state.hpp"
#include "nolimits/edit_object_draw_view.hpp"
#include "nolimits/edit_object_mesh_entry.hpp"
#include "nolimits/edit_object_pick_block.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Entity;
struct FrustumQuery;
struct StandardMesh;
}

namespace nolimits {
struct EditObjectDrawView;
struct EditObjectLitVertex;
struct EditObject;
struct PickDrawStateCache;

struct EditObjectSegment {
    std::uint32_t render_layers = 0;
    std::uint32_t variant_mask = 0;
    std::int32_t draw_state_index = 0;
    engine::Vector3<float> from;
    engine::Vector3<float> to;
    EditObjectPickBlock pick;
};

struct EditObjectTriangle {
    std::uint32_t render_layers = 0;
    std::uint32_t variant_mask = 0;
    std::int32_t draw_state_index = 0;
    engine::Vector3<float> first_corner;
    engine::Vector3<float> second_corner;
    engine::Vector3<float> third_corner;
    std::array<std::uint32_t, 3> vertex_colors = {};
    EditObjectPickBlock pick;
};

enum class EditObjectRegistryType {
    octree,
    unordered,
    ordered,
};

struct EditObjectDrawObject : engine::GameObject {
    EditObjectDrawObject(EditObject* new_owner, EditObjectRegistryType new_registry_type, engine::Entity* new_pick_object);
    ~EditObjectDrawObject() override;
    bool handle_message(void* raw_message) override;
    bool draw_debug_bounds(engine::ViewState const* view, std::int32_t plane_mask, engine::DebugDrawFlag const* mode, engine::DynamicDraw* draw) override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;
    bool query_frustum(engine::FrustumQuery* query) override;

    EditObjectDrawView draw_view;
    EditObjectDrawObject* next_pending_draw = nullptr;
    std::vector<EditObjectSegment> segments;
    std::vector<EditObjectTriangle> triangles;
    std::vector<EditObjectMeshEntry> mesh_entries;
    EditObject* owner = nullptr;
    engine::Entity* pick_object = nullptr;
    engine::Matrix4x3rm<float> frame;
    engine::OrientedBoundingBox local_bounds;
    EditObjectRegistryType registry_type = EditObjectRegistryType::octree;
    bool blend_marker = false;
    bool registered = false;
    bool frame_is_identity = false;
    bool bounds_computed = false;

    void reset();
    void apply_frame();
    bool recompute_local_bounds();
    void compute_view_bounds(EditObjectDrawView* view, engine::OrientedBoundingBox* bounds);
    void collect_pick_indices(engine::Frustum const* frustum, std::uint32_t render_layers, std::vector<std::int64_t>* indices);

    void add_segment(EditObjectPickBlock const* pick, engine::Vector3<float> const* from, engine::Vector3<float> const* to, std::uint32_t render_layers,
                     std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend);
    void add_triangle(EditObjectPickBlock const* pick, engine::Vector3<float> const* first, std::uint32_t first_color, engine::Vector3<float> const* second,
                      std::uint32_t second_color, engine::Vector3<float> const* third, std::uint32_t third_color, std::uint32_t render_layers,
                      std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend);
    void add_quad_triangles(EditObjectPickBlock const* pick, engine::Vector3<float> const* first, engine::Vector3<float> const* second,
                            engine::Vector3<float> const* third, engine::Vector3<float> const* fourth, std::uint32_t color, std::uint32_t render_layers,
                            std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend);
    void add_polyline_segments(EditObjectPickBlock const* pick, std::int32_t count, engine::Vector3<float> const* points, std::uint32_t render_layers,
                               std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend);
    void draw_segments(engine::DynamicDraw* draw, EditObjectDrawView* view);
    void draw_triangles(engine::DynamicDraw* draw, EditObjectDrawView* view);
    void draw_meshes(engine::DynamicDraw* draw, EditObjectDrawView* view);
    void draw(EditObjectDrawView* view, engine::DynamicDraw* draw);
    void fill_uniform_vertices(EditObjectDrawState const* state, float scale, engine::Vector3<float> const& light, EditObjectMeshEntry const* entry,
                               engine::StandardMesh const* mesh, std::int32_t vertex_count, EditObjectLitVertex* buffer);
    void fill_general_vertices(EditObjectDrawState const* state, float scale, engine::Vector3<float> const& light, EditObjectMeshEntry const* entry,
                               engine::StandardMesh const* mesh, std::int32_t vertex_count, EditObjectLitVertex* buffer);
    bool entry_is_visible(EditObjectDrawView const* view, EditObjectMeshEntry const* entry) const;
    bool pick_mesh_entry(engine::FrustumQuery* query, EditObjectDrawView* view, PickDrawStateCache& cache, float& nearest,
                         EditObjectMeshEntry const* entry) const;
    bool pick_segment(engine::FrustumQuery* query, EditObjectDrawView* view, PickDrawStateCache& cache, float& nearest, EditObjectSegment const* segment) const;
    bool pick_triangle(engine::FrustumQuery* query, EditObjectDrawView* view, PickDrawStateCache& cache, float& nearest, EditObjectTriangle const* entry) const;
};

void const* edit_object_visible_indices_identifier();

void const* edit_object_pick_object_identifier();

}
