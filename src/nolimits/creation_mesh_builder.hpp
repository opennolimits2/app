#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "nolimits/beam_option.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_vertex.hpp"
#include "nolimits/track_trace.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <vector>

namespace nolimits {
struct BoxTexture;
struct Track;
struct CreationMeshBuilder;

struct CreationMeshBuilder {
    engine::IntrusivePointer<CreationMesh> mesh;
    engine::IntrusivePointer<engine::RefObject> default_material;
    std::vector<engine::IntrusivePointer<CreationMesh>> meshes;
    std::vector<engine::Matrix4x3rm<float>> matrices;
    engine::Vector3<float> normal;
    engine::Vector2<float> texture_coordinate;
    engine::Vector2<float> second_texture_coordinate;
    engine::Vector3<float> tangent;
    engine::Vector3<float> binormal;
    std::uint32_t color = 0xff000000;
    std::array<std::array<float, 4>, 2> texture_projection = {};
    bool normalizes_vectors = false;
    bool has_tangent_space = false;
    bool projects_texture_coordinates = false;

    CreationMeshBuilder();
    CreationMeshBuilder(CreationMeshBuilder const&) = delete;
    CreationMeshBuilder& operator=(CreationMeshBuilder const&) = delete;
    void start_new_mesh();
    void start_continuation_mesh(std::int32_t carried_vertex_count);
    void merge_compatible_meshes();
    bool apply_track_sky_light(Track const* track, TrackTrace trace_index, double distance, float* sky_light_factor);
    void set_default_material(engine::RefObject* material);
    void orthonormalize_binormal();
    void update_tangent(bool flipped);
    void set_normal_from_triangle(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third);
    engine::Matrix4x3rm<float>* top_matrix();
    engine::Matrix4x3rm<float> const* top_matrix() const;
    engine::Matrix4x3rm<float> current_matrix() const;
    void push_matrix();
    void pop_matrix();
    void translate(float x, float y, float z);
    void multiply(engine::Matrix4x3rm<float> const& matrix);
    void rotate_around_x(float angle);
    void rotate_around_y(float angle);
    void rotate_around_z(float angle);
    void scale(float factor);
    void set_matrix(engine::Matrix4x3rm<float> const& matrix);
    std::int32_t vertex_count() const;
    std::int32_t add_vertex(engine::Vector3<float> const& position);
    std::int32_t add_vertex_from(engine::Vertex const& vertex);
    void add_face(std::int32_t first, std::int32_t second, std::int32_t third, engine::RefObject* material);
    void add_quad(std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth, engine::RefObject* material);
    void add_triangle(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third,
                      engine::RefObject* material);
    void add_quad_at(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third,
                     engine::Vector3<float> const& fourth, engine::RefObject* material);
    void add_quad_of_last_vertices(engine::RefObject* material);
    void add_flat_quad(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third,
                       engine::Vector3<float> const& fourth, engine::RefObject* material);
    void add_triangle_fan(std::int32_t first_vertex, std::int32_t vertex_count, bool flipped);
    void add_wedge(float depth, float height, float width, engine::RefObject* material);
    engine::Vector3<float> doubled_translation() const;
    void add_circle(float radius, engine::Matrix4x3rm<float> const& frame, std::int32_t segments, CircleSetup const& setup);
    void add_tube(engine::RefObject* material, std::int32_t segments, std::uint32_t const& options, engine::Vector3<float> const& from,
                  engine::Vector3<float> const& to, float radius, bool has_start_up, engine::Vector3<float> const& start_up, bool has_end_up,
                  engine::Vector3<float> const& end_up);
    void add_slab(engine::RefObject* material, engine::Vector3<float> const& first, engine::Vector3<float> const& second,
                  engine::Vector3<float> const& third, engine::Vector3<float> const& fourth, float thickness);
    void add_box_beam(engine::RefObject* material, BoxBeamOption const& options, engine::Vector3<float> const& from, engine::Vector3<float> const& to,
                      float width, float height, float roll, bool has_start_up, engine::Vector3<float> const& start_up, bool has_end_up,
                      engine::Vector3<float> const& end_up);
    void add_profile_beam(engine::RefObject* material, ProfileBeamOption const& options, engine::Vector3<float> const& from,
                          engine::Vector3<float> const& to, bool has_start_up, engine::Vector3<float> const& start_up, bool has_end_up,
                          engine::Vector3<float> const& end_up, float width, float height, float thickness, float roll);
    void add_box_vertex(engine::Matrix3x3<float> const& basis, BoxTexture const& texture, engine::Vector3<float> const& position);
    void emit_vertex(CreationVertex const& source);
    void apply_binormal(engine::Vector3<float> const& new_binormal, bool flipped);
    void append_model_with_matrix(CreationMeshTemplate const* model, engine::Matrix4x3rm<float> const& matrix);
    void add_textured_box(engine::RefObject* material, bool open_ends, float minimum_x, float maximum_x, float minimum_y, float maximum_y, float minimum_z,
                          float maximum_z);
    std::int32_t projected_vertex(engine::Matrix4x3rm<float> const& frame, engine::Vector3<float> const& face_normal, engine::Vector3<float> const& point,
                                  engine::Vector2<float> const& scale);
};
}
