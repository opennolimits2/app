#include "nolimits/package_builder.hpp"

#include "engine/allege.hpp"
#include "engine/autodesk/autodesk_loader.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/collada_loader.hpp"
#include "engine/embedded_bitmap.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/gltf_asset.hpp"
#include "engine/gui/gui.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/lightwave/layer_object_lws3.hpp"
#include "engine/lightwave/lightwave_conversion.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/lightwave/node_lws3.hpp"
#include "engine/lightwave/object_lws3.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/string_constant.hpp"
#include "engine/nlvm/utf8_constant.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/object_file_data.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/shader_program.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/zipfile/zip_file.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_plant_slot.hpp"
#include "nolimits/car_setup.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_properties_dialog_data.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_cloud_layer.hpp"
#include "nolimits/file_material_request.hpp"
#include "nolimits/individual_car_entry.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/package_builder_path_pair.hpp"
#include "nolimits/packages.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_light_source.hpp"
#include "nolimits/script.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/script_parameter_value.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/script_value_storage.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/textured_material_request.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/train_slot.hpp"
#include "nolimits/virtual_machine_environment.hpp"
#include "nolimits/wait_cursor_scope.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

PackageBuilder::~PackageBuilder() = default;

namespace {
constexpr std::int32_t TERRAIN_TEXTURE_LAYER_LIMIT = 8;

constexpr std::size_t MAXIMUM_USER_TEXTURE_SLOTS = 0x10;

constexpr std::int32_t PREVIEW_MINIMUM_WIDTH = 0x201;

constexpr auto material_fill_flags = TextureFillFlag::color_map | TextureFillFlag::normal_map | TextureFillFlag::specular_map |
                                     TextureFillFlag::metallic_map | TextureFillFlag::smoothness_map;

struct VisitedPaths {
    std::vector<engine::FilePath> paths;
};
}

bool PackageBuilder::starts_with_slash(engine::FilePath const* path) {
    return path->text[0] == '/';
}

bool PackageBuilder::contains_path_case_insensitive(std::vector<engine::FilePath> const& paths, engine::FilePath const& path) {
    return std::any_of(paths.begin(), paths.end(), [&path](engine::FilePath const& known) { return known.compare_case_insensitive(path) == 0; });
}

void PackageBuilder::add_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    engine::FilePath relative;
    engine::FilePath resolved;
    engine::FilePath directory;
    if (path->text.empty()) {
        return;
    }
    if (!starts_with_slash(path) && path->protocol_separator() != -1) {
        if (!contains_path_case_insensitive(protocol_files, *path)) {
            protocol_files.emplace_back(*path);
        }
    }
    if (!starts_with_slash(path)) {
        return;
    }
    if (!engine::File::path_exists(*path)) {
        return;
    }
    if (!allow_absolute) {
        base->get_directory(directory);
        if (!directory.relative_path_to(*path, relative, false)) {
            std::string text;
            path->get_text(text);
            job->add_path_error_formatted(*base, "needs to be fixed,\nbecause it contains a reference to another file using an absolute path: %s\nOnly relative paths are allowed.", text.c_str());
            has_errors = true;
            return;
        }
    }
    if (!path->correct_case(resolved)) {
        resolved.assign(*path);
    }
    if (contains_path_case_insensitive(absolute_files, resolved)) {
        return;
    }
    absolute_files.emplace_back(resolved);
    if (resolved.make_relative(current_path, relative, false)) {
        return;
    }
    if (contains_path_case_insensitive(outside_files, resolved)) {
        return;
    }
    outside_files.emplace_back(resolved);
}

void PackageBuilder::add_file_with_references(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    if (path->text.empty() || (!starts_with_slash(path) && path->protocol_separator() != -1)) {
        add_file(job, base, path, allow_absolute);
        return;
    }
    std::string extension;
    path->get_extension(extension);
    engine::to_lower(extension);
    if (extension == ".nl2sco") {
        add_scene_object_file(job, base, path, allow_absolute);
        return;
    }
    engine::FilePath directory;
    path->get_directory(directory);
    add_model_file(job, base, path, &directory, allow_absolute);
}

void PackageBuilder::add_file_relative_to(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path,
                                          engine::FilePath const* directory, bool allow_absolute) {
    if (path->text.empty()) {
        return;
    }
    if (starts_with_slash(path) || path->protocol_separator() != -1) {
        add_file(job, base, path, allow_absolute);
        return;
    }
    engine::FilePath combined(*directory);
    combined.append_path(*path);
    add_file(job, base, &combined, allow_absolute);
}

void PackageBuilder::add_background_plant_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    add_file(job, base, path, allow_absolute);
    if (path->text.empty()) {
        return;
    }
    if (!starts_with_slash(path) && path->protocol_separator() != -1) {
        return;
    }
    BackgroundPlantSlot slot;
    if (slot.load(*job, *path)) {
        add_file(job, path, &slot.preview, false);
        add_file(job, path, &slot.texture, false);
    }
}

void PackageBuilder::load_preview_image(engine::JobState* job, engine::FilePath const* path) {
    preview_image.reset();
    if (path->text.empty()) {
        return;
    }
    auto image = engine::load_bitmap(*job, *path);
    if (image.get() == nullptr) {
        return;
    }
    auto const width = image->size.width;
    if (width < PREVIEW_MINIMUM_WIDTH) {
        return;
    }
    auto const height = static_cast<float>(image->size.height);
    auto const ratio = height / static_cast<float>(width);
    auto const scaled = ratio * 512.0f;
    auto const rounding = scaled < 0.0f ? -0.49999988f : 0.5f;
    auto const scaled_height = static_cast<std::int32_t>(scaled + rounding);
    engine::BitmapSize const size = {.width = 0x200, .height = scaled_height};
    if (scaled_height < 1) {
        return;
    }
    preview_image = engine::create_bitmap();
    preview_image->assign(*image.get());
    preview_image->resize(size, true, true);
}

