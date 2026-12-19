#include "nolimits/game_object_registration_target.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/model.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_tools.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void GameObjectRegistrationTarget::place_bolt_instances(std::vector<BoltInstance> const* instances, engine::JobState* job_state, PathTable* table,
                                                        std::uint32_t const* render_layers, engine::Matrix4x3rm<float> const* frame,
                                                        BoltPlacementOptions const* options, engine::Vector3<float> const* scale, float distance_scale,
                                                        float size_scale) {
    if (track_host == nullptr && render_entities == nullptr && children == nullptr && parent == nullptr) {
        return;
    }
    for (auto const& bolt : *instances) {
        auto const effective_nut = bolt.nut != options->inverts_nut;
        auto const second = options->second_variant;
        std::int32_t const type = effective_nut ? (second ? 4 : 3) : (second ? 2 : 1);
        engine::Vector3<double> const direction = {.x = -static_cast<double>(bolt.direction.x), .y = -static_cast<double>(bolt.direction.y),
                                                 .z = -static_cast<double>(bolt.direction.z)};
        engine::Matrix4x3rm<double> double_frame;
        horizontal_frame_from_direction(direction, double_frame, 0.0);
        auto const offset_x = bolt.position.x * scale->x;
        auto const offset_y = bolt.position.y * scale->y;
        auto const offset_z = bolt.position.z * scale->z;
        double_frame.rows[0][3] = double_frame.rows[0][3] + static_cast<double>(offset_x);
        double_frame.rows[1][3] = double_frame.rows[1][3] + static_cast<double>(offset_y);
        double_frame.rows[2][3] = double_frame.rows[2][3] + static_cast<double>(offset_z);
        double_frame.rotate_locally_around_z(engine::random_fraction() * engine::radians(360.0));
        double_frame.rotate_locally_around_x(engine::radians(90.0));
        auto const source_size = !options->uses_size_override ? bolt.size : options->size_override;
        double first = 0;
        double unused_jitter = 0;
        lookup_deviation_pair(&first, &unused_jitter, static_cast<double>(source_size * size_scale));
        auto const factor = first + first;
        for (auto& row : double_frame.rows) {
            row[0] = row[0] * factor;
            row[1] = row[1] * factor;
            row[2] = row[2] * factor;
        }
        engine::Matrix4x3rm<float> float_frame;
        engine::convert<float, double>(double_frame, float_frame);
        auto const combined = *frame * float_frame;
        spawn_bolt_or_nut(job_state, table, &combined, type, render_layers, distance_scale);
    }
}

bool GameObjectRegistrationTarget::receives_objects() const {
    return track_host != nullptr || render_entities != nullptr || parent != nullptr || children != nullptr;
}

namespace {
constexpr std::int32_t long_bolt_type = 0xc;
}

void GameObjectRegistrationTarget::register_spawned_object(engine::GameObject* object) {
    if (object == nullptr) {
        return;
    }
    if (render_entities != nullptr) {
        append_to_render_entities(*render_entities, object);
        return;
    }
    if (track_host != nullptr) {
        track_host->host_object(object);
        return;
    }
    if (parent != nullptr) {
        parent->add_child(object);
        return;
    }
    if (children == nullptr) {
        return;
    }
    children->push_back(engine::IntrusivePointer<engine::GameObject>::retained(object));
}

void GameObjectRegistrationTarget::spawn_bolt_or_nut(engine::JobState* context, PathTable* style, engine::Matrix4x3rm<float> const* matrix,
                                                     std::int32_t type, std::uint32_t const* render_layers, float sky_light_factor) {
    if (track_host == nullptr && render_entities == nullptr && children == nullptr && parent == nullptr) {
        return;
    }
    auto const random = engine::random_fraction();
    std::uint32_t const layers = *render_layers;
    engine::IntrusivePointer<FinalRenderBoltOrNut> const object{new FinalRenderBoltOrNut(type, &layers, sky_light_factor)};
    auto const is_long = type == long_bolt_type;
    auto const span = is_long ? 6.0f : 5.5f;
    auto const base = is_long ? 42.0f : 30.0f;
    auto const visible_distance = static_cast<float>(random * static_cast<double>(span) + static_cast<double>(base));
    object->acquire_instanced_data(visible_distance, context, style, nullptr);
    object->set_local_frame(matrix);
    object->update_hierarchy(true, false, 0);
    register_spawned_object(object.get());
}

void GameObjectRegistrationTarget::place_bolt_or_nut(engine::JobState* context, PathTable* style, engine::Matrix4x3rm<float> const* matrix,
                                                     engine::Vector3<float> const* position, std::int32_t type, std::uint32_t const* render_layers,
                                                     float spread, float sky_light_factor) {
    if (static_cast<std::uint32_t>(type - 1) <= 3) {
        auto const* const scale_source = matrix->is_identity() ? nullptr : matrix;
        auto const rotation = random_bolt_matrix(scale_source, position, spread);
        auto const combined = *matrix * rotation;
        std::uint32_t const layers = *render_layers;
        spawn_bolt_or_nut(context, style, &combined, type, &layers, sky_light_factor);
        return;
    }
    std::uint32_t const layers = *render_layers;
    spawn_bolt_or_nut(context, style, matrix, type, &layers, sky_light_factor);
}
}
