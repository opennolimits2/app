#include "nolimits/section_device_meshes.hpp"

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/matrix.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_shared_resource.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/track_segment_build.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

engine::SharedResourceClass& final_render_car_model_resource_class() {
    static engine::SharedResourceClass resource_class;
    return resource_class;
}

namespace {

constexpr std::array<std::uint32_t, 4> FLIP_WHEEL_ROTATION_VALUES = {1, 0, 0, 0};

struct PayloadScope {
    engine::SharedResourceKey payload;
};

}

engine::IntrusivePointer<engine::Entity> CoasterIntern::build_device_part_entity(engine::JobState* job_state, PathTable* table, Park* park, engine::FilePath* path,
                                                                           engine::Matrix4x3rm<float>* frame, CoasterStyleSettings* settings,
                                                                           bool in_tunnel, float scale, std::int32_t cache_variant,
                                                                           ModuleEntry* options,
                                                                           std::vector<engine::IntrusivePointer<engine::GameObject>>* objects) {
    engine::IntrusivePointer<engine::Entity> result;
    std::shared_ptr<FinalRenderSharedResource> resource;
    engine::ScopedSharedResourceKey scoped_key;
    PayloadScope payload_scope;
    std::string extension;
    payload_scope.payload.append(sizeof(cache_variant), &cache_variant, false);
    CoasterStyleSettings settings_copy = *settings;
    options->apply_color(&settings_copy);
    settings_copy.serialize(payload_scope.payload, false);
    options->serialize(payload_scope.payload);
    auto const payload_size = payload_scope.payload.bytes.size();
    if (engine::build_resource_key(*job_state, scoped_key.key, final_render_car_model_resource_class().name.data(), payload_size,
                                 payload_scope.payload.bytes.data(), *path)) {
        resource = engine::get_shared_resource_as<FinalRenderSharedResource>(scoped_key.key);
        if (resource.get() == nullptr) {
            engine::JobUsedInScope const used_in_scope(*job_state, *path);
            path->get_extension(extension);
            engine::to_lower(extension);
            if (extension == NLPM_EXTENSION) {
                load_nlpm_device_part(job_state, table, path, &scoped_key.key, &settings_copy, options, resource);
            } else if (extension == NLPMX_EXTENSION) {
                load_nlpmx_device_part(job_state, table, path, &scoped_key.key, &settings_copy, options, resource);
            } else {
                load_model_device_part(job_state, table, path, frame, &scoped_key.key, &settings_copy, options, resource);
            }
        }
        if (resource.get() != nullptr && resource->object != nullptr) {
            auto* const object = resource->object.get();
            auto* const moving_candidate = dynamic_cast<engine::RenderMovingObject*>(object);
            if (moving_candidate != nullptr) {
                auto cloned = moving_candidate->clone();
                result = engine::IntrusivePointer<engine::Entity>(static_cast<engine::Entity*>(cloned.release_ownership()));
            } else {
                auto* const prog_mesh_candidate = dynamic_cast<engine::ProgMeshObject*>(object);
                if (prog_mesh_candidate != nullptr) {
                    auto created = prog_mesh_candidate->create_node_object();
                    result = engine::IntrusivePointer<engine::Entity>(static_cast<engine::Entity*>(created.release_ownership()));
                }
            }
        }
        auto* const entity = static_cast<engine::GameObject*>(result.get());
        if (entity != nullptr) {
            if (resource.get() != nullptr && resource->collision != nullptr && !resource->collision->is_empty()) {
                GameObjectRegistrationTarget target = {.track_host = nullptr, .render_entities = nullptr, .children = objects, .parent = nullptr};
                std::uint32_t const render_layers = 0x10000;
                BoltPlacementOptions const bolt_options;
                engine::Vector3<float> const unit_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
                auto const distance_scale = in_tunnel ? scale : 1.0f;
                target.place_bolt_instances(&resource->collision->nodes, job_state, table, &render_layers, frame, &bolt_options, &unit_scale, distance_scale,
                                            1.0f);
            }
            if (options->wheel_flip) {
                entity->set_slot_integers(engine::slot_of_name("nolimits_flipwheelrotation"), FLIP_WHEEL_ROTATION_VALUES);
            }
            if (options->wheel_scale != 1.0f) {
                entity->set_slot_floats(engine::slot_of_name("nolimits_scalewheelrotation"), {options->wheel_scale, 0, 0, 0});
            }
            entity->set_render_layers(0x10000);
            static_cast<engine::MovingObject*>(entity)->set_local_frame(frame);
            entity->update_hierarchy(true, false, 0);
        }
        resource.reset();
    }
    if (park != nullptr && result.get() != nullptr && in_tunnel) {
        engine::set_sky_light_factor_recursively(static_cast<engine::GameObject*>(result.get()), scale);
    }
    return result;
}

}