void PackageBuilder::add_environment_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    add_file(job, base, path, allow_absolute);
    if (path->text.empty()) {
        return;
    }
    if (!starts_with_slash(path) && path->protocol_separator() != -1) {
        return;
    }
    Environment environment;
    if (!environment.load(*job, *path)) {
        return;
    }
    add_file(job, path, &environment.preview_path, false);
    add_file(job, path, &environment.skybox_up, false);
    add_file(job, path, &environment.skybox_down, false);
    add_file(job, path, &environment.skybox_north, false);
    add_file(job, path, &environment.skybox_south, false);
    add_file(job, path, &environment.skybox_west, false);
    add_file(job, path, &environment.skybox_east, false);
    add_file(job, path, &environment.cloud_layers[0].texture, false);
    add_file(job, path, &environment.cloud_layers[1].texture, false);
    add_script_collection_files(job, path, &environment.scripts, false);
    add_background_plant_files(job, path, &environment.background_plants[0].path, false);
    add_background_plant_files(job, path, &environment.background_plants[1].path, false);
    add_background_plant_files(job, path, &environment.background_plants[2].path, false);
    for (auto& object : environment.objects) {
        add_file_with_references(job, path, &object.path, false);
    }
    for (auto& layer : environment.background_layers) {
        add_file(job, path, &layer.texture, false);
    }
}

void PackageBuilder::add_script_collection_files(engine::JobState* job, engine::FilePath const* base, ScriptCollection const* scripts,
                                                 bool allow_absolute) {
    for (auto& script_file : scripts->script_files) {
        add_file(job, base, &script_file, allow_absolute);
        Script script;
        if (script.load_file(job, &script_file)) {
            add_script_dependencies(job, &script_file, &script, false);
        }
    }
    for (auto& script : scripts->scripts) {
        add_script_dependencies(job, base, &script, false);
    }
    for (auto& parameter : scripts->parameters) {
        if (parameter.type < ScriptParameterType::resource_any || parameter.type > ScriptParameterType::resource_video) {
            continue;
        }
        if (parameter.resource_path.text.empty()) {
            continue;
        }
        add_file(job, base, &parameter.resource_path, allow_absolute);
    }
}

void PackageBuilder::add_material_texture_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    FileMaterialRequest request;
    request.fill_texture_paths(*path, material_fill_flags);
    auto const add_existing = [&](engine::FilePath const* probe, engine::FilePath const* added) {
        if (probe->text.empty() || !engine::File::path_exists(*probe)) {
            return;
        }
        add_file(job, base, added, allow_absolute);
    };
    auto& textures = request.textured.textures;
    add_existing(&textures[0], &textures[0]);
    add_existing(&textures[1], &textures[1]);
    add_existing(&textures[2], &textures[2]);
    add_existing(&textures[7], &textures[7]);
    add_existing(&textures[6], &textures[6]);
    add_existing(&textures[5], &textures[5]);
    add_existing(&textures[4], &textures[4]);
    add_existing(&textures[3], &textures[3]);
    add_existing(&textures[8], &textures[3]);
    add_existing(&request.material_setup_file, &request.material_setup_file);
    add_existing(&request.bump_scale_file, &request.bump_scale_file);
}

void PackageBuilder::add_shader_program_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path,
                                              bool extended_options, std::vector<engine::FilePath>* visited, bool allow_absolute) {
    for (auto& known : *visited) {
        if (path->compare_case_insensitive(known) == 0) {
            return;
        }
    }
    visited->emplace_back(*path);
    add_file(job, base, path, allow_absolute);
    auto const program = load_nl2_material_shader_program(*job, *path, extended_options);
    if (program == nullptr) {
        return;
    }
    if (program->has_footstep_sounds()) {
        add_file(job, path, &program->footstep_sounds[0], false);
        add_file(job, path, &program->footstep_sounds[1], false);
        add_file(job, path, &program->footstep_sounds[2], false);
        add_file(job, path, &program->footstep_sounds[3], false);
    }
    if (program->tex_unit_count >= 1) {
        auto const unit_count = static_cast<std::uint8_t>(program->tex_unit_count);
        for (std::size_t unit_index = 0; unit_index != unit_count; ++unit_index) {
            for (auto& file : program->tex_units[unit_index].files) {
                add_file(job, path, &file, false);
            }
            for (auto& face : program->reflection_cube_map_faces) {
                add_file(job, path, &face, false);
            }
        }
    }
    if (!program->fallback.text.empty()) {
        add_shader_program_files(job, path, &program->fallback, extended_options, visited, false);
    }
}

void PackageBuilder::add_coaster_files(engine::JobState* job, engine::FilePath const* base, NLCoaster const* coaster, bool allow_absolute) {
    add_script_collection_files(job, base, &coaster->script_collection, allow_absolute);
    auto const& setup = coaster->train_setup();
    auto const train_count = setup.train_count;
    for (std::size_t train_index = 0; train_index != train_count; ++train_index) {
        auto const& train = setup.trains[train_index];
        for (auto& entry : train.train_setup.entries) {
            add_material_texture_files(job, base, &entry.path, allow_absolute);
        }
        auto const last_car = setup.cars_per_train;
        for (std::size_t car_index = coaster->style->train_shape.has_zero_car ^ 1; car_index <= last_car; ++car_index) {
            for (auto& entry : train.cars[car_index].entries) {
                add_material_texture_files(job, base, &entry.path, allow_absolute);
            }
        }
    }
}

