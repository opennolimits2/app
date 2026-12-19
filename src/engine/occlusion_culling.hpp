#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/flags.hpp"
#include "engine/event.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sizei.hpp"
#include "engine/spin_lock.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "engine/visible_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <memory>
#include <span>
#include <vector>

namespace engine {

enum class ThreadPriority : std::uint8_t;
struct GameObject;
struct MeshBase;
struct Model;
struct Octree;
struct Thread;

enum class ViewProgress : std::uint8_t {
    pending = 0,
    ready = 1,
    submitted = 2,
};

enum class FrustumOutcode : std::uint32_t {
    left_plane = 0x1,
    right_plane = 0x2,
    bottom_plane = 0x4,
    near_plane = 0x8,
    top_plane = 0x10,
    far_plane = 0x20,
    clip_plane = 0x40,
};

}

template <>
inline constexpr bool is_flag_enum<engine::FrustumOutcode> = true;

namespace engine {

struct OcclusionVertex {
    Vector4<float> position;
    float depth = 0;
    FrustumOutcode outcode = FrustumOutcode{};
    std::array<std::int32_t, 2> pixel = {};
};

struct OcclusionMatrices {
    Matrix4x4<float> view_projection;
    Matrix4x4<float> object_projection;
    Matrix4x4<float> coverage_inverse_view;
    Matrix4x4<float> coverage_near_inverse_view;
    std::array<Vector4<float>, 7> clip_planes;
};

struct OcclusionVertices {
    std::array<OcclusionVertex, 8> box_corners;
    std::array<OcclusionVertex, 14> clip_vertices;
};

struct OcclusionSpan {
    std::uint32_t frame = 0;
    std::int16_t first_column = 0;
    std::int16_t last_column = 0;
    float first_depth = 0;
    float last_depth = 0;
    float farthest_depth = 0;
};

struct OcclusionSpanTest {
    float const* depth = nullptr;
    float const* reciprocals = nullptr;
    OcclusionSpan const* spans = nullptr;
    std::uint32_t frame = 0;
    std::int32_t width = 0;
    std::int32_t first_row = 0;
    std::int32_t last_row = 0;
};

struct OcclusionCoverageSample {
    std::uint32_t index = 0;
    float depth = 0;
};

struct OcclusionFillTeam {
    std::vector<OcclusionCoverageSample> samples;
    std::int32_t first_row = 0;
    std::int32_t end_row = 0;
};

struct OccluderQuad {
    std::array<std::int32_t, 4> indices;
    bool double_sided;
};

struct OccluderTriangle {
    std::array<std::int32_t, 3> indices;
    bool double_sided;
};

struct OccluderMesh {
    std::uint32_t view_mask = 0xffffffffu;
    std::size_t vertex_count = 0;
    Vector4<float> const* positions = nullptr;
    std::vector<OccluderTriangle> triangles;
    std::vector<OccluderQuad> quads;
    void const* source_identifier = nullptr;

    OccluderMesh() = default;
    OccluderMesh(OccluderMesh const&) = delete;
    OccluderMesh& operator=(OccluderMesh const&) = delete;
    ~OccluderMesh();
    bool build(MeshBase* mesh, Matrix4x3rm<float> const* transform, void const* identifier);
};

struct OcclusionRowRange {
    std::int32_t first = 0;
    std::int32_t end = 0;
};

struct SoftwareOcclusionBuffer {
    float* depth = nullptr;
    float* reprojected_depth = nullptr;
    float* reciprocals = nullptr;
    Sizei size;
    std::size_t depth_byte_count = 0;
    std::size_t depth_byte_capacity = 0;
    std::size_t reciprocal_count = 0;
    Vector2<float> half_size;
    std::uint16_t fill_thread_count = 0;
    std::uint16_t hole_fill_thread_count = 0;
    bool has_depth = false;
    bool needs_clear = false;
    bool dispatches_with_priority = false;
    std::array<OcclusionFillTeam, 15> fill_teams;
    std::vector<std::uint8_t> claimed_rows;
    SpinLock claim_lock;

