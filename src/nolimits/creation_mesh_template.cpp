#include "nolimits/creation_mesh_template.hpp"

#include "engine/file.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/scene_model.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/terrain.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

engine::SharedResourceClass& creation_mesh_model_resource_class() {
    static engine::SharedResourceClass resource_class;
    return resource_class;
}
namespace {
enum class ModelTemplateFlag {
    uses_builder_color = 1u << 0,
    merge = 1u << 1,
    rename_tie_materials = 1u << 2,
    rename_main_materials = 1u << 3,
    rename_metal_materials = 1u << 4,
    rename_support_materials = 1u << 5,
    remove_invisible_helpers = 1u << 6,
};
}
}

template <>
inline constexpr bool is_flag_enum<nolimits::ModelTemplateFlag> = true;

namespace nolimits {
namespace {
void reset_result(std::shared_ptr<CreationMeshTemplate>& result) {
    if (result != nullptr) {
        result.reset();
    }
}

bool build_from_model(CreationMeshTemplate* created, engine::Model* model, ModelTemplateFlag flags, engine::Vector3<float> const* scale,
                      engine::FilePath const* path, engine::SharedResourceKey const& key, std::shared_ptr<CreationMeshTemplate> const& result,
                      SceneObjectCache* cache) {
    auto const mesh = model->mesh_reference(0);
    std::vector<engine::StandardFace> triangles;
    auto const face_total = mesh->node_container()->face_count();
    triangles.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(face_total)));
    for (std::int32_t index = 0; index < face_total; ++index) {
        triangles.push_back(*mesh->node_container()->face(index));
    }
    auto polygons = build_template_polygons(&triangles);
    if (polygons == nullptr) {
        return false;
    }
    created->fill(polygons.get(), mesh.get(), &model->source_path, {.scale = *scale, .alternative_axis = has_flag(flags, ModelTemplateFlag::merge)});
    polygons.reset();
    created->uses_builder_color = has_flag(flags, ModelTemplateFlag::uses_builder_color);
    auto const level = terrain_triangle_cache_size();
    if (level >= 1) {
        engine::optimize_triangle_strips(static_cast<std::uint32_t>(level), created->faces, path->text.c_str());
        created->compact_vertices();
    }
    engine::register_shared_resource(key, result);
    cache->entries.emplace_back(result);
    return true;
}
}

std::shared_ptr<CreationMeshTemplate> SceneObjectCache::load_cached_model(engine::JobState* context, engine::FilePath* path, std::int32_t const* options,
                                                                            engine::Vector3<float> const* scale) {
    std::shared_ptr<CreationMeshTemplate> result;
    engine::ScopedSharedResourceKey key;
    std::string extension;
    engine::FilePath full_path;
    CachedModelParameters const parameters = {.options = *options, .scale = *scale};
    path->get_extension(extension);
    auto is_scenery_object = false;
    if (engine::is_blank(extension.c_str())) {
        full_path.assign(*path);
        full_path.append(".3ds");
        if (!engine::File::path_exists(full_path)) {
            full_path.assign(*path);
            full_path.append(".lws");
            if (!engine::File::path_exists(full_path)) {
                full_path.assign(*path);
                full_path.append(".lwo");
            }
        }
    } else {
        engine::to_lower(extension);
        is_scenery_object = extension == ".nl2sco";
        full_path.assign(*path);
    }
    auto& job = *context;
    if (!engine::build_resource_key(job, key.key, creation_mesh_model_resource_class().name.data(), sizeof(parameters), &parameters, full_path)) {
        reset_result(result);
        return result;
    }
    result = engine::get_shared_resource_as<CreationMeshTemplate>(key.key);
    if (result.get() != nullptr) {
        return result;
    }
    auto const flags = static_cast<ModelTemplateFlag>(*options);
    engine::IntrusivePointer<engine::Model> model;
    if (is_scenery_object) {
        std::uint8_t load_flags = 0;
        auto const archive = NLSceneObject::create(full_path, nullptr, 4, nullptr, &load_flags);
        if (archive->initialize(&job)) {
            auto* const loaded = archive->archive_model();
            if (loaded != nullptr) {
                model = engine::IntrusivePointer<engine::Model>::retained(loaded);
            }
        }
    } else {
        engine::FilePath directory;
        full_path.get_directory(directory);
        engine::SceneLoadOptions load_options;
        load_options.first = true;
        auto loaded = engine::load_scene_model(job, full_path, directory, &load_options);
        model.reset(loaded.release_ownership());
    }
    if (model.get() != nullptr && has_flag(flags, ModelTemplateFlag::remove_invisible_helpers)) {
        auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
        for (auto index = mesh_total - 1; index >= 0; --index) {
            if (engine::starts_with(model->mesh_at(index)->name.c_str(), "INVISIBLE_HELPER")) {
                model->remove_mesh(index);
            }
        }
    }
    if (model.get() == nullptr) {
        reset_result(result);
        return result;
    }
    std::int32_t optimize_flags = 0;
    model->optimize_meshes(&optimize_flags, nullptr);
    result = std::make_shared<CreationMeshTemplate>();
    auto* const created = result.get();
    created->build_collision(model.get());
    model->merge_meshes();
    if (!model->has_meshes()) {
        model.reset();
        reset_result(result);
        return result;
    }
    if (has_flag(flags, ModelTemplateFlag::rename_tie_materials | ModelTemplateFlag::rename_main_materials | ModelTemplateFlag::rename_metal_materials | ModelTemplateFlag::rename_support_materials)) {
        auto const material_total = static_cast<std::int32_t>(model->material_count());
        for (std::int32_t index = 0; index < material_total; ++index) {
            auto* const material = model->material_at(index);
            auto const* const material_name = material->name.c_str();
            auto const automatic = (has_flag(flags, ModelTemplateFlag::rename_tie_materials) && engine::starts_with(material_name, "AUTOTIE")) ||
                                   (has_flag(flags, ModelTemplateFlag::rename_main_materials) && engine::starts_with(material_name, "AUTOMAIN")) ||
                                   (has_flag(flags, ModelTemplateFlag::rename_metal_materials) && engine::starts_with(material_name, "AUTOMETAL")) ||
                                   (has_flag(flags, ModelTemplateFlag::rename_support_materials) && engine::starts_with(material_name, "AUTOSUPPORT"));
            if (automatic) {
                material->set_name_text("AUTONOPAINTMETAL");
            }
        }
    }
    if (!build_from_model(created, model.get(), flags, scale, path, key.key, result, this)) {
        model.reset();
        reset_result(result);
        return result;
    }
    return result;
}

}