void PackageBuilder::collect_files(engine::JobState* job, Park* park, engine::FilePath const* current_path, engine::FilePath const* park_file) {
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    this->park = park;
    this->current_path.assign(*current_path);
    this->park_file.assign(*park_file);
    absolute_files_depth = 0;
    has_errors = false;
    class_file_cache.reset(new engine::nlvm::ClassFileCache(true));
    auto const* const terrain = this->park->terrain.get();
    absolute_files.emplace_back(this->park_file);
    if (terrain != nullptr) {
        if (terrain->layer_count >= 1) {
            std::int32_t layer_index = 0;
            do {
                ASSERT(layer_index != TERRAIN_TEXTURE_LAYER_LIMIT);
                auto const& layer = terrain->texture_layers[layer_index];
                add_file(job, park_file, &layer.textures[0], true);
                add_file(job, park_file, &layer.textures[1], true);
                add_file(job, park_file, &layer.textures[2], true);
                add_file(job, park_file, &layer.textures[3], true);
                add_file_with_references(job, park_file, &layer.autoplant_object, true);
                add_file(job, park_file, &layer.listed_paths[0], true);
                add_file(job, park_file, &layer.listed_paths[1], true);
                add_file(job, park_file, &layer.listed_paths[2], true);
                add_file(job, park_file, &layer.listed_paths[3], true);
                ++layer_index;
            } while (layer_index < terrain->layer_count);
        }
        add_file(job, park_file, &terrain->water.diffuse_texture, true);
        add_file(job, park_file, &terrain->water.bump_texture, true);
    }
    add_file(job, park_file, &this->park->preview_image(), true);
    load_preview_image(job, &this->park->preview_image());
    add_environment_file(job, park_file, &this->park->environment_path(), true);
    std::vector<std::shared_ptr<NLSceneObject>> used_scene_objects;
    this->park->collect_used_scene_objects(&used_scene_objects, false);
    for (auto const& scene_object : used_scene_objects) {
        add_file_with_references(job, park_file, &scene_object->path, true);
    }
    used_scene_objects.clear();
    for (auto const& instance : this->park->scene_object_instances) {
        if (instance == nullptr) {
            continue;
        }
        auto* const object = instance->scene_object.get();
        auto* const scripts = instance->scripts.get();
        if (scripts != nullptr) {
            for (auto& [name, value] : scripts->script_parameters) {
                auto const* const parameter = object->data.scripts.find_parameter(&name);
                if (parameter != nullptr) {
                    ScriptValueStorage current(parameter);
                    if (script_parameter_values_differ(current.get(), &value)) {
                        if (parameter->type >= ScriptParameterType::resource_any && parameter->type <= ScriptParameterType::resource_video && !value.path_value.text.empty()) {
                            add_file(job, park_file, &value.path_value, true);
                        }
                    }
                }
            }
        }
        auto const slot_count = std::min<std::size_t>(object->data.user_texture_slots.size(), MAXIMUM_USER_TEXTURE_SLOTS);
        for (std::uint32_t slot = 0; slot != static_cast<std::uint32_t>(slot_count); ++slot) {
            auto const* const texture = instance->user_texture_path(slot);
            if (texture == nullptr || texture->text.empty()) {
                continue;
            }
            add_file(job, park_file, texture, true);
        }
    }
    auto const coaster_count = static_cast<std::uint32_t>(this->park->coasters.size());
    for (std::uint32_t coaster_index = 0; coaster_index != coaster_count; ++coaster_index) {
        auto coaster = this->park->retain_coaster(static_cast<std::int32_t>(coaster_index));
        add_coaster_files(job, park_file, coaster.get(), true);
    }
}

void PackageBuilder::add_scene_object_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    SceneObjectData data;
    add_file(job, base, path, allow_absolute);
    if (!data.load(*job, *path, developer_mode())) {
        return;
    }
    VisitedPaths visited;
    bool const lod_fading = (data.flags & scene_object_flags::LOD_FADING) != 0;
    add_file(job, path, &data.preview_path, false);
    add_model_file(job, path, &data.model_path, &data.content_path, false);
    for (auto& lod : data.lods) {
        add_model_file(job, path, &lod.path, &data.content_path, false);
    }
    for (auto& light_source : data.light_sources) {
        add_file(job, path, &light_source.cookie_texture_path, false);
    }
    for (auto& entry : data.files) {
        add_shader_program_files(job, path, &entry.second, lod_fading, &visited.paths, false);
    }
    add_script_collection_files(job, path, &data.scripts, false);
    for (auto& slot : data.user_texture_slots) {
        add_file(job, path, &slot.path, false);
    }
}

void PackageBuilder::add_model_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                                    bool allow_absolute) {
    std::string extension;
    path->get_extension(extension);
    engine::to_lower(extension);
    if (extension == ".3ds") {
        add_autodesk_model_files(job, base, path, allow_absolute);
        return;
    }
    if (extension == ".lwo") {
        add_lightwave_object_files(job, base, path, directory, allow_absolute);
        return;
    }
    if (extension == ".lws") {
        add_lightwave_scene_files(job, base, path, directory, allow_absolute);
        return;
    }
    if (extension == ".dae") {
        add_collada_files(job, base, path, directory, allow_absolute);
        return;
    }
    if (extension == ".obj") {
        add_wavefront_files(job, base, path, allow_absolute);
        return;
    }
    if (extension == ".glb") {
        add_file(job, base, path, allow_absolute);
        return;
    }
    if (engine::string_equals(extension, ".gltf")) {
        add_gltf_files(job, base, path, directory, allow_absolute);
    }
}