    SoftwareOcclusionBuffer();
    SoftwareOcclusionBuffer(SoftwareOcclusionBuffer const&) = delete;
    SoftwareOcclusionBuffer& operator=(SoftwareOcclusionBuffer const&) = delete;
    ~SoftwareOcclusionBuffer();
    void resize(Sizei const* requested_size);
    OcclusionRowRange claim_candidate_rows(std::int32_t first_row, std::int32_t end_row, std::int32_t source_height) const;
    void claim_rows(std::int32_t first_row, std::int32_t end_row, std::int32_t source_height, OcclusionFillTeam* team);
    void fill_from_coverage_buffer(float const* coverage, Sizei const& coverage_size, Sizei const& target_size, ViewState const& view,
                                   Matrix4x4<float> const& view_projection, Matrix4x4<float> const& inverse_projection,
                                   Matrix4x4<float> const& near_inverse_projection, float near_depth);
};

struct CoverageReprojection {
    std::int32_t source_width = 0;
    float const* coverage = nullptr;
    std::array<Vector4<float>, 3> const* unprojection = nullptr;
    std::array<Matrix4x4<float>, 2> const* reprojections = nullptr;
    std::int32_t source_height = 0;
    float near_depth = 0;
    SoftwareOcclusionBuffer* buffer = nullptr;

    void run(std::int32_t first_row, std::int32_t end_row) const;
};

struct CoverageHoleFill {
    std::int32_t width = 0;
    float hole = 0;
    float const* source = nullptr;
    float* destination = nullptr;

    void run(std::int32_t first_row, std::int32_t end_row) const;
};

using ClipOutputs = std::array<std::array<OcclusionVertex*, 16>, 7>;

struct SoftwareOcclusionState {
    SoftwareOcclusionBuffer buffer;
    Sizei size;
    float pixel_angular_size = 0;
    alignas(16) OcclusionMatrices matrices;
    Vector3<float> camera_position;
    bool culled_orientation = false;
    bool culls_faces = false;
    bool clip_plane_enabled = false;
    std::uint8_t view_index = 0;
    alignas(16) OcclusionVertices work_vertices;
    OcclusionVertex* clip_vertex_end = nullptr;
    OcclusionVertex* transformed_vertices = nullptr;
    std::size_t transformed_vertex_capacity = 0;
    std::int16_t span_first_row = 0;
    std::int16_t span_last_row = 0;
    std::uint32_t span_frame = 0;
    OcclusionSpan* spans = nullptr;
    std::array<VisibleObjectList, 4> object_lists;
    std::unique_ptr<Thread> thread;
    Event wake_event;
    std::array<LightweightSemaphore, 3> view_ready_semaphores;
    std::array<ViewState, 3> views;
    std::uint32_t view_mask = 0;
    std::int32_t visibility_slot = 0;
    std::uint32_t frame_number = 0;
    float const* coverage = nullptr;
    Sizei coverage_size;
    Sizei coverage_target_size;
    float coverage_near_depth = 0;
    bool renders_secondary_view = false;
    bool renders_reflection_view = false;
    bool renders_occluders = false;
    float buffer_scale = 0;
    std::size_t span_capacity = 0;
    std::uint64_t submitted_polygon_count = 0;
    std::uint64_t drawn_polygon_count = 0;
    std::array<ViewProgress, 4> view_progress = {};

    SoftwareOcclusionState();
    SoftwareOcclusionState(SoftwareOcclusionState const&) = delete;
    SoftwareOcclusionState& operator=(SoftwareOcclusionState const&) = delete;
    ~SoftwareOcclusionState();
    void resize(Sizei const* requested_size);
    void run();
    void collect_view_objects(Octree const* scene, Octree const* secondary_with_objects, ViewState const& view);
    void clear_depth();
    void render_visible(ViewState const* view) const;

