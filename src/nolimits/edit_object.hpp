#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/edit_object_draw_state.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/edit_object_pick_block.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct Shader;
struct Entity;
}

namespace nolimits {

enum class BeamEndPositions;
struct Paths;
struct SupportBeam;
struct SupportBeamFrames;
struct EditObjectSharedShader;

struct EditObject {
    std::vector<EditObjectDrawState> draw_states;
    std::vector<engine::IntrusivePointer<EditObjectDrawObject>> draw_objects;
    std::vector<engine::IntrusivePointer<EditObjectDrawObject>> recycled_draw_objects;
    std::int32_t draw_state_count = 0;
    engine::Matrix4x3rm<float> frame;
    EditObjectDrawObject* current_draw_object = nullptr;
    engine::Entity* pick_object = nullptr;
    EditObjectPickBlock pick;
    EditObjectDrawState draw_state;
    std::uint32_t render_layers = 0;
    std::int32_t draw_state_index = 0;
    std::uint32_t variant_mask = 0;
    bool ordered_registry_pending = false;
    bool new_draw_object_pending = false;
    std::shared_ptr<EditObjectSharedShader> shared_shader;

    EditObject();
    virtual ~EditObject();
    void release_draw_objects(bool recycle);
    void clear_blend_state();
    bool has_draw_content() const;
    void reset();
    void finish();
    void set_color(std::uint32_t new_color);
    void set_light(engine::Vector3<float> const* direction, std::uint32_t diffuse_color, std::uint32_t specular_color, std::uint32_t ambient_color);
    void bind_pick(engine::Entity* new_pick_object, std::int64_t index, bool picks_object, bool pick_disabled, bool marks_dirty);
    void add_line(engine::Vector3<float> const* from, engine::Vector3<float> const* to);
    void add_polyline(std::int32_t count, engine::Vector3<float> const* points);
    void add_triangle(engine::Vector3<float> const* first, engine::Vector3<float> const* second, engine::Vector3<float> const* third);
    void add_colored_triangle(engine::Vector3<float> const* first, std::uint32_t first_color, engine::Vector3<float> const* second,
                              std::uint32_t second_color, engine::Vector3<float> const* third, std::uint32_t third_color);
    void add_quad(engine::Vector3<float> const* first, engine::Vector3<float> const* second, engine::Vector3<float> const* third,
                  engine::Vector3<float> const* fourth);
    void set_scale_origin(engine::Vector3<float> const* origin, std::uint32_t pixel_size, bool view_mode);
    void add_bracket_lines(float fraction, engine::Vector3<float> const* from, engine::Vector3<float> const* to);
    void add_box_faces(engine::Matrix4x3rm<float> const* matrix, std::uint32_t color, bool positive_y_face, bool positive_x_face, bool negative_y_face,
                       bool negative_x_face, float size_x, float size_y, float size_z, float center_x, float center_y, float center_z);
    void add_mesh(float scale, EditObjectLevelOfDetailMesh* mesh, engine::Matrix4x3rm<float> const* matrix);
    void add_bounds_brackets(engine::OrientedBoundingBox const* bounds);
    EditObjectDrawObject* new_draw_object();
    void set_frame(engine::Matrix4x3rm<float> const& new_frame);
    std::int32_t draw_state_slot(bool forces_new);
    void clear_handle_pick();
    void clear_blend_marker(bool value);
    void store_distance(double distance);
    void bind_marker(void* object);
    void dispatch_beam_polyline(BeamEndPositions shape, std::array<engine::Vector3<float>, 4>& points);
    void draw_support_beam(SupportBeam const* beam, SupportBeamFrames* frames);
    void add_path_arrow(Paths const* paths);
};

struct EditObjectSharedShader {
    std::shared_ptr<engine::Shader> shader;
};

std::uint32_t lit_edit_color(std::uint32_t color, engine::Vector3<float> const* normal);
inline std::weak_ptr<EditObjectSharedShader> edit_object_shared_shader;
}