void PackageBuilder::add_autodesk_model_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    engine::FilePath texture_path;
    engine::FilePath directory;
    std::string texture_name;
    add_file(job, base, path, allow_absolute);
    auto file = job->open_file(*path, false);
    if (file == nullptr) {
        return;
    }
    auto const model = engine::autodesk::AutodeskLoader::load_model(job, *file.get(), false);
    if (!model) {
        return;
    }
    path->get_directory(directory);
    auto const count = static_cast<std::int32_t>(model->materials.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const material = model->materials[index].get();
        for (auto* const map : {material->texture_map.get(), material->reflection_map.get(), material->bump_map.get()}) {
            if (map == nullptr) {
                continue;
            }
            texture_name = map->file_name;
            texture_path.assign(directory);
            texture_path.append_component(texture_name.c_str());
            add_file(job, path, &texture_path, false);
        }
    }
}

void PackageBuilder::add_lightwave_object_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path,
                                                engine::FilePath const* directory, bool allow_absolute) {
    std::vector<engine::lightwave::IMAPSurfaceBlock_LWO2*> blocks;
    std::vector<std::uint32_t> images;
    add_file(job, base, path, allow_absolute);
    auto file = job->open_file(*path, false);
    if (file == nullptr) {
        return;
    }
    engine::lightwave::LoadOptions options{.verbose = 0};
    auto const object = options.load_object(job, *file.get());
    if (object) {
        auto const surface_count = static_cast<std::int32_t>(object->surfaces.size());
        for (std::int32_t surface_index = 0; surface_index < surface_count; ++surface_index) {
            auto* const surface = object->surfaces[surface_index].get();
            auto const color_count = static_cast<std::int32_t>(surface->color_blocks.size());
            for (std::int32_t index = 0; index < color_count; ++index) {
                blocks.push_back(surface->color_blocks[index].get());
            }
            auto const diffuse_count = static_cast<std::int32_t>(surface->diffuse_blocks.size());
            for (std::int32_t index = 0; index < diffuse_count; ++index) {
                blocks.push_back(surface->diffuse_blocks[index].get());
            }
            auto const bump_count = static_cast<std::int32_t>(surface->bump_blocks.size());
            for (std::int32_t index = 0; index < bump_count; ++index) {
                blocks.push_back(surface->bump_blocks[index].get());
            }
            auto const reflection_image = static_cast<std::uint32_t>(surface->reflection_image);
            if (reflection_image != 0) {
                images.push_back(reflection_image);
            }
        }
        for (auto* const block : blocks) {
            if (!block->is_image_map) {
                continue;
            }
            auto* const image_block = dynamic_cast<engine::lightwave::IMAPSurfaceBlock_LWO2*>(block);
            if (image_block == nullptr) {
                continue;
            }
            auto const image = static_cast<std::uint32_t>(image_block->image);
            if (image == 0) {
                continue;
            }
            images.push_back(image);
        }
    }
    for (auto const image : images) {
        auto* const clip = object->find_clip(static_cast<std::int32_t>(image));
        if (clip == nullptr || !clip->is_still) {
            continue;
        }
        auto* const still = dynamic_cast<engine::lightwave::StillClip_LWO2*>(clip);
        if (still == nullptr) {
            continue;
        }
        engine::FilePath clip_path;
        engine::lightwave::resolve_clip_path(*job, still->file_name, clip_path);
        add_file_relative_to(job, path, &clip_path, directory, false);
    }
}

void PackageBuilder::add_lightwave_scene_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path,
                                               engine::FilePath const* directory, bool allow_absolute) {
    engine::FilePath object_path;
    engine::FilePath combined;
    add_file(job, base, path, allow_absolute);
    auto file = job->open_file(*path, false);
    if (file == nullptr) {
        return;
    }
    engine::JobUsedInScope const used_in(*job, *path);
    engine::lightwave::LoadOptions options{.verbose = 0};
    auto const scene = options.load_scene(job, *file.get());
    if (!scene) {
        return;
    }
    auto const count = static_cast<std::int32_t>(scene->objects.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const node = scene->objects[index].get();
        if (node == nullptr) {
            continue;
        }
        auto* const layer_object = dynamic_cast<engine::lightwave::LayerObject_LWS3*>(node);
        if (layer_object == nullptr) {
            continue;
        }
        engine::lightwave::resolve_clip_path(*job, layer_object->name, object_path);
        if (object_path.text[0] != '/' && object_path.protocol_separator() == -1) {
            combined.assign(*directory);
            combined.append_path(object_path);
            object_path.assign(combined);
        }
        add_lightwave_object_files(job, path, &object_path, directory, false);
    }
}

void PackageBuilder::add_collada_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                                       bool allow_absolute) {
    add_file(job, base, path, allow_absolute);
    auto file = job->open_file(*path, false);
    if (file == nullptr) {
        return;
    }
    engine::ColladaLoader loader;
    engine::ColladaLoadOptions options = {.first = 1, .second = 1, .timed = 0};
    loader.model_loader.verbose = false;
    auto document = loader.parse(job, &options, file.get());
    if (!document) {
        return;
    }
    std::vector<engine::FilePath> images;
    document->collect_image_paths(&loader.model_loader, &images, true);
    document.reset();
    for (auto& image : images) {
        add_file_relative_to(job, path, &image, directory, false);
    }
}