    bool test_point(OcclusionVertex* vertex) const;
    void reset_spans();
    void update_span(std::int32_t row, std::int32_t column, float depth);
    void scan_test_edge(OcclusionVertex const* first, OcclusionVertex const* second);
    bool test_scanned_polygon(std::int32_t count, OcclusionVertex* const* vertices);
    std::int32_t clip_polygon(std::int32_t count, OcclusionVertex* const* vertices, FrustumOutcode outcodes,
                              ClipOutputs& outputs, OcclusionVertex* const*& clipped);
    bool test_polygon(OcclusionVertex* const* quad);
    bool test_box_corners(OcclusionVertex* corners, std::array<FrustumOutcode, 8>& outcodes);
    bool test_box(AxisAlignedBoundingBox const* box);
    bool test_oriented_box(OrientedBoundingBox const* box);
    void scan_draw_edge(OcclusionVertex const* first, OcclusionVertex const* second);
    bool draw_scanned_polygon(std::int32_t count, OcclusionVertex* const* vertices);
    template <std::int32_t corner_count>
    bool draw_polygon(OcclusionVertex* const* vertices);
    void set_transforms(Matrix4x4<float> const* projection, Matrix4x3rm<float> const* view, Matrix4x3rm<float> const* camera,
                        bool zero_to_one_depth, Vector4<float> const* frustum_tangents);
    void render_occluder(OccluderMesh const* mesh, GameObject const* object);
    void grow_transformed_vertices(std::size_t count);
    void clear_object_lists();
    void add_object_to_render(GameObject const* object, std::int32_t level_of_detail);
    void submit(ViewState const* view, std::uint32_t mask, float const* coverage_depth, Sizei const* coverage_depth_size,
                Sizei const* target_size, Matrix4x3rm<float> const* inverse_view, Matrix4x3rm<float> const* near_inverse_view, float near_depth,
                bool reflection_requested, ViewState const* reflection_view, bool secondary_requested, ViewState const* secondary_view,
                bool occluders_requested);
};

struct OccluderInstance {
    OccluderMesh const* mesh = nullptr;
    IntrusivePointer<GameObject const> object;

    OccluderInstance() = default;
    OccluderInstance(OccluderMesh const* occluder_mesh, GameObject* occluder_object);
};

struct OccluderMeshList {
    std::forward_list<OccluderMesh> meshes;
    std::int32_t view_mask = -1;

    void clear();
    void register_object(GameObject* object);
    void unregister_object(GameObject* object);
    void set_view_mask(std::int32_t const& value);
    void build_from_model(Model const* model);
};

void swap_occluder_instances(OccluderInstance* first, OccluderInstance* second);
void register_occluder(OccluderInstance const* instance);
void unregister_occluder(OccluderInstance const* instance);

struct OccluderRegistryAccess {
    std::vector<OccluderInstance> const* occluders = nullptr;
    std::uint64_t submitted_polygon_count = 0;
    std::uint64_t drawn_polygon_count = 0;
};

struct OcclusionTestBox {
    std::uint32_t enabled = 0;
    AxisAlignedBoundingBox box;
};

struct ParallelThreads {
    std::uint32_t count = 0;
    ThreadPriority priority{};
};

using SpanTestFunction = bool (*)(OcclusionSpanTest const* test);
using DepthFillFunction = void (*)(std::size_t block_count, float* destination, float value);
using TransformPositionsFunction = void (*)(std::size_t count, Matrix4x4<float> const* matrix, Vector4<float> const* positions,
                                            OcclusionVertex* destination);

bool test_spans(OcclusionSpanTest const* test);
bool test_spans_generic(OcclusionSpanTest const* test);
void fill_depth(std::size_t block_count, float* destination, float value);
void fill_depth_generic(std::size_t block_count, float* destination, float value);
void transform_positions_generic(std::size_t count, Matrix4x4<float> const* matrix, Vector4<float> const* positions, OcclusionVertex* destination);
void transform_positions(std::size_t count, Matrix4x4<float> const* matrix, Vector4<float> const* positions, OcclusionVertex* destination);

inline SpanTestFunction span_test_implementation = &test_spans_generic;
inline DepthFillFunction depth_fill_implementation = &fill_depth_generic;
inline TransformPositionsFunction transform_positions_implementation = &transform_positions_generic;

SpanTestFunction span_test_function();
DepthFillFunction depth_fill_function();
TransformPositionsFunction transform_positions_function();
ThreadPriority default_parallel_priority();
void compute_viewport_unprojection(bool flipped, gui::Rect const* viewport, gui::Size const* size, Matrix4x4<float> const* projection,
                                   Vector4<float> const* tangents, float const* depth_scale, std::span<Vector4<float>, 3> unprojection);
[[noreturn]] void fail_too_many_clip_vertices(std::int32_t count);
OccluderRegistryAccess access_occluders();
void release_occluders(OccluderRegistryAccess* access);
void lock_occlusion_test_boxes();
std::vector<OcclusionTestBox> const& occlusion_test_boxes();
void unlock_occlusion_test_boxes();
std::vector<OccluderInstance>& registered_occluders();
std::vector<OcclusionTestBox>& registered_occlusion_test_boxes();
inline std::array<std::uint64_t, 2> occluder_polygon_totals{};
inline bool default_dispatches_with_priority = false;

}
