#include "nolimits/prog_mesh_creation_handle.hpp"

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/prog_mesh_creation.hpp"
#include "engine/scene_model.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/creation_mesh_template.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/model_loading_steps.hpp"
#include "nolimits/model_node_merging.hpp"
#include "nolimits/model_post_processing.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/track_segment_build.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr auto KEPT_WHEEL_NAMES = std::array{"AWHEEL", "BWHEEL", "CWHEEL", "SPECIALBOLT", "SPECIALNUT"};
constexpr std::uint32_t blend_flag_mask = 0xfffffffb;

}

ProgMeshCreationHandle::ProgMeshCreationHandle(bool verbose_logging) : verbose(verbose_logging) {
    creation = std::make_unique<engine::ProgMeshCreation>(verbose_logging);
}

ProgMeshCreationHandle::~ProgMeshCreationHandle() {
    creation->reset();
    path().clear();
    if (object != nullptr) {
        object->remove_from_octree();
        object.reset();
    }
}

bool ProgMeshCreationHandle::advance() {
    return creation->collapse_next_edge();
}

bool ProgMeshCreationHandle::prepare_levels(engine::JobState* job_state, engine::FilePath const* path) {
    return creation->prepare_levels(job_state, path);
}

bool ProgMeshCreationHandle::write(engine::JobState* job_state, engine::File* file) const {
    return creation->write(job_state, file);
}

void ProgMeshCreationHandle::prepare_materials(engine::Model* model, MeshVariantOption variant) {
    auto const material_total = static_cast<std::int32_t>(model->material_count());
    for (std::int32_t index = 0; index < material_total; ++index) {
        auto* const material = model->material_at(index);
        auto const* const name = material->name.c_str();
        if (variant == MeshVariantOption::body || variant == MeshVariantOption::car) {
            if (engine::starts_with(name, "BLEND") || engine::starts_with(name, "TEX")) {
                material->flags &= blend_flag_mask;
            }
        }
        if (variant == MeshVariantOption::body) {
            material->clear_texture_references(engine::starts_with(name, "AUTOTIE") || engine::starts_with(name, "AUTOMAIN"));
            continue;
        }
        if (variant == MeshVariantOption::car) {
            material->clear_texture_references(engine::starts_with(name, "TEX") || engine::starts_with(name, "WHEEL") || engine::starts_with(name, "CHROME"));
        }
    }
}

bool ProgMeshCreationHandle::begin(engine::JobState* job_state, engine::FilePath const* path, MeshVariantOption variant, bool static_object,
                                   engine::Matrix4x3rm<float> const* transform) {
    engine::SceneLoadOptions options;
    options.second = true;
    options.first = !static_object;
    if (variant == MeshVariantOption::skinned) {
        options.skinned_model = true;
    } else {
        options.y_up = true;
        options.head_nodes_to_cameras = true;
        options.target_nodes_to_look_at = true;
        options.lightwave_scene_option = true;
    }
    engine::FilePath directory;
    TemplateCollision collision;
    path->get_directory(directory);
    auto model_reference = engine::load_scene_model(*job_state, *path, directory, &options);
    auto* const model = model_reference.get();
    if (model == nullptr) {
        return false;
    }
    remove_degenerate_meshes(model, path);
    auto keeps_wheel_names = false;
    if (variant == MeshVariantOption::body) {
        collision.build_collision_nodes(model, 0);
        if (static_object) {
            std::vector<engine::IntrusivePointer<engine::MeshBase>> selection;
            model->for_each_mesh([&selection](engine::MeshBase& mesh) {
                if (engine::starts_with(mesh.name.c_str(), "SPECIALBOLT") || engine::starts_with(mesh.name.c_str(), "SPECIALNUT")) {
                    return;
                }
                selection.push_back(engine::IntrusivePointer<engine::MeshBase>::retained(&mesh));
            });
            std::int32_t const optimize_flags = 0;
            model->optimize_meshes(selection, &optimize_flags, nullptr);
            model->merge_meshes(selection);
        }
        apply_box_texture_mapping(model, {});
        if (static_object) {
            assign_wheel_detail_ranges(model);
        }
        engine::FilePath optimized_path;
        optimized_path.text = path->text.c_str();
        optimize_model_meshes(model, &optimized_path);
        keeps_wheel_names = true;
    } else if (variant == MeshVariantOption::car) {
        if (verbose) {
            engine::log_notice("Converting object to car model, please wait...\n");
        }
        flatten_model_nodes(model);
        apply_box_texture_mapping(model, {});
        assign_wheel_detail_ranges(model);
        optimize_model_meshes(model, path);
        keeps_wheel_names = true;
    } else if (variant != MeshVariantOption::skinned && static_object) {
        model->merge_meshes();
    }
    prepare_materials(model, variant);
    creation->clear_kept_names();
    if (keeps_wheel_names) {
        for (auto const* const name : KEPT_WHEEL_NAMES) {
            creation->add_kept_name(name);
        }
    }
    engine::JobUsedInScope const used_in_scope(*job_state, *path);
    creation->create(job_state, model, transform);
    if (!collision.is_empty()) {
        if (object != nullptr) {
            object->remove_from_octree();
            object.reset();
        }
        engine::GameObjectFlag const construction_flags{};
        object.reset(new engine::MovingObject(&construction_flags, nullptr, nullptr));
        PathTable path_table;
        std::uint32_t const render_layers = 0x10000;
        BoltPlacementOptions const placement_options = {};
        GameObjectRegistrationTarget target = {.track_host = nullptr, .render_entities = nullptr, .children = nullptr, .parent = object.get()};
        engine::Vector3<float> const scale = {1, 1, 1};
        target.place_bolt_instances(&collision.nodes, job_state, &path_table, &render_layers, transform, &placement_options, &scale, 1.0f, 1.0f);
        object->add_to_octree();
    }
    return true;
}

}