void PackageBuilder::add_wavefront_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute) {
    engine::FilePath texture_path;
    engine::FilePath directory;
    add_file(job, base, path, allow_absolute);
    auto file = job->open_file(*path, false);
    if (file == nullptr) {
        return;
    }
    engine::ObjectFileLoader loader;
    auto data = engine::parse_object_file(&loader, job, file.get());
    if (!data) {
        return;
    }
    path->get_directory(directory);
    for (auto const& library : data->libraries) {
        texture_path.assign(directory);
        texture_path.append_component(library->file_name.c_str());
        add_file(job, path, &texture_path, false);
    }
    auto const count = data->material_names.size();
    for (std::size_t index = 0; index != count; ++index) {
        auto const size = data->material_names.size();
        ASSERT_VECTOR_INDEX(index, size);
        auto* const material = data.get()->find_material(&data->material_names[index]);
        if (material == nullptr) {
            continue;
        }
        for (auto const* texture : {&material->texture_names[0], &material->texture_names[1], &material->texture_names[2]}) {
            if (texture->empty()) {
                continue;
            }
            engine::resolve_object_file_texture_path(texture_path, directory, *texture);
            add_file(job, path, &texture_path, false);
        }
    }
}

void PackageBuilder::add_gltf_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                                    bool allow_absolute) {
    add_file(job, base, path, allow_absolute);
    auto const asset = engine::GltfAsset::load(job, path);
    if (!asset) {
        return;
    }
    std::vector<engine::FilePath> images;
    images.assign(asset->paths.begin(), asset->paths.end());
    for (auto& image : images) {
        add_file_relative_to(job, base, &image, directory, allow_absolute);
    }
}

void PackageBuilder::add_script_dependencies(engine::JobState* job, engine::FilePath const* base, Script const* script, bool) {
    for (auto const& resource : script->resources) {
        add_file(job, base, &resource.second, false);
    }
    add_file(job, base, &script->preview_path, false);
    auto environment = std::make_unique<NLVirtualMachineEnvironment>(class_file_cache.get());
    auto const class_root = virtual_machine_class_root();
    engine::IntrusivePointer<engine::nlvm::VirtualMachine> const machine{
        new engine::nlvm::VirtualMachine(std::move(environment), class_root, script->class_path, true, false)};
    {
        std::array<bool, 3> const compiler_flags = {false, true, true};
        auto state = machine->create_state(job, &compiler_flags, script->class_name.c_str(), current_path);
        if (state.get() == nullptr) {
            has_errors = true;
        } else {
            if (!script->class_path.text.empty()) {
                std::vector<engine::FilePath> class_files;
                script->class_path.find_files_recursively("*.nlvm", class_files, false);
                for (auto& class_file : class_files) {
                    add_file(job, base, &class_file, false);
                }
            }
            engine::FilePath path;
            for (auto const& [name, vm_class] : machine->classes) {
                if (vm_class->system_class) {
                    continue;
                }
                path.assign(script->class_path);
                {
                    engine::FilePath class_name_path(vm_class->name);
                    path.append_path(class_name_path);
                }
                path.append(".nlvm");
                add_file(job, base, &path, false);
                for (auto const string_index : vm_class->string_indices) {
                    auto const* const constant = vm_class->constant_pool.entries[string_index].get();
                    auto const* const string_constant =
                        constant->tag == engine::nlvm::ConstantPoolTag::string ? static_cast<engine::nlvm::StringConstant const*>(constant) : nullptr;
                    auto const* const text_constant =
                        vm_class->constant_with_tag<engine::nlvm::Utf8Constant>(string_constant->utf8_index, engine::nlvm::ConstantPoolTag::utf8);
                    path.assign(script->class_path);
                    {
                        engine::FilePath resource_path(text_constant->text);
                        path.append_path(resource_path);
                    }
                    add_file(job, base, &path, false);
                }
            }
        }
    }
}

bool PackageBuilder::write_park_file(engine::JobState* job, engine::File* file) {
    engine::FilePath park_directory(file->path());
    park_directory.reduce_to_directory();
    auto* const park = this->park;
    auto* const terrain = park->terrain.get();
    preview_path.clear();
    for (auto& additional : additional_files) {
        engine::FilePath base;
        add_file(job, &base, &additional, true);
    }
    prepare_absolute_files_directory();
    auto const remap_moved = [&](engine::FilePath& path) {
        auto mapped = map_path(path, park_directory);
        path.assign_moved(mapped);
    };
    auto const remap_copied = [&](engine::FilePath& path) {
        auto mapped = map_path(path, park_directory);
        path.assign(mapped);
    };
    auto const restore = [&](engine::FilePath& path) {
        path.assign(*original_path(&path));
    };
    if (terrain != nullptr) {
        auto const layer_count = static_cast<std::int32_t>(terrain->layer_count);
        for (std::int32_t index = 0; index < layer_count; ++index) {
            ASSERT(index != TERRAIN_TEXTURE_LAYER_LIMIT);
            TerrainLayerValues layer = terrain->texture_layers[index];
            for (auto* const path : layer.paths()) {
                remap_moved(*path);
            }
            terrain->set_layer(index, layer);
        }
        WaterTextureSettings water;
        water.diffuse_texture = terrain->water.diffuse_texture;
        water.bump_texture = terrain->water.bump_texture;
        water.assign_values(terrain->water);
        remap_moved(water.diffuse_texture);
        remap_moved(water.bump_texture);
        terrain->water.diffuse_texture.assign(water.diffuse_texture);
        terrain->water.bump_texture.assign(water.bump_texture);
        terrain->water.assign_values(water);
    }
    auto& preview = park->preview_image();
    if (preview.is_absolute_or_protocol()) {
        preview.make_relative(park_directory, preview_path, false);
    } else {
        preview_path.assign(preview);
    }
    remap_moved(preview);
    remap_moved(park->environment_path());
    std::vector<std::shared_ptr<NLSceneObject>> used_scene_objects;
    park->collect_used_scene_objects(&used_scene_objects, false);
    for (auto const& scene_object : used_scene_objects) {
        remap_copied(scene_object->path);
    }
    auto const coaster_count = static_cast<std::int32_t>(park->coasters.size());
    for (std::int32_t coaster_index = 0; coaster_index < coaster_count; ++coaster_index) {
        auto coaster = park->retain_coaster(coaster_index);
        auto scripts = coaster->script_collection;
        for (auto& script_path : scripts.script_files) {
            remap_moved(script_path);
        }
        for (auto& script : scripts.scripts) {
            remap_moved(script.class_path);
        }
        coaster->set_scripts(scripts);
        auto setup = coaster->train_setup();
        auto const train_count = setup.train_count;
        for (std::size_t train_index = 0; train_index != train_count; ++train_index) {
            auto& train = setup.trains[train_index];
            for (auto& entry : train.train_setup.entries) {
                remap_moved(entry.path);
            }
            auto const last_car = setup.cars_per_train;
            for (std::size_t car_index = coaster->style->train_shape.has_zero_car ^ 1; car_index <= last_car; ++car_index) {
                for (auto& entry : train.cars[car_index].entries) {
                    remap_moved(entry.path);
                }
            }
        }
        coaster->set_train_setup(setup, false);
    }
    for (auto& absolute : absolute_files) {
        if (absolute.text == park_file.text) {
            continue;
        }
        static_cast<void>(map_path(absolute, park_directory));
    }
    for (auto& additional : additional_files) {
        static_cast<void>(map_path(additional, park_directory));
    }
    std::vector<engine::FilePath*> changed_paths;
    for (auto const& instance : park->scene_object_instances) {
        if (instance == nullptr) {
            continue;
        }
        auto* const object = instance->scene_object.get();
        auto* const scripts = instance->scripts.get();
        if (scripts != nullptr) {
            for (auto& [name, value] : scripts->script_parameters) {
                auto const* const parameter = object->data.scripts.find_parameter(&name);
                if (parameter != nullptr) {
                    ScriptValueStorage current(parameter);
                    if (script_parameter_values_differ(current.get(), &value)) {
                        if (parameter->type >= ScriptParameterType::resource_any && parameter->type <= ScriptParameterType::resource_video && !value.path_value.text.empty()) {
                            remap_moved(value.path_value);
                            changed_paths.push_back(&value.path_value);
                        }
                    }
                }
            }
        }
        auto const slot_count = std::min<std::size_t>(object->data.user_texture_slots.size(), MAXIMUM_USER_TEXTURE_SLOTS);
        for (std::uint32_t slot = 0; slot != static_cast<std::uint32_t>(slot_count); ++slot) {
            auto const* const texture = instance->user_texture_path(slot);
            if (texture == nullptr || texture->text.empty()) {
                continue;
            }
            auto* const changeable = instance->user_texture_path_for_change(slot);
            ASSERT(changeable == texture);
            remap_moved(*changeable);
            changed_paths.push_back(changeable);
        }
    }
    std::vector<UsedPack> used_packs;
    collect_used_packs(&used_packs);
    park->write_file(job, file, &used_packs, false);
    if (terrain != nullptr) {
        auto const restored_layer_count = static_cast<std::int32_t>(terrain->layer_count);
        for (std::int32_t index = 0; index < restored_layer_count; ++index) {
            ASSERT(index != TERRAIN_TEXTURE_LAYER_LIMIT);
            TerrainLayerValues layer = terrain->texture_layers[index];
            for (auto* const path : layer.paths()) {
                restore(*path);
            }
            terrain->set_layer(index, layer);
        }
        WaterTextureSettings water;
        water.diffuse_texture = terrain->water.diffuse_texture;
        water.bump_texture = terrain->water.bump_texture;
        water.assign_values(terrain->water);
        restore(water.diffuse_texture);
        restore(water.bump_texture);
        terrain->water.diffuse_texture.assign(water.diffuse_texture);
        terrain->water.bump_texture.assign(water.bump_texture);
        terrain->water.assign_values(water);
    }
    restore(park->preview_image());
    restore(park->environment_path());
    for (auto const& scene_object : used_scene_objects) {
        restore(scene_object->path);
    }
    for (std::int32_t coaster_index = 0; coaster_index < coaster_count; ++coaster_index) {
        auto coaster = park->retain_coaster(coaster_index);
        auto scripts = coaster->script_collection;
        for (auto& script_path : scripts.script_files) {
            restore(script_path);
        }
        for (auto& script : scripts.scripts) {
            restore(script.class_path);
        }
        coaster->set_scripts(scripts);
        auto setup = coaster->train_setup();
        auto const train_count = setup.train_count;
        for (std::size_t train_index = 0; train_index != train_count; ++train_index) {
            auto& train = setup.trains[train_index];
            for (auto& entry : train.train_setup.entries) {
                restore(entry.path);
            }
            auto const last_car = setup.cars_per_train;
            for (std::size_t car_index = coaster->style->train_shape.has_zero_car ^ 1; car_index <= last_car; ++car_index) {
                for (auto& entry : train.cars[car_index].entries) {
                    restore(entry.path);
                }
            }
        }
        coaster->set_train_setup(setup, false);
    }
    for (auto* const path : changed_paths) {
        restore(*path);
    }
    return !job->content().has_errors;
}

namespace {
constexpr std::size_t ABSOLUTE_FILES_NAME_CAPACITY = 100;
}

void PackageBuilder::prepare_absolute_files_directory() {
    engine::FilePath probe;
    engine::FilePath reference;
    absolute_files_directory.set_text("absfiles");
    current_path.resolve_relative(absolute_files_directory, probe);
    for (std::int32_t suffix = 2; engine::File::path_exists(probe); ++suffix) {
        std::array<char, ABSOLUTE_FILES_NAME_CAPACITY> name;
        std::snprintf(name.data(), name.size(), "absfiles%d", suffix);
        absolute_files_directory.set_text(name.data());
        current_path.resolve_relative(absolute_files_directory, probe);
    }
    absolute_files_depth = 0;
    if (outside_files.empty()) {
        return;
    }
    auto const count = outside_files.size();
    std::int32_t depth = 0;
    for (;;) {
        ++depth;
        absolute_files_depth = depth;
        auto matched = true;
        for (std::size_t index = 0; index != count; ++index) {
            auto const& file = outside_files[index];
            if (file.component_count() <= absolute_files_depth) {
                matched = false;
                break;
            }
            if (index == 0) {
                file.get_components(0, absolute_files_depth, reference.text);
                continue;
            }
            engine::FilePath prefix;
            file.get_components(0, absolute_files_depth, prefix.text);
            if (prefix.text != reference.text) {
                matched = false;
                break;
            }
        }
        if (!matched) {
            break;
        }
        depth = absolute_files_depth;
    }
    absolute_files_depth = absolute_files_depth - 1;
}

engine::FilePath const* PackageBuilder::original_path(engine::FilePath const* path) {
    if (!path->is_absolute_or_protocol()) {
        return path;
    }
    for (auto& pair : path_pairs) {
        if (pair.second_path.text == path->text) {
            return &pair.first_path;
        }
    }
    return path;
}

engine::FilePath PackageBuilder::map_path(engine::FilePath const& path, engine::FilePath const& base) {
    if (!path.is_absolute_or_protocol()) {
        return path;
    }
    for (auto& pair : path_pairs) {
        if (pair.first_path.text == path.text) {
            return pair.second_path;
        }
    }
    engine::FilePath relative;
    engine::FilePath result;
    if (path.make_relative(current_path, relative, false)) {
        result.assign(base);
        result.append_path(relative);
    } else {
        result.assign(base);
        result.append_path(absolute_files_directory);
        if (absolute_files_depth >= 1) {
            engine::FilePath tail;
            auto const depth = absolute_files_depth;
            path.get_components(depth, path.component_count() - depth, tail.text);
            result.append_path(tail);
        } else {
            engine::FilePath tail(path);
            tail.remove_root();
            result.append_path(tail);
        }
    }
    path_pairs.emplace_back(path, result);
    return result;
}

namespace {
constexpr std::size_t MINIMUM_PROTOCOL_LENGTH = 3;
}

void PackageBuilder::collect_used_packs(std::vector<UsedPack>* packs) {
    std::vector<std::string> protocols;
    std::string protocol;
    packs->clear();
    for (auto const& file : protocol_files) {
        file.get_protocol(protocol);
        if (protocol.size() < MINIMUM_PROTOCOL_LENGTH) {
            continue;
        }
        if (std::find(protocols.begin(), protocols.end(), protocol) != protocols.end()) {
            continue;
        }
        protocols.push_back(protocol);
    }
    if (!protocols.empty()) {
        auto& known = used_packs();
        if (known.begin() != known.end()) {
            for (auto const& wanted : protocols) {
                for (auto const& pack : known) {
                    if (pack.identifier == wanted) {
                        packs->push_back(pack);
                        break;
                    }
                }
            }
        }
    }
    for (auto const& pack : *packs) {
        static_cast<void>(pack.name == "intern" || pack.name == "base");
    }
}

namespace {
constexpr std::uint64_t INDEX_PROGRESS_TOTAL = 1;

constexpr std::uint64_t FIRST_PROGRESS = 1;
}

void PackageBuilder::report_system_error(engine::JobState* job, std::string const& text) {
    job->capture_system_error();
    job->add_error(text.c_str());
}

std::string PackageBuilder::cannot_add_file_to_package_text(engine::FilePath const& path) {
    std::string text;
    std::string path_text;
    path.get_text(path_text);
    engine::format_text(text, "Cannot add file to package: %s", path_text.c_str());
    return text;
}

bool PackageBuilder::write_index(engine::JobState* job, engine::zipfile::ZipFile* zip, engine::FilePath const* files_prefix) {
    engine::FilePath relative_park;
    auto index_file = engine::System::create_temporary_file();
    auto written = false;
    if (index_file == nullptr) {
        job->capture_system_error();
    } else {
        engine::XMLDocument document;
        document.latin1 = false;
        auto* const root = document.create_root("root");
        auto* const park_tag = root->add_tag_element("park");
        auto* const park_file_tag = park_tag->add_tag_element("parkfile");
        auto* const files_prefix_tag = park_tag->add_tag_element("filesprefix");
        auto* const author_tag = park_tag->add_tag_element("author");
        auto* const description_tag = park_tag->add_tag_element("description");
        auto* const preview_tag = park_tag->add_tag_element("previewimage");
        auto const coaster_count = static_cast<std::int32_t>(park->coasters.size());
        for (std::int32_t index = 0; index < coaster_count; ++index) {
            auto coaster = park->retain_coaster(index);
            auto* const coaster_tag = park_tag->add_tag_element("coaster");
            coaster_tag->add_tag_with_text_string("name", coaster->name());
            coaster_tag->add_tag_with_text_string("description", coaster->style_name());
            coaster_tag->add_tag_with_int32("coasterstyleid", static_cast<std::int32_t>(coaster->style->style_id));
            coaster_tag->add_tag_with_int32("numtrains", static_cast<std::int32_t>(coaster->trains.size()));
            CoasterTrackSummary summary;
            coaster->measure_track_summary(&summary);
            coaster_tag->add_tag_with_double("maxheight", summary.highest_height);
            coaster_tag->add_tag_with_double("minheight", summary.lowest_height);
            coaster_tag->add_tag_with_double("tracklength", summary.total_section_length);
            coaster_tag->add_tag_with_double("tracklengthwostorage", summary.driven_section_length);
        }
        park_tag->add_tag_with_text("loadingpaneltype", park->loading_panel_type == LoadingPanelPosition::bottom ? "bottom" : "center");
        current_path.relative_path_via_original(park_file, relative_park);
        park_file_tag->add_text(relative_park.text);
        author_tag->add_text(park->author);
        description_tag->add_text(park->description);
        preview_tag->add_text(preview_path.text);
        if (preview_image != nullptr) {
            engine::save_embedded_bitmap(*job, preview_image.get(), "embeddedpreviewimage", park_tag);
        }
        files_prefix_tag->add_text(files_prefix->text);
        document.format("  ");
        auto error = document.save(index_file.get());
        if (error != nullptr) {
            job->add_load_error(error);
        } else {
            index_file->seek(0, engine::SeekOrigin::begin);
            engine::FilePath const index_path("index.xml");
            written = zip->add_file(index_file.get(), index_path, true);
        }
        index_file->close();
        index_file.reset();
        error.reset();
        if (written) {
            return true;
        }
    }
    engine::FilePath const index_path("index.xml");
    job->add_error(cannot_add_file_to_package_text(index_path).c_str());
    return false;
}

bool PackageBuilder::write(engine::JobState* job, engine::FilePath const* package_path) {
    engine::FilePath source_path;
    engine::FilePath destination_path;
    engine::FilePath package_entry_path;
    engine::FilePath files_path;
    auto park_temporary = engine::System::create_temporary_file();
    if (park_temporary == nullptr) {
        report_system_error(job, "Cannot create temporary file");
        return !job->content().has_errors;
    }
    {
        auto step = job->begin_progress_step(10);
        step.set(1, "Saving Park File");
        auto const saved = write_park_file(job, park_temporary.get());
        step.set(9, "Creating Package File");
        if (saved) {
            park_temporary->seek(0, engine::SeekOrigin::begin);
            auto output = engine::open_normal_file(*package_path);
            auto zip = std::make_unique<engine::zipfile::ZipFile>();
            if (!zip->open_for_writing(output.get())) {
                std::string text;
                package_path->get_text(text);
                text.append(": Cannot create file");
                report_system_error(job, text);
            } else {
                files_path.set_text("files");
                {
                    auto index_step = job->begin_progress_step(INDEX_PROGRESS_TOTAL);
                    index_step.set(FIRST_PROGRESS, nullptr);
                    auto ok = write_index(job, zip.get(), &files_path);
                    auto const pair_count = static_cast<std::int32_t>(path_pairs.size());
                    if (pair_count >= 0 && ok) {
                        auto const total = static_cast<std::uint64_t>(pair_count) + 1;
                        for (std::int32_t index = 0;;) {
                            auto entry_step = job->begin_progress_step(total);
                            entry_step.set(FIRST_PROGRESS, nullptr);
                            engine::IntrusivePointer<engine::File> source;
                            if (index == 0) {
                                source_path.assign(park_temporary->path());
                                source = park_temporary;
                                park_file.get_file_name(destination_path.text);
                            } else {
                                auto const pair_index = static_cast<std::size_t>(index - 1);
                                auto const pair_total = path_pairs.size();
                                ASSERT_VECTOR_INDEX(pair_index, pair_total);
                                auto const& pair = path_pairs[pair_index];
                                source_path.assign(pair.first_path);
                                destination_path.assign(pair.second_path);
                            }
                            if (engine::File::path_is_directory(source_path)) {
                                ok = true;
                            } else {
                                if (source_path.text[0] != '/') {
                                    current_path.resolve_relative(source_path, source_path);
                                }
                                if (source == nullptr) {
                                    source = engine::open_file(source_path);
                                }
                                if (source == nullptr) {
                                    std::string text;
                                    source_path.get_text(text);
                                    text.append(": File not found");
                                    engine::add_job_warning_formatted(*job, "%s", text.c_str());
                                    ok = true;
                                } else {
                                    if (destination_path.text[0] == '/') {
                                        engine::FilePath relative;
                                        engine::FilePath directory(park_temporary->path());
                                        directory.reduce_to_directory();
                                        destination_path.make_relative(directory, relative, false);
                                        package_entry_path.assign(files_path);
                                        package_entry_path.append_path(relative);
                                    } else {
                                        package_entry_path.assign(files_path);
                                        package_entry_path.append_path(destination_path);
                                    }
                                    if (zip->add_file(source.get(), package_entry_path, true)) {
                                        ok = true;
                                    } else {
                                        report_system_error(job, cannot_add_file_to_package_text(source_path));
                                        ok = false;
                                    }
                                }
                            }
                            source.reset();
                            if (index >= pair_count) {
                                break;
                            }
                            ++index;
                            if (!ok) {
                                break;
                            }
                        }
                    }
                }
                if (!zip->close()) {
                    report_system_error(job, "Cannot save package");
                }
            }
        }
        park_temporary->close();
        park_temporary.reset();
    }
    return !job->content().has_errors;
}
}
