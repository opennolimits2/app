#include "nolimits/park.hpp"

#include "engine/allege.hpp"
#include "engine/ambient_occlusion_helper.hpp"
#include "engine/angle.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/background_job.hpp"
#include "engine/bitmap.hpp"
#include "engine/chunked_file_invalid_file_format_error.hpp"
#include "engine/collada_timer.hpp"
#include "engine/color.hpp"
#include "engine/deferred_light_state_bit_clearing.hpp"
#include "engine/dynamic_clouds_object.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/entity_message_skybox_object_test_sun.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/graph_tools.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/light.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/pixel_format.hpp"
#include "engine/program_environment.hpp"
#include "engine/ray.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_object.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model.hpp"
#include "engine/scene_query.hpp"
#include "engine/shader_program.hpp"
#include "engine/sky_item_entity.hpp"
#include "engine/sun_entity.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/view_state.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/background_plant_slot.hpp"
#include "nolimits/background_recreation.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/car_setup.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/commands/park_environment_command.hpp"
#include "nolimits/commands/park_settings_command.hpp"
#include "nolimits/commands/undo_until_marker_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/deselect_pick_object_iterator.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/editor_park_actions.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_settings_dialog.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/find_object_pick_object_iterator.hpp"
#include "nolimits/lambda_pick_object_iterator.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/no_limits2_additional1_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_additional2_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_base_transfer_track_chunk.hpp"
#include "nolimits/no_limits2_beam_chunk.hpp"
#include "nolimits/no_limits2_car_chunk.hpp"
#include "nolimits/no_limits2_coaster_extra_data_chunk.hpp"
#include "nolimits/no_limits2_custom_friction_chunk.hpp"
#include "nolimits/no_limits2_file_scripts_chunk.hpp"
#include "nolimits/no_limits2_footer_nodes_chunk.hpp"
#include "nolimits/no_limits2_four_d_parameter_point_chunk.hpp"
#include "nolimits/no_limits2_free_nodes_chunk.hpp"
#include "nolimits/no_limits2_new_new_terrain_chunk.hpp"
#include "nolimits/no_limits2_overlay_chunk.hpp"
#include "nolimits/no_limits2_path_chunk.hpp"
#include "nolimits/no_limits2_path_string_table_chunk.hpp"
#include "nolimits/no_limits2_roll_point_chunk.hpp"
#include "nolimits/no_limits2_scenery_instance_script_param_chunk.hpp"
#include "nolimits/no_limits2_script_chunk.hpp"
#include "nolimits/no_limits2_section_chunk.hpp"
#include "nolimits/no_limits2_segment_chunk.hpp"
#include "nolimits/no_limits2_separator_point_chunk.hpp"
#include "nolimits/no_limits2_style_option_chunk.hpp"
#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"
#include "nolimits/no_limits2_supports_prefab_table_chunk.hpp"
#include "nolimits/no_limits2_switch_track_chunk.hpp"
#include "nolimits/no_limits2_terrain_chunk.hpp"
#include "nolimits/no_limits2_terrain_extra_layer_data.hpp"
#include "nolimits/no_limits2_terrain_user_layer_data.hpp"
#include "nolimits/no_limits2_tilt_track_chunk.hpp"
#include "nolimits/no_limits2_track_trigger_point_chunk.hpp"
#include "nolimits/no_limits2_train_chunk.hpp"
#include "nolimits/no_limits2_transfer_table_chunk.hpp"
#include "nolimits/no_limits2_used_packs_chunk.hpp"
#include "nolimits/no_limits2_user_texture_scenery_info_chunk.hpp"
#include "nolimits/package_builder_reference.hpp"
#include "nolimits/packages.hpp"
#include "nolimits/park_chunk_reader.hpp"
#include "nolimits/park_commands.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_frame.hpp"
#include "nolimits/park_owned_object.hpp"
#include "nolimits/park_read_access.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/pick_object_iterator.hpp"
#include "nolimits/play.hpp"
#include "nolimits/query_object_at_index_pick_object_iterator.hpp"
#include "nolimits/rendered_park.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/script_parameter_value.hpp"
#include "nolimits/script_value_storage.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/sky_reference.hpp"
#include "nolimits/sky_render.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/station_settings_dialog.hpp"
#include "nolimits/station_synchronizer.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/support_prefab.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/track_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/train_slot.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/tunnel_convex_intersector.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/version.hpp"
#include "nolimits/wait_cursor_scope.hpp"
#include "nolimits/water_texture_settings.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace nolimits {

TerrainOwner Park::replace_terrain(TerrainOwner& replacement) {
    TerrainOwner previous;
    if (terrain != nullptr) {
        terrain->remove_tiles_from_octree();
        ASSERT(terrain->owner_park == this);
        terrain->owner_park = nullptr;
        previous = std::move(terrain);
    }
    terrain = std::move(replacement);
    if (terrain != nullptr) {
        ASSERT(terrain->owner_park == nullptr || terrain->owner_park == this);
        terrain->owner_park = this;
        if (scene_attached) {
            terrain->add_tiles_to_octree();
        }
    }
    if (terrain != nullptr) {
        changed_terrain_rect = {.x = 0, .y = 0, .width = terrain->vertex_count_x, .height = terrain->vertex_count_z};
    }
    changes |= ParkChange::terrain_rect | ParkChange::terrain_edited | ParkChange::terrain_settings;
    return previous;
}

void Park::update_station_synchronizer(float) {
    ASSERT(station_synchronizer != nullptr);
    station_synchronizer->release_synchronized_groups();
    station_synchronizer->update_synchronized_groups();
}

void Park::clear_station_ready(NLSection const* section) {
    if (station_synchronizer == nullptr) {
        return;
    }
    station_synchronizer_mutex.lock();
    station_synchronizer->clear_station_ready(section);
    station_synchronizer_mutex.unlock();
}

void Park::set_station_ready(NLSection const* section) {
    if (station_synchronizer == nullptr) {
        return;
    }
    station_synchronizer_mutex.lock();
    station_synchronizer->set_station_ready(section);
    station_synchronizer_mutex.unlock();
}

bool Park::synchronized_stations_ready(NLSection const* section) {
    if (station_synchronizer == nullptr) {
        return false;
    }
    station_synchronizer_mutex.lock();
    auto const ready = station_synchronizer->synchronized_stations_ready(section);
    station_synchronizer_mutex.unlock();
    return ready;
}

bool Park::find_sound_environment(std::int32_t zone, engine::Vector3<float> const& position, std::int32_t& index, float& strength) const {
    for (auto coaster = coasters.begin(); coaster != coasters.end(); ++coaster) {
        if ((*coaster)->find_sound_environment(zone, &position, &index, &strength)) {
            return true;
        }
    }
    index = -1;
    strength = 0;
    return false;
}

float Park::sun_elevation() const {
    if (sun == nullptr) {
        return 0;
    }
    return sun->elevation;
}

namespace {
constexpr engine::TextureFlag ground_texture_flags =
    engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::clamped_texture_flags | engine::TextureFlag::mipmaps;

constexpr engine::TextureFlag normal_texture_flags = engine::clamped_texture_flags | engine::TextureFlag::mipmaps;

constexpr auto ground_program_options = engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                        engine::ShaderProgramOption::linear_shading;

constexpr std::int32_t GROUND_TEXTURE = 0xb;

struct TimerScope {
    engine::ColladaTimer timer{"", 1, engine::LogLevel::notice};

    TimerScope() {
        engine::ColladaTimer::start(&timer);
    }
};
}

engine::IntrusivePointer<engine::RefObject> Park::create_model_object(engine::JobState& job, engine::Model* model) {
    auto* const object = new engine::RenderObject(engine::GameObjectFlag{});
    engine::ShaderFlag flags{};
    std::int32_t const mirrored = 0;
    object->construct_from_model(&job, &flags, &mirrored, model, nullptr);
    return engine::IntrusivePointer<engine::RefObject>(object);
}

void Park::create_ground_textures(engine::Bitmap* ground_bitmap, engine::Bitmap* normal_bitmap, EncodeNormalMode mode) {
    auto flags = ground_texture_flags;
    first_global_texture = engine::create_texture_from_bitmap(ground_bitmap, engine::PixelFormat::dxt1, &flags);
    if (scene_attached) {
        engine::set_global_texture(FIRST_GLOBAL_TEXTURE_SLOT, first_global_texture);
    }
    if (normal_bitmap == nullptr) {
        return;
    }
    auto format = engine::PixelFormat::luminance8_alpha8;
    if (engine::core_profile_context()) {
        ASSERT(mode == EncodeNormalMode::red_green);
        format = engine::PixelFormat::rg8;
    } else {
        ASSERT(mode == EncodeNormalMode::luminance_alpha);
    }
    flags = normal_texture_flags;
    second_global_texture = engine::create_texture_from_bitmap(normal_bitmap, format, &flags);
    if (scene_attached) {
        engine::set_global_texture(SECOND_GLOBAL_TEXTURE_SLOT, second_global_texture);
    }
}

void Park::register_background_object(engine::RefObject* object) {
    extend_background_view_distance(&background_boundary, static_cast<engine::GameObject const*>(object), true);
    auto* const light = sun_light.get();
    if (light == nullptr || light->index == 0xffffffff) {
        return;
    }
    static_cast<engine::GameObject*>(object)->set_engine_state_bit(light->index, true, true);
}

void Park::create_ground_object(engine::JobState& job, BackgroundGenerator& generator, engine::Model* ground_model, engine::Bitmap* ground_bitmap,
                                  engine::Bitmap* normal_bitmap, EncodeNormalMode mode) {
    auto step = job.begin_progress_step(10);
    step.set(8, nullptr);
    if (auto material = ground_model->find_scene_material("ground"); material.get() != nullptr) {
        material->flags = 0;
        auto program = engine::make_shader_program();
        program->options |= ground_program_options;
        if (normal_bitmap != nullptr) {
            program->set_color_from_bump_lighting();
            auto* const normal_unit = program->tex_unit(0);
            normal_unit->set_tc_gen_base();
            normal_unit->set_engine_texture(0xc);
            normal_unit->wrap_mode = engine::WrapMode::clamp;
            normal_unit->set_bump_normal_gloss();
            auto channels = engine::NormalMapChannels::world_rgb;
            switch (mode) {
            case EncodeNormalMode::luminance_alpha:
                channels = engine::NormalMapChannels::world_red_alpha;
                break;
            case EncodeNormalMode::red_green:
                channels = engine::NormalMapChannels::world_red_green;
                break;
            }
            normal_unit->normal_map_channels = channels;
            auto* const color_unit = program->tex_unit(1);
            color_unit->set_tc_gen_base();
            color_unit->set_engine_texture(GROUND_TEXTURE);
            color_unit->wrap_mode = engine::WrapMode::clamp;
            program->shader_core.assign("result = mul(color, tex1);");
        } else {
            program->set_color_from_standard_lighting();
            auto* const color_unit = program->tex_unit(0);
            color_unit->set_tc_gen_base();
            color_unit->set_engine_texture(GROUND_TEXTURE);
            color_unit->wrap_mode = engine::WrapMode::clamp;
            program->shader_core.assign("result = mul(color, tex0);");
        }
        material->set_shader_program(program);
    }
    generator.generate_trees(&job, ground_model);
    step.set(1, nullptr);
    generator.add_plants(&job, ground_model);
    engine::log_verbose("Total Background Triangles: %zu\n", engine::count_scene_model_triangles(ground_model, 0));
    generator.release_ground();
    step.set(1, nullptr);
    {
        auto const object = create_model_object(job, ground_model);
        static_cast<engine::GameObject*>(object.get())->set_render_layers(0x800);
        background = std::make_unique<Background>(object.get());
    }
    if (background == nullptr) {
        return;
    }
    create_ground_textures(ground_bitmap, normal_bitmap, mode);
}

void Park::create_water_object(engine::JobState& job, engine::Model* water_model) {
    auto step = job.begin_progress_step(2);
    step.set(1, nullptr);
    auto& warning_flag = job.content().errors_as_warnings;
    auto const previous_warning_flag = warning_flag;
    warning_flag = true;
    {
        auto material = water_model->find_scene_material("water");
        if (material.get() != nullptr) {
            apply_water_material(&job, material.get(), &terrain->water);
        }
        step.set(1, nullptr);
        water = create_model_object(job, water_model);
    }
    warning_flag = previous_warning_flag;
}

void Park::create_background_ground(engine::JobState& job, BackgroundGenerator& generator) {
    background.reset();
    remove_global_texture(FIRST_GLOBAL_TEXTURE_SLOT, first_global_texture);
    first_global_texture.reset();
    remove_global_texture(SECOND_GLOBAL_TEXTURE_SLOT, second_global_texture);
    second_global_texture.reset();
    water.reset();
    TimerScope timer_scope;
    if (terrain != nullptr) {
        engine::IntrusivePointer<engine::Model> ground_model;
        engine::IntrusivePointer<engine::Model> water_model;
        auto ground_bitmap = engine::create_bitmap();
        auto normal_bitmap = engine::create_bitmap();
        auto step = job.begin_progress_step(100);
        step.set(0x59, nullptr);
        auto const core_profile = engine::core_profile_context();
        auto const mode = core_profile ? EncodeNormalMode::red_green : EncodeNormalMode::luminance_alpha;
        generator.generate_models(&job, &ground_model, &water_model, ground_bitmap.get(), normal_bitmap.get(),
                                  static_cast<std::int32_t>(mode));
        step.set(0xa, nullptr);
        if (ground_model.get() != nullptr) {
            create_ground_object(job, generator, ground_model.get(), ground_bitmap.get(), normal_bitmap.get(), mode);
        }
        step.set(1, nullptr);
        if (water_model.get() != nullptr) {
            create_water_object(job, water_model.get());
        }
    }
    if (background != nullptr && background->source_object != nullptr) {
        register_background_object(background->source_object.get());
    }
    if (water != nullptr) {
        register_background_object(water.get());
    }
    timer_scope.timer.level = engine::LogLevel::verbose;
    engine::ColladaTimer::finish(&timer_scope.timer, "Total background time");
}

namespace {
constexpr std::uint8_t scene_object_instantiable_flag = 0x8;
}

void Park::extend_with_retained(std::size_t slot) {
    auto* const object = retained_objects[slot].get();
    if (object != nullptr) {
        extend_background_view_distance(&background_boundary, static_cast<engine::GameObject const*>(object), true);
    }
}

void Park::place_background_object(engine::JobState& job, BackgroundGenerator& generator, EnvironmentObject const& object,
                                     NLSceneObject* scene_object) {
    auto const azimuth = static_cast<float>(engine::radians(static_cast<double>(object.placement[0])));
    double sideways;
    double forwards;
    engine::polar_offset(sideways, forwards, static_cast<double>(azimuth), static_cast<double>(object.placement[1]));
    engine::Vector3<float> position = {.x = static_cast<float>(sideways), .y = 0.0f, .z = static_cast<float>(forwards)};
    if (object.auto_height == 0 || !generator.terrain_height_at(&position)) {
        position.y = object.placement[2];
    }
    auto step = job.begin_progress_step(100);
    step.set(99, nullptr);
    SceneObjectInstanceArguments arguments;
    arguments.position = position;
    auto reference = scene_object->create_instance(&job, &arguments);
    step.set(1, nullptr);
    auto* const instance = reference.get();
    if (instance == nullptr) {
        return;
    }
    engine::Vector3<float> const rotation = {
        .x = 0.0f, .y = static_cast<float>(engine::radians(static_cast<double>(object.placement[3]))), .z = 0.0f};
    instance->set_rotation(rotation);
    instance->update_transform(&job);
    background_scene_objects.push_back(reference);
}

void Park::load_background_plants(engine::JobState& job, BackgroundGenerator& generator) {
    auto step = job.begin_progress_step(3);
    for (std::size_t index = 0; index < environment->background_plants.size(); ++index) {
        step.set(1, nullptr);
        generator.plant_intensities[index] = 0.0f;
        auto const& plant = environment->background_plants[index];
        if (!plant.path.text.empty()) {
            engine::JobUsedInScope const used_in_scope(job, environment->file_path);
            if (generator.plant(index).load(job, plant.path)) {
                generator.plant_intensities[index] = plant.intensity;
            }
        }
    }
}

void Park::release_background_scene_objects() {
    background_scene_objects.clear();
}

void Park::place_background_objects(engine::JobState& job, BackgroundGenerator& generator) {
    engine::JobUsedInScope const used_in_scope(job, environment->file_path);
    auto& warning_flag = job.content().errors_as_warnings;
    auto const previous_warning_flag = warning_flag;
    warning_flag = true;
    auto const& environment_objects = environment->objects;
    auto const count = environment_objects.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto count_step = job.begin_progress_step(count);
        count_step.set(1, nullptr);
        auto const* const objects = environment->objects.data();
        auto load_step = job.begin_progress_step(2);
        load_step.set(1, nullptr);
        std::int32_t load_result = 0;
        auto const scene_object = load_scene_object(job, objects[index].path, true, nullptr, &load_result);
        load_step.set(1, nullptr);
        if (scene_object == nullptr) {
            continue;
        }
        if ((scene_object->load_flags & scene_object_instantiable_flag) == 0) {
            continue;
        }
        place_background_object(job, generator, objects[index], scene_object.get());
    }
    warning_flag = previous_warning_flag;
}

void Park::build_background_scene_objects(engine::JobState& job) {
    auto step = job.begin_progress_step(100);
    step.set(90, nullptr);
    BackgroundGenerator generator(terrain.get());
    generator.reset();
    if (environment->generated_background != 0) {
        generator.apply_environment(*environment, *settings_instance());
        auto ground_step = job.begin_progress_step(100);
        ground_step.set(2, nullptr);
        auto const& layers = environment->background_layers;
        if (&generator.background_layers != &layers) {
            generator.background_layers = layers;
        }
        load_background_plants(job, generator);
        background_boundary = generator.blend_half_size;
        ground_step.set(98, nullptr);
        create_background_ground(job, generator);
    }
    engine::log_verbose("Size of background: %zu\n", sizeof(BackgroundGenerator));
    step.set(10, nullptr);
    release_background_scene_objects();
    place_background_objects(job, generator);
}

void Park::release_coaster_references() {
    for (auto const& coaster : coasters) {
        coaster->supports->reset_shared();
    }
}

bool Park::coaster_index_valid(std::int32_t index) const {
    return index >= 0 && index < static_cast<std::int32_t>(coasters.size());
}

bool Park::load_from_path(engine::JobState& job, engine::FilePath const& path, bool coasters_only, bool from_package) {
    auto file = job.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    return load(job, file.get(), coasters_only, from_package);
}

void Park::begin_undo_group(engine::JobState* job) {
    auto marker = create_undo_marker_command();
    execute(job, marker.get());
}

void Park::end_undo_group(engine::JobState* job, char const* name) {
    engine::IntrusivePointer<UndoUntilMarkerCommand> const marker{new UndoUntilMarkerCommand};
    marker->name_text.assign(name);
    marker->undo_until_marker = true;
    execute(job, marker.get());
}

namespace {
struct SceneObjectPathOrder {
    bool operator()(std::shared_ptr<NLSceneObject> const& first, std::shared_ptr<NLSceneObject> const& second) const {
        return first->path.compare_case_insensitive(second->path) < 0;
    }
};
}

void Park::collect_used_scene_objects(std::vector<std::shared_ptr<NLSceneObject>>* scene_objects, bool sorted) {
    scene_objects->clear();
    for (auto const& instance : scene_object_instances) {
        auto found = false;
        for (auto const& collected : *scene_objects) {
            if (collected == instance->scene_object) {
                found = true;
                break;
            }
        }
        if (found) {
            continue;
        }
        scene_objects->push_back(instance->scene_object);
    }
    if (sorted) {
        std::sort(scene_objects->begin(), scene_objects->end(), SceneObjectPathOrder{});
    }
}

namespace {
constexpr std::uint32_t RESET_MASK = 0xffffffff;
}

bool Park::deselect_pick_objects(std::uint32_t mask) {
    DeselectPickObjectIterator iterator;
    iterator.mask = mask;
    apply_visitor(PickVisitMode::every_pick, &iterator);
    return iterator.changed != 0;
}

bool Park::reset_edit_session() {
    return deselect_pick_objects(RESET_MASK);
}

bool Park::apply_edit_view_mask(std::uint32_t const* mask) {
    return deselect_pick_objects(*mask);
}

namespace {
constexpr engine::Vector3<float> OBSTRUCTION_MINIMUM = {
    .x = -0.52f, .y = 0.0f, .z = -0.26f};

constexpr engine::Vector3<float> OBSTRUCTION_MAXIMUM = {
    .x = 0.52f, .y = 1.0f, .z = 0.26f};

constexpr auto UNIT = 1.0f;
}

bool Park::control_panel_position_obstructed(engine::Matrix4x3rm<float> const* frame) {
    engine::AxisAlignedBoundingBox bounds;
    bounds.set_from_minimum_and_maximum(OBSTRUCTION_MINIMUM, OBSTRUCTION_MAXIMUM);
    engine::OrientedBoundingBox const local_box = {
        .center = bounds.center,
        .half_extents = bounds.half_extents,
        .axes = {{{.x = UNIT, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = UNIT, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = UNIT}}},
    };
    auto const box = local_box.transformed(*frame);
    for (auto const& coaster : coasters) {
        auto* const supports = coaster->supports.get();
        if (supports == nullptr) {
            continue;
        }
        supports->update_attached_beams_cache();
        auto const count = static_cast<std::uint32_t>(supports->free_nodes.size());
        for (std::uint32_t index = 0; index < count; ++index) {
            auto const size = supports->free_nodes.size();
            ASSERT_VECTOR_INDEX(index, size);
            auto* const node = supports->free_nodes[index].get();
            if (!box.contains_point(&node->free_position)) {
                continue;
            }
            if (node->attached_beam_count() > 0) {
                return true;
            }
        }
    }
    for (auto const& instance : scene_object_instances) {
        if (box.contains_point(&instance->translation)) {
            return true;
        }
    }
    return false;
}

void Park::apply_lambda_pick_object_iterator(PickVisitMode mode, PickObjectCallback* callback) {
    LambdaPickObjectIterator iterator;
    iterator.callback = callback;
    apply_visitor(mode, &iterator);
}

namespace {
using engine::ViewState;
}

bool Park::view_above_water(engine::ViewState const* view_state) const {
    for (auto const& coaster : coasters) {
        auto const* const intern = coaster->intern.get();
        if (intern == nullptr) {
            continue;
        }
        auto const& elements = intern->bounded_elements;
        auto const count = static_cast<std::int32_t>(elements.size());
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* const element = static_cast<TunnelConvexIntersector const*>(elements.at(index));
            if (!element->reaches_below_origin) {
                continue;
            }
            std::uint32_t plane_mask = view_state->active_plane_mask;
            if (view_state->intersects_axis_aligned_box(element->bounds, plane_mask)) {
                return true;
            }
        }
    }
    return false;
}

namespace {
using engine::ViewPassType;
}

void Park::render_water_tree(engine::ViewState* view_state, engine::ViewPassType pass_type) const {
    if (pass_type != engine::ViewPassType::main || water == nullptr) {
        return;
    }
    static_cast<engine::GameObject*>(water.get())->render_tree(view_state, true);
}

void Park::render_background_object_trees(engine::ViewState* view_state) const {
    for (auto const& instance : background_scene_objects) {
        if (instance->has_moving_object != 0 && instance->game_object != nullptr) {
            instance->game_object->render_tree(view_state, true);
        } else if (has_flag(instance->flags, SceneObjectInstanceFlag::scene_entity) && instance->game_object != nullptr) {
            instance->game_object->render_tree(view_state, true);
        }
    }
}

void Park::collect_used_packs(engine::JobState&, engine::FilePath const& directory, engine::FilePath const& path) {
    engine::JobState local_job;
    local_job.content().logs_new_messages = false;
    PackageBuilderReference builder;
    builder.collect(&local_job, this, &directory, &path);
    builder.collect_used_packs(change_list.get());
    local_job.clear_messages();
}

namespace {
constexpr ParkChange SCENE_CHANGES_MASK =
    ParkChange::terrain_edited | ParkChange::terrain_settings | ParkChange::coasters | ParkChange::environment | ParkChange::paths;

constexpr std::uint32_t SUPPORTS_CHANGED = 0x8000;

constexpr std::uint32_t COMPUTE_ANGLES_BIT = 14;
}

bool Park::rebuild(NLCommand* command) {
    engine::JobState job;
    auto const initial_changes = changes;
    auto result = has_flag(initial_changes, SCENE_CHANGES_MASK);
    for (auto const& coaster : coasters) {
        if (has_flag(initial_changes, ParkChange::terrain_rect)) {
            auto* const supports = coaster->supports.get();
            if (static_cast<std::int32_t>(supports->footer_nodes.size()) > 0 || !supports->generated_footer_nodes.empty()) {
                coaster->add_changes(SUPPORTS_CHANGED);
            }
        }
        if (coaster->changes != 0) {
            result = coaster->rebuild(command) || result;
        }
    }
    auto changes = this->changes;
    if (has_flag(initial_changes, ParkChange::terrain_rect) || has_flag(changes, ParkChange::scene_object_instances)) {
        for (auto const& instance : scene_object_instances) {
            if (!has_flag(initial_changes, ParkChange::terrain_rect) && !has_flag(instance->flags, SceneObjectInstanceFlag::pending)) {
                continue;
            }
            if (instance->is_placed()) {
                auto translation = instance->translation;
                auto rotation = instance->rotation;
                auto scale = instance->scale;
                auto const compute_angles =
                    ((instance->scene_object->data.flags >> COMPUTE_ANGLES_BIT) & 1) != 0;
                terrain->place_on_surface(translation, rotation, compute_angles);
                instance->set_transform(&job, &translation, &scale, &rotation);
            }
            instance->flags &= ~SceneObjectInstanceFlag::pending;
        }
        changes = this->changes;
        result = true;
    }
    if ((has_flag(initial_changes, ParkChange::terrain_rect) || has_flag(changes, ParkChange::paths)) && terrain != nullptr) {
        auto* const terrain = this->terrain.get();
        auto const entry_count = static_cast<std::int32_t>(paths->entries.size());
        if (entry_count >= 1) {
            paths->prepare_for_terrain(job, terrain);
            for (std::int32_t index = 0; index != entry_count; ++index) {
                paths->apply_path_to_terrain(index, terrain);
            }
        }
        if (has_flag(changes, ParkChange::paths)) {
            terrain->apply_changes(job, 0);
        }
    }
    auto const final_changes = this->changes;
    result = final_changes != ParkChange{} || result;
    this->changes = ParkChange{};
    previous_changes = final_changes;
    changed_terrain_rect = {};
    return result;
}

void Park::undo_state_changed() {
    notify(1);
}

void Park::command_executed(NLCommand* command, bool undone) {
    auto const changed = rebuild(undone ? nullptr : command);
    if (changed) {
        if (!changes_enabled) {
            changes_pending = true;
            return;
        }
    } else if (!changes_enabled || !changes_pending) {
        return;
    }
    changes_pending = false;
    notify(0);
}

void Park::set_selected_coaster_index(std::int32_t index) {
    selected_coaster_index = index;
}

std::int32_t Park::coaster_index(NLCoaster const* coaster) const {
    auto const position = std::ranges::find(coasters, coaster, &engine::IntrusivePointer<NLCoaster>::get);
    if (position == coasters.end()) {
        return -1;
    }
    return static_cast<std::int32_t>(position - coasters.begin());
}

engine::IntrusivePointer<NLCoaster> Park::retain_coaster(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = coasters.size();
    ASSERT_VECTOR_INDEX(position, count);
    return coasters[position];
}

Paths* Park::path_collection() const {
    return paths.get();
}

void Park::insert_coaster(std::int32_t index, NLCoaster* coaster) {
    auto& coasters = this->coasters;
    if (coasters.size() == std::size_t(INT32_MAX)) {
        engine::throw_runtime_exception("Too many coasters");
    }
    ASSERT(index >= 0 && coasters.size() >= static_cast<std::uint32_t>(index));
    ASSERT(coaster->park == nullptr);
    coasters.insert(coasters.begin() + index, engine::IntrusivePointer<NLCoaster>::retained(coaster));
    coaster->park = this;
    changes |= ParkChange::coasters;
    std::uint32_t const flags = 0x8000;
    coaster->add_changes(flags);
}

void Park::remove_coaster(NLCoaster* coaster) {
    auto const position = std::ranges::find(coasters, coaster, &engine::IntrusivePointer<NLCoaster>::get);
    if (position == coasters.end()) {
        return;
    }
    if (static_cast<std::int32_t>(position - coasters.begin()) == -1) {
        return;
    }
    ASSERT(coaster->park == this);
    coaster->park = nullptr;
    auto removed = std::move(*position);
    coasters.erase(position);
    removed.reset();
    changes |= ParkChange::coasters;
}

SceneObjectInstance* Park::valid_scene_object_instance(std::int32_t index) const {
    if (index < 0 || index >= static_cast<std::int32_t>(scene_object_instances.size())) {
        return nullptr;
    }
    return scene_object_instance_at(index);
}

void Park::set_initial_position(bool enabled, engine::Vector3<float> const& position, float yaw, float pitch) {
    initial_position_enabled = enabled;
    if (enabled) {
        initial_position = position;
        initial_yaw = yaw;
        initial_pitch = pitch;
        return;
    }
    initial_position = {};
    initial_yaw = 0;
    initial_pitch = 0;
}

void Park::set_initial_view(InitialView view) {
    initial_view = view;
}

SceneObjectInstance* Park::scene_object_instance_at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    ASSERT_VECTOR_INDEX(position, scene_object_instances.size());
    return scene_object_instances[position].get();
}

SceneObjectInstance* Park::single_selected_scene_object_instance(std::int32_t* index) const {
    auto const count = static_cast<std::int32_t>(scene_object_instances.size());
    if (count < 1) {
        return nullptr;
    }
    SceneObjectInstance* found = nullptr;
    for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(scene_object_instances.size()); ++position) {
        auto* const instance = scene_object_instance_at(static_cast<std::int32_t>(position));
        if (!instance->pick_selected(0)) {
            continue;
        }
        if (found != nullptr) {
            return nullptr;
        }
        found = instance;
        if (index != nullptr) {
            *index = static_cast<std::int32_t>(position);
        }
    }
    return found;
}

std::int32_t Park::scene_object_instance_index(SceneObjectInstance const* instance) const {
    auto const position = std::ranges::find(scene_object_instances, instance, &engine::IntrusivePointer<SceneObjectInstance>::get);
    if (position == scene_object_instances.end()) {
        return -1;
    }
    return static_cast<std::int32_t>(position - scene_object_instances.begin());
}

void Park::mark_scene_object_instance_changed(SceneObjectInstance* instance) {
    if (instance == nullptr) {
        return;
    }
    instance->flags |= SceneObjectInstanceFlag::pending;
    changes |= ParkChange::scene_object_instances;
}

void Park::remove_coaster_scene_object_instance(SceneObjectInstance* instance) {
    auto const position = std::find_if(coaster_scene_object_instances.begin(), coaster_scene_object_instances.end(),
                                       [instance](auto const& candidate) { return candidate.get() == instance; });
    if (position == coaster_scene_object_instances.end()) {
        return;
    }
    instance->remove_from_scene();
    auto const removed = std::move(*position);
    coaster_scene_object_instances.erase(position);
}

Park::Park() {
    if (auto const* const current_settings = settings()) {
        maximum_undo_levels = static_cast<std::size_t>(engine::clamped(current_settings->undo_levels, 0, 1000000));
    }
    override_date = {6, 30, 12, 0};
    environment = std::make_unique<Environment>();
    destroying = true;
    read_only = false;
    paths = std::make_unique<Paths>();
    paths->set_owner_park(this);
}

Park::~Park() {
    destroying = true;
    reset();
    if (paths != nullptr) {
        paths->set_owner_park(nullptr);
    }
    paths.reset();
    station_synchronizer.reset();
    background_scene_objects.clear();
    environment.reset();
    sky_cube_map.reset();
    background.reset();
    owned_object.reset();
    sky_object.reset();
    terrain.reset();
    registered_objects.clear();
    coaster_scene_object_instances.clear();
    change_list.reset();
}

void Park::reset() {
    {
        engine::DeferredLightStateBitClearing const deferred_light_state_bit_clearing;
        detach_from_scene();
    }
    for (auto const& registered : registered_objects) {
        registered->owner = nullptr;
    }
    registered_objects.clear();
    if (terrain != nullptr) {
        ASSERT(terrain->owner_park == this);
        terrain->owner_park = nullptr;
        terrain.reset();
    }
    sun_light.reset();
    moon.reset();
    sun.reset();
    weather.reset();
    sky_color_fractions = {};
    sky_object.reset();
    sky_cube_map.reset();
    if (day_sim != nullptr) {
        day_sim->park = nullptr;
        day_sim->skybox_computation.sky_park = nullptr;
        day_sim.reset();
    }
    owned_object.reset();
    for (auto& coaster : coasters) {
        ASSERT(coaster->park == this);
        coaster.reset();
    }
    coasters.clear();
    selected_coaster_index = -1;
    named_objects.clear();
    scene_object_instances.clear();
    coaster_scene_object_instances.clear();
    change_list->clear();
    environment_path_value.clear();
    changes = ParkChange{};
    previous_changes = ParkChange{};
    environment->reset_to_defaults();
    background.reset();
    first_global_texture.reset();
    second_global_texture.reset();
    water.reset();
    background_scene_objects.clear();
    for (auto& retained : retained_objects) {
        retained.reset();
    }
    station_synchronizer.reset();
    for (auto& [path, prefab] : support_prefabs) {
        prefab.reset();
    }
    support_prefabs.clear();
    paths->release_entries();
}

namespace {
constexpr std::uint64_t ENVIRONMENT_STEP_TOTAL = 100;

constexpr std::uint64_t ENVIRONMENT_LOADED_STEP = 5;

constexpr std::uint64_t ENVIRONMENT_CREATED_STEP = 0x14;

constexpr std::uint64_t COASTERS_FROZEN_STEP = 0x32;

constexpr std::uint64_t TERRAIN_STEP_TOTAL = 2;

constexpr std::uint64_t TERRAIN_STEP = 1;

constexpr std::uint64_t COASTER_STEP = 1;

constexpr std::uint32_t ALL_CHANGES = 0xffffffff;
}

void Park::create_sun_light() {
    auto light = engine::make_default_light();
    light->diffuse_color = environment->sun_diffuse_color;
    light->specular_color = environment->sun_ambient_color;
    engine::Vector3<float> direction;
    engine::GraphTools::direction_from_angles(direction, engine::radians(environment->sun_elevation), engine::radians(environment->sun_azimuth));
    light->set_directional(direction);
    auto* const entity = new engine::LightEntity(light.get());
    sun_light.reset(entity);
    if (scene_attached) {
        engine::add_light(sun_light.get());
    }
}

void Park::create_sun(engine::JobState& job) {
    sun.reset(new engine::SunEntity());
    sun->set_angles(engine::radians(environment->sun_elevation), engine::radians(environment->sun_azimuth));
    engine::FilePath const path("base:data/textures/sun");
    load_sun_textures(sun.get(), job, path, 1189.1892f, 26.162163f);
}

void Park::create_moon(engine::JobState& job) {
    if (environment->moon_render == 0) {
        return;
    }
    auto* const created = new engine::MoonEntity();
    moon.reset(static_cast<engine::RefObject*>(created));
    {
        engine::FilePath const path("base:data/textures/moon/moon.png");
        load_moon_texture(created, job, path, 1170.2128f, 21.06383f);
    }
    auto const brightness = environment->moon_state;
    created->brightness = brightness > 0 ? std::fmin(brightness, 1.0f) : 0.0f;
    created->size = engine::radians(environment->moon_rotation);
    created->set_angles(engine::radians(environment->moon_elevation), engine::radians(environment->moon_azimuth));
}

void Park::create_terrain(engine::JobState& job) {
    if (terrain != nullptr) {
        ASSERT(terrain->owner_park == this);
        terrain->owner_park = nullptr;
        terrain.reset();
    }
    auto step = job.begin_progress_step(TERRAIN_STEP_TOTAL);
    step.set(TERRAIN_STEP, "Creating Terrain");
    terrain = std::make_unique<Terrain>(job);
    terrain->owner_park = this;
    step.set(TERRAIN_STEP, "Computing Terrain");
    terrain->compute(job, this);
}

void Park::freeze_coasters(engine::JobState& job) {
    auto const count = static_cast<std::int32_t>(coasters.size());
    auto step = job.begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(count)));
    if (count < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        step.set(COASTER_STEP, nullptr);
        ASSERT_VECTOR_INDEX(index, coasters.size());
        auto const coaster = coasters[index];
        if (!coaster->frozen) {
            coaster->add_changes(ALL_CHANGES);
            coaster->rebuild(nullptr);
            if (coaster->freeze_after_load) {
                coaster->freeze(job);
            }
            coaster->finish_freeze(job);
        }
    }
}

void Park::create_environment(engine::JobState& job, bool from_package) {
    auto step = job.begin_progress_step(ENVIRONMENT_STEP_TOTAL);
    step.set(ENVIRONMENT_LOADED_STEP, "Load Environment");
    if (environment_path().text.empty()) {
        engine::FilePath path("intern:data/environments/default/Default.nl2env");
        environment_path_value.assign_moved(path);
    }
    auto& flags = job.content();
    auto const previous_warning_flag = flags.errors_as_warnings;
    flags.errors_as_warnings = true;
    try {
        if (!environment->load(job, environment_path())) {
            environment->reset_to_defaults();
        }
    } catch (...) {
        flags.errors_as_warnings = previous_warning_flag;
        throw;
    }
    flags.errors_as_warnings = previous_warning_flag;
    step.set(ENVIRONMENT_LOADED_STEP, "Creating Environment");
    engine::PackedColor const clear_color{.channels = environment->fog_color};
    clear_color.linear_rgb_fractions(sky_color_fractions);
    create_sun_light();
    create_sun(job);
    create_moon(job);
    create_atmosphere(job);
    step.set(ENVIRONMENT_CREATED_STEP, nullptr);
    if (terrain != nullptr) {
        terrain->compute(job, this);
    } else if (from_package) {
        create_terrain(job);
    }
    step.set(COASTERS_FROZEN_STEP, "Freezing Coasters");
    freeze_coasters(job);
    step.set(ENVIRONMENT_CREATED_STEP, "Creating Background");
    recreate_background(job);
}

namespace {
constexpr std::uint8_t latest_month = 12;

constexpr std::uint8_t latest_day = 31;

constexpr std::uint8_t latest_hour = 23;

constexpr std::uint8_t latest_minute = 59;
}

void Park::apply_environment() {
    apply_date_override();
    prepare_for_play();
    if (day_sim != nullptr) {
        day_sim->fixed_date_and_time = true;
    }
    Main::instance()->redraw_requested = true;
    changes |= ParkChange::environment;
}

void Park::set_environment_path(engine::FilePath const& path) {
    if (path.text == environment_path().text) {
        return;
    }
    environment_path().assign(path);
    changes |= ParkChange::environment;
}

void Park::date_override(bool* enabled, std::array<std::uint8_t, 4>* date) const {
    *enabled = date_override_enabled;
    *date = override_date;
}

void Park::set_date_override(bool enabled, std::array<std::uint8_t, 4> const* date) {
    date_override_enabled = enabled;
    auto const month = (*date)[0] < latest_month ? (*date)[0] : latest_month;
    override_date[0] = month > 1 ? month : 1;
    auto const day = (*date)[1] < latest_day ? (*date)[1] : latest_day;
    override_date[1] = day > 1 ? day : 1;
    override_date[2] = (*date)[2] < latest_hour ? (*date)[2] : latest_hour;
    override_date[3] = (*date)[3] < latest_minute ? (*date)[3] : latest_minute;
}

void Park::weather_override(bool* enabled, float* rain, float* snow, float* wind, float* fog, float* cloud, float* overcast, float* thunder) const {
    *enabled = weather_override_enabled;
    *rain = override_rain;
    *snow = override_snow;
    *fog = override_fog;
    *wind = override_wind;
    *cloud = override_cloud;
    *overcast = override_overcast;
    *thunder = override_thunder;
}

void Park::set_weather_override(bool enabled, float rain, float snow, float wind, float fog, float cloud, float overcast, float thunder) {
    weather_override_enabled = enabled;
    override_rain = rain;
    override_snow = snow;
    override_fog = fog;
    override_wind = wind;
    override_cloud = cloud;
    override_overcast = overcast;
    override_thunder = thunder;
}

void Park::apply_date_override() {
    auto* const day_sim = this->day_sim.get();
    if (day_sim == nullptr) {
        return;
    }
    if (date_override_enabled) {
        day_sim->set_date({override_date[0], override_date[1], override_date[2], override_date[3]});
        return;
    }
    auto const* const environment = this->environment.get();
    day_sim->set_date({environment->month, environment->day, environment->hours, environment->minutes});
}

void Park::prepare_render(engine::RendererContext* context) {
    if (day_sim != nullptr) {
        day_sim->prepare_render(context);
    }
    if (owned_object != nullptr) {
        owned_object->prepare_render(context);
    }
    if (retained_objects[0] != nullptr) {
        static_cast<engine::DynamicCloudsObject*>(retained_objects[0].get())->upload_textures(context);
    }
}

void Park::prepare_for_play() {
    auto* const weather = this->weather.get();
    float overcast;
    float fog;
    float cloud;
    if (weather == nullptr) {
        auto const* const environment = this->environment.get();
        overcast = environment->overcast_intensity;
        fog = environment->fog_density;
        cloud = 0;
    } else {
        float rain;
        float snow;
        float wind_speed;
        float thunder;
        if (weather_override_enabled) {
            rain = override_rain;
            snow = override_snow;
            wind_speed = override_wind;
            overcast = override_overcast;
            fog = override_fog;
            cloud = override_cloud;
            thunder = override_thunder;
        } else {
            auto const* const environment = this->environment.get();
            rain = environment->rain_intensity;
            snow = environment->snow_intensity;
            wind_speed = environment->wind_speed;
            overcast = environment->overcast_intensity;
            fog = environment->fog_density;
            cloud = environment->dynamic_cloud_coverage;
            thunder = environment->thunder_intensity;
        }
        weather->set_rain_intensity_immediately(rain);
        weather->set_snow_intensity_immediately(snow);
        weather->set_wind_immediately(environment->wind_azimuth, wind_speed);
        weather->set_overcast_intensity_immediately(overcast);
        weather->set_fog_density_immediately(fog);
        weather->set_cloud_intensity_immediately(cloud);
        weather->set_thunder_intensity_immediately(thunder);
    }
    if (auto* const day_sim = this->day_sim.get(); day_sim != nullptr) {
        day_sim->overcast_intensity = overcast;
        day_sim->cloud_intensity = cloud;
        day_sim->fog_density = fog;
    }
}

namespace {
bool trace_object(engine::GameObject* object, std::int32_t mask, engine::Ray const* ray) {
    auto const mode = engine::SceneQueryMode::skip_non_solid | engine::SceneQueryMode::alpha_test_non_solid;
    return object->intersects_ray(static_cast<std::uint32_t>(mask), &mode, ray);
}
}

bool Park::name(std::string* text) {
    text->assign("world");
    return true;
}

bool Park::handle_message(void* received) {
    auto* const message = static_cast<engine::EntityMessage*>(received);
    if (message->type != engine::GameObjectMessageType::trace) {
        return Entity::handle_message(message);
    }
    auto const* const trace = static_cast<engine::EntityMessageSkyboxObjectTestSun const*>(message);
    engine::Ray const ray = {.origin = *trace->origin, .direction = *trace->direction};
    std::int32_t const mask = editor_instance != nullptr ? -3 : -1;
    if (background != nullptr && background->trace(mask, &ray)) {
        return true;
    }
    for (auto const& instance : background_scene_objects) {
        if (instance->has_moving_object == 0 && !has_flag(instance->flags, SceneObjectInstanceFlag::scene_entity)) {
            continue;
        }
        if (instance->game_object != nullptr && trace_object(instance->game_object.get(), mask, &ray)) {
            return true;
        }
    }
    if (trace->include_water != 0 && water != nullptr && trace_object(static_cast<engine::GameObject*>(water.get()), mask, &ray)) {
        return true;
    }
    return Entity::handle_message(message);
}

std::int64_t Park::find_pick_object_index(void* object) {
    FindObjectPickObjectIterator iterator;
    iterator.target = object;
    apply_visitor(PickVisitMode::single, &iterator);
    return iterator.found_index;
}

void* Park::pick_object_at_index(std::int64_t index) {
    QueryObjectAtIndexPickObjectIterator iterator;
    iterator.index = index;
    apply_visitor(PickVisitMode::single, &iterator);
    return iterator.found;
}

engine::ErrorObjectReference Park::read_chunks(engine::JobState& job, engine::File* file, NoLimits2ParkFile* park_file, bool coasters_only,
                                               bool from_package) {
    VersionNumber current_version{};
    if (!current_version.parse(version_text)) {
        engine::throw_runtime_exception("Cannot decode version string");
    }
    auto const& file_version = park_file->version;
    if (file_version.is_newer_than(current_version)) {
        std::array<char, 0x400> message;
        auto const text = file_version.text();
        std::snprintf(message.data(), message.size(),
                      "Unsupported file version. This file may require a newer application version (at least %s) to load properly.", text.c_str());
        return engine::created_error<engine::ChunkedFileInvalidFileFormatError>(message.data());
    }
    ParkChunkReader reader{*this, job, file, *park_file, coasters_only, from_package, current_version};
    reader.read_info();
    if (auto error = reader.read_coasters(); error != nullptr) {
        return error;
    }
    reader.read_terrain();
    reader.read_paths();
    if (auto error = reader.read_scenery(); error != nullptr) {
        return error;
    }
    reader.finish_park();
    return {};
}

void Park::insert_scene_object_instance(std::int32_t index, SceneObjectInstance* instance) {
    scene_object_instances.insert(scene_object_instances.begin() + index, engine::IntrusivePointer<SceneObjectInstance>::retained(instance));
    if (scene_attached) {
        instance->add_to_scene();
    }
    if (instance != nullptr) {
        instance->flags |= SceneObjectInstanceFlag::pending;
        changes |= ParkChange::scene_object_instances;
    }
}

void Park::remove_scene_object_instance(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, scene_object_instances.size());
    auto* const instance = scene_object_instances[position].get();
    instance->remove_from_scene();
    if (instance != nullptr) {
        instance->flags |= SceneObjectInstanceFlag::pending;
        changes |= ParkChange::scene_object_instances;
    }
    auto const removed = std::move(scene_object_instances[position]);
    scene_object_instances.erase(scene_object_instances.begin() + position);
}

void Park::add_coaster_scene_object_instance(SceneObjectInstance* instance) {
    if (instance == nullptr) {
        return;
    }
    coaster_scene_object_instances.push_back(engine::IntrusivePointer<SceneObjectInstance>::retained(instance));
    if (scene_attached) {
        instance->add_to_scene();
    }
}

engine::FilePath const& Park::file_path() const {
    return file_path_value;
}

engine::FilePath const& Park::park_file() const {
    return park_file_value;
}

void Park::set_base_directory(engine::FilePath const& path) {
    file_path_value.assign(path);
}

void Park::set_park_file(engine::FilePath const& path) {
    park_file_value.assign(path);
}

void Park::detach_from_scene() {
    if (!scene_attached) {
        return;
    }
    scene_attached = false;
    for (auto const& instance : scene_object_instances) {
        instance->remove_from_scene();
    }
    for (auto const& instance : coaster_scene_object_instances) {
        instance->remove_from_scene();
    }
    if (terrain != nullptr) {
        terrain->remove_tiles_from_octree();
    }
    if (sun_light != nullptr) {
        engine::remove_light(sun_light.get());
    }
    remove_global_texture(SECOND_GLOBAL_TEXTURE_SLOT, second_global_texture);
    remove_global_texture(FIRST_GLOBAL_TEXTURE_SLOT, first_global_texture);
}

void Park::attach_to_scene() {
    if (scene_attached) {
        return;
    }
    scene_attached = true;
    if (first_global_texture != nullptr) {
        engine::set_global_texture(FIRST_GLOBAL_TEXTURE_SLOT, first_global_texture);
    }
    if (second_global_texture != nullptr) {
        engine::set_global_texture(SECOND_GLOBAL_TEXTURE_SLOT, second_global_texture);
    }
    if (sun_light != nullptr) {
        engine::add_light(sun_light.get());
    }
    if (terrain != nullptr) {
        terrain->add_tiles_to_octree();
    }
    for (auto const& instance : coaster_scene_object_instances) {
        instance->add_to_scene();
    }
    for (auto const& instance : scene_object_instances) {
        instance->add_to_scene();
    }
}

bool Park::exchange_state_flag(bool enabled) {
    auto const previous = changes_enabled;
    changes_enabled = enabled;
    return previous;
}

void Park::add_changed_terrain_rect(engine::gui::Rect const* region) {
    if (region == nullptr) {
        if (terrain != nullptr) {
            changed_terrain_rect = {.x = 0, .y = 0, .width = terrain->vertex_count_x, .height = terrain->vertex_count_z};
        }
        changes |= ParkChange::terrain_rect;
        return;
    }
    if (region->width == 0 || region->height == 0) {
        return;
    }
    if (changed_terrain_rect.width != 0) {
        changed_terrain_rect = region->united(changed_terrain_rect);
    } else {
        changed_terrain_rect = *region;
    }
    changes |= ParkChange::terrain_rect;
}

void Park::update_changes(NLCommand* command) {
    auto const state_changed = rebuild(command);
    if (state_changed) {
        if (changes_enabled) {
            changes_pending = false;
            notify(0);
            return;
        }
        changes_pending = true;
        return;
    }
    if (changes_enabled && changes_pending) {
        changes_pending = false;
        notify(0);
    }
}

namespace {
template <typename Vector>
auto const& checked_element(Vector const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}

struct Walk {
    PickObjectIterator* visitor;
    PickVisitMode mode;
    bool numbered;
    std::int64_t counter;

    std::int64_t index() const {
        return numbered ? counter : -1;
    }

    bool visit_single(void* object) {
        visitor->visit(object, index(), 0);
        if (visitor->finished) {
            return true;
        }
        ++counter;
        return false;
    }

    bool visit_counted(PickObject* object) {
        auto const count = object->pick_count();
        if (count == 0) {
            return false;
        }
        auto const at = index();
        if (mode != PickVisitMode::single) {
            for (std::uint64_t sub = 0; sub != count; ++sub) {
                visitor->visit(object, at, sub);
                if (visitor->finished) {
                    return true;
                }
            }
        } else {
            visitor->visit(object, at, 0);
            if (visitor->finished) {
                return true;
            }
        }
        ++counter;
        return false;
    }

    bool visit_single_if_set(void* object) {
        return object != nullptr && visit_single(object);
    }

    bool visit_counted_if_set(PickObject* object) {
        return object != nullptr && visit_counted(object);
    }

    bool walk_vertices(CustomTrack* track) {
        auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_total < 1) {
            return false;
        }
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
        for (std::uint64_t position = 0; position != total; ++position) {
            if (visit_single_if_set(checked_vertex(track->vertices, position))) {
                return true;
            }
        }
        return false;
    }

    bool walk_custom_track(CustomTrack* track) {
        if (visit_single_if_set(track->start_roll_point.get())) {
            return true;
        }
        if (visit_single_if_set(track->end_roll_point.get())) {
            return true;
        }
        if (visit_counted(track->pick_object.get())) {
            return true;
        }
        if (walk_vertices(track)) {
            return true;
        }
        auto const point_total = static_cast<std::int32_t>(track->track_points.size());
        for (std::int32_t position = 0; position < point_total; ++position) {
            if (visit_counted_if_set(track->track_point(position))) {
                return true;
            }
        }
        return false;
    }

    bool walk_custom_tracks(NLCoaster* coaster) {
        auto const& tracks = coaster->custom_tracks;
        auto const track_total = static_cast<std::int32_t>(tracks.size());
        if (track_total < 1) {
            return false;
        }
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
        for (std::uint64_t position = 0; position != total; ++position) {
            if (walk_custom_track(checked_element(tracks, position).get())) {
                return true;
            }
        }
        return false;
    }

    bool walk_special_tracks(NLCoaster* coaster) {
        auto const& tracks = coaster->special_tracks;
        auto const track_total = static_cast<std::int32_t>(tracks.size());
        if (track_total < 1) {
            return false;
        }
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
        for (std::uint64_t position = 0; position != total; ++position) {
            auto* const track = checked_element(tracks, position).get();
            if (visit_counted(track->pick_object.get())) {
                return true;
            }
        }
        return false;
    }

    bool walk_supports(NLCoaster* coaster) {
        auto* const supports = coaster->supports.get();
        if (visit_counted_if_set(supports->free_nodes_pick_object.get())) {
            return true;
        }
        if (visit_counted_if_set(supports->beams_pick_object.get())) {
            return true;
        }
        if (visit_counted_if_set(supports->footer_nodes_pick_object.get())) {
            return true;
        }
        auto const& pick_objects = supports->pick_objects;
        for (std::uint64_t position = 0; position != pick_objects.size(); ++position) {
            ASSERT_VECTOR_INDEX(position, pick_objects.size());
            if (visit_counted_if_set(static_cast<PickObject*>(pick_objects[position].get()))) {
                return true;
            }
        }
        return false;
    }

    bool walk_coaster(NLCoaster* coaster) {
        return walk_custom_tracks(coaster) || walk_special_tracks(coaster) || walk_supports(coaster);
    }
};
}

void Park::apply_visitor(PickVisitMode mode, PickObjectIterator* visitor) {
    if (visitor->finished) {
        return;
    }
    auto const scene_objects_enabled = visitor->scene_objects_enabled();
    auto const coasters_enabled = visitor->coasters_enabled();
    auto const numbering_enabled = visitor->numbering_enabled();
    auto* const restricted_coaster = visitor->restricted_coaster();
    Walk walk = {.visitor = visitor,
                 .mode = mode,
                 .numbered = scene_objects_enabled && coasters_enabled && numbering_enabled && restricted_coaster == nullptr,
                 .counter = 0};
    if (scene_objects_enabled) {
        for (auto const& instance : scene_object_instances) {
            if (walk.visit_single_if_set(instance.get())) {
                return;
            }
        }
    }
    if (!coasters_enabled) {
        return;
    }
    auto const coaster_total = static_cast<std::int32_t>(coasters.size());
    if (coaster_total < 1) {
        return;
    }
    for (std::int64_t position = 0; position < coaster_total; ++position) {
        auto const coaster = checked_element(coasters, static_cast<std::uint64_t>(position));
        auto const stopped = (restricted_coaster == nullptr || restricted_coaster == coaster.get()) && walk.walk_coaster(coaster.get());
        if (stopped) {
            return;
        }
    }
}

namespace {
constexpr std::uint32_t CURRENT_VERSION_WORD = version_code;

VersionNumber saved_version() {
    return {.major_version = static_cast<std::uint8_t>(CURRENT_VERSION_WORD >> 24),
            .minor_version = static_cast<std::uint8_t>(CURRENT_VERSION_WORD >> 16),
            .revision = static_cast<std::uint8_t>(CURRENT_VERSION_WORD >> 8),
            .build = 0};
}

constexpr std::int32_t MAXIMUM_TERRAIN_LAYERS = 8;

constexpr std::uint8_t SCENE_OBJECT_LOAD_FLAG_SHIFT = 2;

constexpr std::uint64_t MAXIMUM_USER_TEXTURES = 16;

engine::FilePath const* user_texture_path(SceneObjectInstance const& instance, std::uint32_t index) {
    if (index > MAXIMUM_USER_TEXTURES - 1) {
        return nullptr;
    }
    auto const* const slots = instance.user_texture_slots.get();
    if (slots == nullptr) {
        return nullptr;
    }
    auto const& path = (*slots)[index].path;
    return path.text.empty() ? nullptr : &path;
}

NLCoaster* coaster_at(Park& park, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, park.coasters.size());
    return park.coasters[index].get();
}
}

struct ParkChunkWriter {
    Park& park;
    engine::JobState& job;
    NoLimits2ParkFile& park_file;
    engine::FilePath directory;

    ParkChunkWriter(Park& writing_park, engine::JobState& writing_job, engine::FilePath const& path, NoLimits2ParkFile& writing_park_file)
        : park(writing_park), job(writing_job), park_file(writing_park_file), directory(path) {
        directory.reduce_to_directory();
    }

    void write_info(bool collect_packs, engine::FilePath const& path);
    void write_used_packs();
    void write_overlays();
    void write_coasters();
    void write_coaster(NLCoaster& coaster);
    void write_custom_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_custom_track(CustomTrack& track, NoLimits2CoasterChunk& coaster_chunk, NoLimits2CustomTrackChunk& track_chunk);
    void write_track_points(CustomTrack& track, NoLimits2CoasterChunk& coaster_chunk, NoLimits2CustomTrackChunk& track_chunk);
    void write_rail_node(SupportTrackPoint& point, NoLimits2CoasterChunk& coaster_chunk, NoLimits2CustomTrackChunk& track_chunk);
    void write_special_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_special_track(NLCoaster& coaster, NLSpecialTrack& special_track, NoLimits2SpecialTrackChunk& track_chunk);
    void write_connections(NLCoaster& coaster, std::vector<SpecialTrackConnection> const& connections, std::vector<std::uint32_t>& indices);
    void write_transfer_table(TransferTableSpecialTrack& transfer_table, NoLimits2SpecialTrackChunk& track_chunk);
    void write_trains(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_car_setup(NoLimits2IndividualCarSetupChunk& setup_chunk, CarSetup const& setup);
    void write_style_options(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_file_scripts(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_scripts(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_supports(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void write_free_nodes(Supports& supports, NoLimits2SupportsChunk& supports_chunk);
    void write_footer_nodes(Supports& supports, NoLimits2SupportsChunk& supports_chunk);
    void write_beams(Supports& supports, NoLimits2SupportsChunk& supports_chunk);
    void write_terrain();
    void write_terrain_layer(TerrainLayerValues const& source, TerrainLayerChunkData& target);
    void write_terrain_extra_layer_data(TerrainLayerValues const& source, std::uint32_t layer_index, NoLimits2TerrainChunk& chunk);
    void write_terrain_user_layer_data(Terrain const& terrain, std::uint32_t layer_index, NoLimits2TerrainChunk& chunk);
    void write_scenery();
    void write_scene_object_instance(NoLimits2SceneryChunk& scenery, std::vector<NLSceneObject*> const& objects, std::size_t index);
    void write_instance_script_parameters(NoLimits2SceneryChunk& scenery, SceneObjectInstance& instance, NLSceneObject& fields,
                                          std::size_t index);
    void write_paths();

private:
    template <typename Chunk>
    static Chunk* append_chunk(std::vector<std::unique_ptr<ChunkedFileChunk>>& chunks, ChunkClass chunk_class) {
        return static_cast<Chunk*>(chunks.emplace_back(NoLimits2ParkFile::create_chunk(chunk_class)).get());
    }

    template <typename Chunk>
    static Chunk& install_new_chunk(std::unique_ptr<ChunkedFileChunk>& owner, ChunkClass chunk_class) {
        owner = NoLimits2ParkFile::create_chunk(chunk_class);
        return as_chunk<Chunk>(owner);
    }
};

void ParkChunkWriter::write_info(bool collect_packs, engine::FilePath const& path) {
    if (park_file.info == nullptr) {
        park_file.info = std::make_unique<NoLimits2InfoChunk>();
    }
    auto& info = as_chunk<NoLimits2InfoChunk>(park_file.info);
    info.version = saved_version();
    legacy_park_first_threshold() = 0;
    legacy_park_second_threshold = 0;
    info.author = park.author;
    info.description = park.description;
    directory.relative_path_via_original(park.preview_image(), info.preview_image);
    directory.relative_path_via_original(park.environment_path(), info.environment);
    info.selected_coaster_index = park.selected_coaster_index;
    info.date_override_enabled = park.date_override_enabled;
    info.override_month = park.override_date[0];
    info.override_day = park.override_date[1];
    info.override_hour = park.override_date[2];
    info.override_minute = park.override_date[3];
    info.initial_position_enabled = park.initial_position_enabled;
    info.initial_position = park.initial_position;
    info.initial_yaw = park.initial_yaw;
    info.initial_pitch = park.initial_pitch;
    info.initial_view = static_cast<std::uint32_t>(park.initial_view);
    info.weather_override_enabled = park.weather_override_enabled;
    info.override_rain = park.override_rain;
    info.override_snow = park.override_snow;
    info.override_wind = park.override_wind;
    info.override_fog = park.override_fog;
    info.override_cloud = park.override_cloud;
    info.override_overcast = park.override_overcast;
    info.override_thunder = park.override_thunder;
    info.loading_panel_at_bottom = park.loading_panel_type == LoadingPanelPosition::bottom;
    info.reserved = 0;
    if (collect_packs) {
        park.collect_used_packs(job, directory, path);
    }
}

void ParkChunkWriter::write_used_packs() {
    park_file.used_packs = std::make_unique<NoLimits2UsedPacksChunk>();
    auto& used_packs = as_chunk<NoLimits2UsedPacksChunk>(park_file.used_packs);
    auto* const changes = park.change_list.get();
    if (&used_packs.packs != changes) {
        used_packs.packs = *changes;
    }
}

void ParkChunkWriter::write_overlays() {
    for (std::size_t index = 0; index != park.overlays.size(); ++index) {
        auto const& overlay = park.overlays[index];
        auto& created = as_chunk<NoLimits2OverlayChunk>(park_file.overlays.emplace_back(std::make_unique<NoLimits2OverlayChunk>()));
        created.view_index = static_cast<std::uint8_t>(index);
        created.center = overlay.center;
        created.size = overlay.size;
        created.rotation = overlay.rotation;
        created.transparency = overlay.transparency;
        directory.relative_path_via_original(overlay.image, created.image);
    }
}

void ParkChunkWriter::write_coasters() {
    auto const count = static_cast<std::uint32_t>(park.coasters.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        auto retained = engine::IntrusivePointer<NLCoaster>::retained(coaster_at(park, index));
        write_coaster(*retained.get());
    }
}

void ParkChunkWriter::write_coaster(NLCoaster& coaster) {
    auto created = std::make_unique<NoLimits2CoasterChunk>();
    auto& chunk = *created;
    chunk.reserved = 0;
    chunk.frozen = coaster.frozen;
    chunk.hide_wireframe = coaster.hide_wireframe;
    chunk.style_id = static_cast<std::uint32_t>(coaster.style->style_id);
    chunk.name = coaster.name();
    chunk.style = coaster.style_name();
    auto& settings = coaster.style_settings;
    chunk.style_settings.assign(settings);
    chunk.operating_mode = static_cast<std::uint8_t>(coaster.operating_mode);
    chunk.friction_model_type = static_cast<std::uint8_t>(coaster.friction_model_type);
    chunk.heartline_offset_source = static_cast<std::uint8_t>(coaster.heartline_offset_source);
    chunk.custom_heartline_offset = coaster.custom_heartline_offset;
    chunk.cars_per_train = coaster.train_setup().cars_per_train;
    auto& extra = install_new_chunk<NoLimits2CoasterExtraDataChunk>(chunk.extra_data, ChunkClass::extra_data);
    extra.nylon_color = {.channels = settings.nylon_color};
    extra.floor_color = {.channels = settings.floor_color};
    extra.second_accent_color = {.channels = settings.second_accent_color};
    extra.second_wheel_color = {.channels = settings.second_wheel_color};
    extra.has_second_accent_color = coaster.style->train_shape.has_second_accent_color;
    extra.has_second_wheel_color = coaster.style->train_shape.has_second_wheel_color;
    extra.four_dimensional_center = static_cast<float>(coaster.four_dimensional_center);
    extra.default_four_dimensional_parameter = static_cast<float>(coaster.default_four_dimensional_parameter);
    extra.mute_trains_roll = coaster.mute_trains_roll;
    extra.harness_sound = coaster.harness_sound;
    auto& friction = install_new_chunk<NoLimits2CustomFrictionChunk>(chunk.custom_friction, ChunkClass::custom_friction);
    friction.constant = coaster.custom_friction_constant;
    friction.quadratic = coaster.custom_friction_quadratic;
    park_file.coasters.push_back(std::move(created));
    write_custom_tracks(coaster, chunk);
    write_special_tracks(coaster, chunk);
    write_trains(coaster, chunk);
    write_style_options(coaster, chunk);
    write_file_scripts(coaster, chunk);
    write_scripts(coaster, chunk);
    write_supports(coaster, chunk);
}

void ParkChunkWriter::write_custom_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    auto const count = static_cast<std::uint32_t>(coaster.custom_tracks.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::int32_t index = 0; static_cast<std::uint32_t>(index) != count; ++index) {
        auto* const created = append_chunk<NoLimits2CustomTrackChunk>(chunk.custom_tracks, ChunkClass::custom_track);
        auto& track = *coaster.custom_track_at(index);
        write_custom_track(track, chunk, *created);
    }
}

void ParkChunkWriter::write_custom_track(CustomTrack& track, NoLimits2CoasterChunk& coaster_chunk, NoLimits2CustomTrackChunk& track_chunk) {
    track_chunk.closed_circuit = track.closed_circuit;
    track_chunk.start_roll_angle_in_degrees = track.start_roll_point->angle_in_degrees;
    track_chunk.start_roll_vertical = track.start_roll_point->vertical;
    track_chunk.end_roll_angle_in_degrees = track.end_roll_point->angle_in_degrees;
    track_chunk.end_roll_vertical = track.end_roll_point->vertical;
    auto& part = track.segment_section_part();
    auto& segment = install_new_chunk<NoLimits2SegmentChunk>(track_chunk.segment, ChunkClass::segment);
    segment.settings = part.segment.settings;
    auto& section = install_new_chunk<NoLimits2SectionChunk>(track_chunk.section, ChunkClass::section);
    section.assign_section(part.section);
    auto const vertex_count = static_cast<std::int32_t>(track.vertices.size());
    track_chunk.vertices.reserve(static_cast<std::size_t>(vertex_count));
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        auto const& vertex = *track.vertex(index);
        track_chunk.vertices.push_back({.position = {.x = vertex.position.x, .y = vertex.position.y, .z = vertex.position.z, .w = vertex.weight},
                                        .locked = vertex.locked,
                                        .strict = vertex.strict});
    }
    write_track_points(track, coaster_chunk, track_chunk);
}

void ParkChunkWriter::write_track_points(CustomTrack& track, NoLimits2CoasterChunk& coaster_chunk, NoLimits2CustomTrackChunk& track_chunk) {
    auto const count = static_cast<std::int32_t>(track.track_points.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const point = track.track_point(index);
        if (auto* const roll = point->as_roll_point()) {
            auto* const created = append_chunk<NoLimits2RollPointChunk>(track_chunk.roll_point_chunks, ChunkClass::roll_point);
            created->position = roll->vertex_span_position;
            created->angle_in_degrees = roll->angle_in_degrees;
            created->vertical = roll->vertical;
            created->strict = roll->strict;
            continue;
        }
        if (auto* const separator = point->as_separator_point()) {
            auto* const created = append_chunk<NoLimits2SeparatorPointChunk>(track_chunk.separator_chunks, ChunkClass::separator_point);
            created->position = separator->vertex_span_position;
            auto& segment = install_new_chunk<NoLimits2SegmentChunk>(created->segment, ChunkClass::segment);
            segment.settings = separator->segment.settings;
            if (auto* const section_separator = point->as_section_separator_point()) {
                auto& section = install_new_chunk<NoLimits2SectionChunk>(created->section, ChunkClass::section);
                section.assign_section(section_separator->section);
            }
            continue;
        }
        if (auto* const four_dimensional = point->as_four_dimensional_parameter_point()) {
            auto* const created = append_chunk<NoLimits2FourDParameterPointChunk>(track_chunk.four_d_parameter_chunks, ChunkClass::four_d_parameter_point);
            created->position = four_dimensional->vertex_span_position;
            created->parameter = four_dimensional->parameter;
            continue;
        }
        if (auto* const trigger = point->as_track_trigger_point()) {
            auto* const created = append_chunk<NoLimits2TrackTriggerPointChunk>(track_chunk.track_trigger_chunks, ChunkClass::track_trigger_point);
            created->position = trigger->vertex_span_position;
            created->name = trigger->trigger->name();
            created->trigger_type = static_cast<std::uint32_t>(trigger->trigger_type);
            continue;
        }
        if (auto* const support = point->as_support_track_point()) {
            write_rail_node(*support, coaster_chunk, track_chunk);
        }
    }
}

void ParkChunkWriter::write_rail_node(SupportTrackPoint& point, NoLimits2CoasterChunk& coaster_chunk, NoLimits2CustomTrackChunk& track_chunk) {
    auto* const created = append_chunk<NoLimits2SupportRailNodePointChunk>(track_chunk.support_rail_node_chunks, ChunkClass::support_rail_node_point);
    auto& connector = *point.rail_connector;
    created->position = point.vertex_span_position;
    created->prefab_type = static_cast<std::uint32_t>(connector.kind);
    created->flags = static_cast<std::uint32_t>(connector.flags);
    created->color.channels = static_cast<std::uint32_t>(connector.color_index);
    created->size = connector.size;
    if (connector.kind == 1 && !connector.path().text.empty()) {
        if (coaster_chunk.supports == nullptr) {
            coaster_chunk.supports = NoLimits2ParkFile::create_chunk(ChunkClass::supports);
        }
        auto& supports = as_chunk<NoLimits2SupportsChunk>(coaster_chunk.supports);
        if (supports.prefab_table == nullptr) {
            supports.prefab_table = NoLimits2ParkFile::create_chunk(ChunkClass::prefab_table);
        }
        created->one_based_prefab_index = as_chunk<NoLimits2SupportsPrefabTableChunk>(supports.prefab_table).add_prefab(connector.path()) + 1;
    }
    created->prefab_parameters = connector.parameters;
}

void ParkChunkWriter::write_special_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    auto const count = static_cast<std::uint32_t>(coaster.special_tracks.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        auto* const created = append_chunk<NoLimits2SpecialTrackChunk>(chunk.special_tracks, ChunkClass::special_track);
        ASSERT_VECTOR_INDEX(index, coaster.special_tracks.size());
        write_special_track(coaster, *coaster.special_tracks[index], *created);
    }
}

void ParkChunkWriter::write_special_track(NLCoaster& coaster, NLSpecialTrack& special_track, NoLimits2SpecialTrackChunk& track_chunk) {
    track_chunk.name = special_track.name();
    track_chunk.special_track_type = static_cast<std::uint32_t>(special_track.special_track_type());
    track_chunk.placement_position = special_track.placement_position;
    track_chunk.placement_rotation = special_track.placement_rotation;
    track_chunk.switch_time = special_track.switch_time;
    track_chunk.locked = special_track.locked;
    write_connections(coaster, special_track.previous_connections, track_chunk.socket_connections);
    write_connections(coaster, special_track.next_connections, track_chunk.plug_connections);
    if (auto* const transfer_table = const_cast<TransferTableSpecialTrack*>(special_track.as_transfer_table_special_track())) {
        write_transfer_table(*transfer_table, track_chunk);
    }
    if (auto* const switch_track = special_track.as_switch_track()) {
        auto& switch_chunk = install_new_chunk<NoLimits2SwitchTrackChunk>(track_chunk.switch_track, ChunkClass::switch_track);
        switch_chunk.default_track_index = static_cast<std::uint32_t>(switch_track->default_track);
        switch_chunk.mirrored = static_cast<std::uint8_t>(switch_track->mirrored);
        switch_chunk.motion = static_cast<std::uint8_t>(switch_track->motion);
        switch_chunk.display_structure = switch_track->display_structure;
    }
    auto const branch_count = static_cast<std::int32_t>(special_track.branch_tracks.size());
    for (std::int32_t index = 0; index < branch_count; ++index) {
        auto* const created = append_chunk<NoLimits2SegmentChunk>(track_chunk.branch_segment_chunks, ChunkClass::segment);
        auto const position = static_cast<std::size_t>(index);
        ASSERT_VECTOR_INDEX(position, special_track.branch_tracks.size());
        created->settings = special_track.branch_tracks[position]->segment_section_part().segment.settings;
    }
}

void ParkChunkWriter::write_connections(NLCoaster& coaster, std::vector<SpecialTrackConnection> const& connections, std::vector<std::uint32_t>& indices) {
    auto const count = static_cast<std::uint32_t>(connections.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        ASSERT_VECTOR_INDEX(index, connections.size());
        auto const* const track = connections[index].track;
        indices.push_back(track == nullptr ? 0 : static_cast<std::uint32_t>(coaster.index_of_custom_track(track) + 1));
    }
}

void ParkChunkWriter::write_transfer_table(TransferTableSpecialTrack& transfer_table, NoLimits2SpecialTrackChunk& track_chunk) {
    auto const table_length = transfer_table.table_length;
    auto const lane_spacing = transfer_table.lane_spacing;
    auto const display_structure = transfer_table.display_structure;
    NoLimits2SectionChunk* section = nullptr;
    if (transfer_table.transfer_mode == SpecialTrackType::tilt_track) {
        auto const wait_before_drop = transfer_table.wait_before_drop;
        auto const wait_after_drop = transfer_table.wait_after_drop;
        auto const drop_angle = transfer_table.drop_angle;
        auto& tilt = install_new_chunk<NoLimits2TiltTrackChunk>(track_chunk.tilt_track, ChunkClass::tilt_track);
        tilt.drop_angle = drop_angle;
        tilt.table_length = table_length;
        tilt.wait_before_drop = static_cast<float>(wait_before_drop);
        tilt.wait_after_drop = static_cast<float>(wait_after_drop);
        tilt.display_structure = display_structure;
        section = &install_new_chunk<NoLimits2SectionChunk>(tilt.section, ChunkClass::section);
    } else {
        auto const configured_entry_state = transfer_table.configured_entry_state;
        auto& table = install_new_chunk<NoLimits2TransferTableChunk>(track_chunk.transfer_table, ChunkClass::transfer_table);
        table.table_length = table_length;
        table.lane_spacing = lane_spacing;
        table.default_track_index = static_cast<std::uint32_t>(configured_entry_state);
        table.display_structure = display_structure;
        table.reserved = false;
        section = &install_new_chunk<NoLimits2SectionChunk>(table.section, ChunkClass::section);
    }
    section->settings = transfer_table.first_branch_section().settings;
    section->settings.station_id = static_cast<std::uint32_t>(transfer_table.first_branch_section().station_id.value);
}

void ParkChunkWriter::write_trains(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    auto& train_setup = coaster.train_setup();
    auto const train_count = train_setup.train_count;
    for (std::size_t index = 0; index != train_count; ++index) {
        auto* const created = append_chunk<NoLimits2TrainChunk>(chunk.trains, ChunkClass::train);
        auto& slot = train_setup.trains[index];
        if (slot.train_setup.has_setup()) {
            write_car_setup(install_new_chunk<NoLimits2IndividualCarSetupChunk>(created->individual_car_setup, ChunkClass::individual_car_setup),
                            slot.train_setup);
        }
        created->backwards = slot.backwards;
        created->removed = slot.removed_from_track;
        created->name = slot.name;
        auto const cars_per_train = train_setup.cars_per_train;
        created->car_count = cars_per_train;
        auto const first_car = static_cast<std::uint32_t>(!coaster.style->train_shape.has_zero_car);
        if (first_car <= cars_per_train) {
            for (std::uint64_t car_index = first_car; car_index != static_cast<std::uint64_t>(cars_per_train) + 1; ++car_index) {
                auto* const car = append_chunk<NoLimits2CarChunk>(created->car_chunks, ChunkClass::car);
                car->car_index = static_cast<std::uint32_t>(car_index);
                auto const& car_setup = slot.cars[car_index];
                if (car_setup.has_setup()) {
                    write_car_setup(install_new_chunk<NoLimits2IndividualCarSetupChunk>(car->individual_car_setup, ChunkClass::individual_car_setup),
                                    car_setup);
                }
            }
        }
    }
}

void ParkChunkWriter::write_car_setup(NoLimits2IndividualCarSetupChunk& setup_chunk, CarSetup const& setup) {
    setup_chunk.path.assign(setup.path);
    setup_chunk.entries.assign(setup.entries.begin(), setup.entries.end());
    setup_chunk.colors = setup.colors;
    for (auto& entry : setup_chunk.entries) {
        directory.relative_path_via_original(entry.path, entry.path);
    }
    setup_chunk.attach_extended();
}

void ParkChunkWriter::write_style_options(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    for (auto const& option : coaster.style_option_names) {
        auto* const created = append_chunk<NoLimits2StyleOptionChunk>(chunk.style_options, ChunkClass::style_option);
        created->option = option;
    }
}

void ParkChunkWriter::write_file_scripts(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    auto const& script_files = coaster.script_collection.script_files;
    if (script_files.empty()) {
        return;
    }
    auto& file_scripts = install_new_chunk<NoLimits2FileScriptsChunk>(chunk.file_scripts, ChunkClass::file_scripts);
    auto const count = script_files.size();
    file_scripts.scripts.resize(count);
    for (std::size_t index = 0; index != count; ++index) {
        directory.relative_path_via_original(script_files[index], file_scripts.scripts[index]);
    }
}

void ParkChunkWriter::write_scripts(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    for (auto const& script : coaster.script_collection.scripts) {
        auto* const created = append_chunk<NoLimits2ScriptChunk>(chunk.scripts, ChunkClass::script);
        auto& settings = created->script;
        settings.description = script.description;
        settings.preview_path.assign(script.preview_path);
        settings.class_path.assign(script.class_path);
        settings.class_name = script.class_name;
        settings.resources = script.resources;
        settings.shared_vm = script.shared_vm;
        directory.relative_path_via_original(script.class_path, settings.class_path);
        directory.relative_path_via_original(script.preview_path, settings.preview_path);
        for (auto& parameter : settings.resources) {
            directory.relative_path_via_original(parameter.second, parameter.second);
        }
    }
}

void ParkChunkWriter::write_supports(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    auto& supports = *coaster.supports;
    if (chunk.supports == nullptr) {
        chunk.supports = NoLimits2ParkFile::create_chunk(ChunkClass::supports);
    }
    auto& supports_chunk = as_chunk<NoLimits2SupportsChunk>(chunk.supports);
    write_free_nodes(supports, supports_chunk);
    write_footer_nodes(supports, supports_chunk);
    write_beams(supports, supports_chunk);
}

void ParkChunkWriter::write_free_nodes(Supports& supports, NoLimits2SupportsChunk& supports_chunk) {
    auto const count = static_cast<std::uint32_t>(supports.free_nodes.size());
    if (count == 0) {
        return;
    }
    auto& nodes_chunk = install_new_chunk<NoLimits2FreeNodesChunk>(supports_chunk.free_nodes, ChunkClass::free_nodes);
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        ASSERT_VECTOR_INDEX(index, supports.free_nodes.size());
        auto const& node = *supports.free_nodes[index];
        nodes_chunk.nodes.push_back({.position = node.free_position, .flags = static_cast<std::uint32_t>(node.flags)});
    }
}

void ParkChunkWriter::write_footer_nodes(Supports& supports, NoLimits2SupportsChunk& supports_chunk) {
    auto const count = static_cast<std::uint32_t>(supports.footer_nodes.size());
    if (count == 0) {
        return;
    }
    auto& nodes_chunk = install_new_chunk<NoLimits2FooterNodesChunk>(supports_chunk.footer_nodes, ChunkClass::footer_nodes);
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        ASSERT_VECTOR_INDEX(index, supports.footer_nodes.size());
        auto const& node = *supports.footer_nodes[index];
        nodes_chunk.nodes.push_back({.position = node.footer_position,
                                     .rotation = node.rotation,
                                     .height_offset = node.height_offset,
                                     .base_type = static_cast<std::uint32_t>(node.footer_type),
                                     .connection_type = static_cast<std::uint32_t>(node.connection_style),
                                     .flags = static_cast<std::uint32_t>(node.flags),
                                     .color = {static_cast<std::uint32_t>(node.color_index)}});
    }
}

void ParkChunkWriter::write_beams(Supports& supports, NoLimits2SupportsChunk& supports_chunk) {
    auto const count = static_cast<std::uint32_t>(supports.beams.size());
    if (count == 0) {
        return;
    }
    std::vector<BeamMarker> markers;
    auto& beams_chunk = install_new_chunk<NoLimits2BeamChunk>(supports_chunk.beams, ChunkClass::beams);
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        ASSERT_VECTOR_INDEX(index, supports.beams.size());
        auto const& beam = *supports.beams[index];
        auto const start = BeamNode::from_handle(supports.to_handle(beam.start_node));
        auto const end = BeamNode::from_handle(supports.to_handle(beam.end_node));
        auto const marker_count = static_cast<std::uint32_t>(beam.beam_nodes.size());
        markers.resize(marker_count);
        if (static_cast<std::int32_t>(marker_count) >= 1) {
            for (std::size_t marker_index = 0; marker_index != marker_count; ++marker_index) {
                auto const& marker_node = *beam.beam_nodes[marker_index];
                markers[marker_index].position = marker_node.relative_position;
                markers[marker_index].type = marker_node.node_type;
            }
        }
        beams_chunk.beams.push_back({.start = start,
                                     .end = end,
                                     .beam_type = static_cast<std::uint32_t>(beam.type),
                                     .size = beam.size,
                                     .roll = beam.roll,
                                     .offset_x = beam.offset.x,
                                     .start_height_offset = beam.start_height_offset,
                                     .end_height_offset = beam.end_height_offset,
                                     .start_extension = beam.start_extension,
                                     .end_extension = beam.end_extension,
                                     .flags = static_cast<std::uint32_t>(beam.flags),
                                     .color = {static_cast<std::uint32_t>(beam.color_index)},
                                     .markers = markers});
    }
}

void ParkChunkWriter::write_terrain() {
    park_file.terrain.reset();
    if (park.terrain == nullptr) {
        return;
    }
    auto& terrain = *park.terrain;
    park_file.terrain = std::make_unique<NoLimits2NewNewTerrainChunk>();
    auto& chunk = as_chunk<NoLimits2TerrainChunk>(park_file.terrain);
    chunk.extent_x = static_cast<float>(terrain.extent_x);
    chunk.extent_z = static_cast<float>(terrain.extent_z);
    chunk.resolution_x = terrain.vertex_count_x - 1;
    chunk.resolution_z = terrain.vertex_count_z - 1;
    chunk.water.diffuse_texture.assign(terrain.water.diffuse_texture);
    chunk.water.bump_texture.assign(terrain.water.bump_texture);
    chunk.water.assign_values(terrain.water);
    directory.relative_path_via_original(chunk.water.diffuse_texture, chunk.water.diffuse_texture);
    directory.relative_path_via_original(chunk.water.bump_texture, chunk.water.bump_texture);
    chunk.layer_count = std::min(terrain.layer_count, MAXIMUM_TERRAIN_LAYERS);
    for (std::size_t index = 0; index != chunk.layers.size(); ++index) {
        write_terrain_layer(terrain.texture_layers[index], chunk.layers[index]);
        write_terrain_extra_layer_data(terrain.texture_layers[index], static_cast<std::uint32_t>(index), chunk);
        write_terrain_user_layer_data(terrain, static_cast<std::uint32_t>(index), chunk);
    }
    chunk.width = terrain.vertex_count_x;
    chunk.height = terrain.vertex_count_z;
    auto const cell_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(terrain.vertex_count_z) * static_cast<std::uint32_t>(terrain.vertex_count_x));
    chunk.cells.resize(static_cast<std::size_t>(static_cast<std::int64_t>(cell_count)));
    if (chunk.height < 1 || chunk.width < 1) {
        return;
    }
    for (std::int32_t z = 0; z != chunk.height; ++z) {
        for (std::int32_t x = 0; x != chunk.width; ++x) {
            auto const& vertex = terrain.vertices[static_cast<std::int64_t>(terrain.vertex_count_z) * x + z];
            auto& cell = chunk.cells[static_cast<std::size_t>(static_cast<std::int64_t>(chunk.width) * z + x)];
            cell.height = vertex.height;
            cell.layer_weights = vertex.layer_weights;
        }
    }
}

void ParkChunkWriter::write_terrain_layer(TerrainLayerValues const& source, TerrainLayerChunkData& target) {
    target.autopaint_enabled = source.autopaint_enabled;
    target.name = source.name;
    for (std::size_t index = 0; index != source.textures.size(); ++index) {
        directory.relative_path_via_original(source.textures[index], target.textures[index]);
    }
    directory.join_relative_paths(source.listed_paths.size(), source.listed_paths.data(), false, target.listed_paths);
    directory.relative_path_via_original(source.autoplant_object, target.autoplant_object);
    target.texture_repeats = source.texture_repeats;
    target.height_trapezoid = source.height_trapezoid;
    target.slope_trapezoid = source.slope_trapezoid;
    target.inner_points_given = true;
    target.strength_and_noise_strength = source.strength_and_noise_strength;
    target.noise_scale = source.noise_scale;
    target.height_map_enabled = source.height_map_enabled;
    target.height_map_scale = source.height_map_scale;
    target.relative_noise_contrast = source.noise_contrast - 1.0f;
    target.relative_noise_bias = source.noise_bias - 0.5f;
    target.coverage_and_noise_current = true;
}

void ParkChunkWriter::write_terrain_extra_layer_data(TerrainLayerValues const& source, std::uint32_t layer_index, NoLimits2TerrainChunk& chunk) {
    if (source.detail_mode != TerrainLayerDetailMode::mask_and_fade && source.description.empty()) {
        return;
    }
    auto& created = as_chunk<NoLimits2TerrainExtraLayerData>(chunk.extra_layer_data.emplace_back(std::make_unique<NoLimits2TerrainExtraLayerData>()));
    created.layer_index = layer_index;
    created.detail_mode = source.detail_mode;
    created.detail_fade_start = source.detail_fade_start;
    created.detail_fade_end = source.detail_fade_end;
    created.detail_mask_repeats = source.detail_mask_repeats;
    directory.relative_path_via_original(source.detail_mask_texture, created.detail_mask_texture);
    created.description = source.description;
}

void ParkChunkWriter::write_terrain_user_layer_data(Terrain const& terrain, std::uint32_t layer_index, NoLimits2TerrainChunk& chunk) {
    if (layer_index >= static_cast<std::uint32_t>(terrain.layer_count)) {
        return;
    }
    NoLimits2TerrainUserLayerData* created = nullptr;
    for (std::size_t index = 0; index != terrain.vertices.size(); ++index) {
        if ((terrain.vertices[index].manual_layer_flags >> layer_index & 1u) == 0) {
            continue;
        }
        if (created == nullptr) {
            created = &as_chunk<NoLimits2TerrainUserLayerData>(chunk.user_layer_data.emplace_back(std::make_unique<NoLimits2TerrainUserLayerData>()));
            created->layer_index = layer_index;
        }
        auto const vertex_index = static_cast<std::int32_t>(index);
        created->vertices.push_back({.x = static_cast<std::uint16_t>(vertex_index / terrain.vertex_count_z),
                                     .z = static_cast<std::uint16_t>(vertex_index % terrain.vertex_count_z)});
    }
}

void ParkChunkWriter::write_scenery() {
    park_file.scenery.reset();
    std::vector<NLSceneObject*> objects;
    park_file.scenery = std::make_unique<NoLimits2SceneryChunk>();
    auto& scenery = as_chunk<NoLimits2SceneryChunk>(park_file.scenery);
    for (auto const& instance : park.scene_object_instances) {
        auto* const object = instance->scene_object.get();
        if (std::find(objects.begin(), objects.end(), object) == objects.end()) {
            objects.push_back(object);
        }
    }
    auto const object_count = static_cast<std::int32_t>(objects.size());
    scenery.objects.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(object_count)));
    if (object_count >= 1) {
        for (auto* const object : objects) {
            auto& created = scenery.objects.emplace_back();
            directory.relative_path_via_original(object->path, created.path);
            created.expanded = ((object->load_flags >> SCENE_OBJECT_LOAD_FLAG_SHIFT) & 1) != 0;
        }
    }
    auto const instance_count = static_cast<std::uint32_t>(park.scene_object_instances.size());
    scenery.instances.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(instance_count))));
    if (static_cast<std::int32_t>(instance_count) < 1) {
        return;
    }
    for (std::size_t index = 0; index != instance_count; ++index) {
        write_scene_object_instance(scenery, objects, index);
    }
}

void ParkChunkWriter::write_scene_object_instance(NoLimits2SceneryChunk& scenery, std::vector<NLSceneObject*> const& objects, std::size_t index) {
    auto& record = scenery.instances.emplace_back();
    ASSERT_VECTOR_INDEX(index, park.scene_object_instances.size());
    auto& instance = *park.scene_object_instances[index];
    auto* const object = instance.scene_object.get();
    for (std::size_t object_index = 0; object_index != objects.size(); ++object_index) {
        if (objects[object_index] == object) {
            record.object_index = static_cast<std::uint32_t>(object_index);
            break;
        }
    }
    record.position = instance.translation;
    record.rotation = instance.rotation;
    record.scale = instance.scale;
    auto& fields = *object;
    if ((fields.data.flags & 0x2) != 0) {
        record.name.clear();
    } else {
        record.name = instance_name(&instance);
    }
    record.keep_uniform_scale = has_flag(instance.flags, SceneObjectInstanceFlag::keep_uniform_scale);
    record.dims_tunnel = has_flag(instance.flags, SceneObjectInstanceFlag::dims_in_tunnel);
    record.locked = has_flag(instance.flags, SceneObjectInstanceFlag::locked);
    record.placement_mode = instance.placement_mode;
    std::uint32_t extra_colors_enabled = 0;
    for (std::size_t slot = 0; slot != instance.user_colors.size(); ++slot) {
        if (slot < record.colors.size()) {
            record.colors_enabled[slot] = instance.user_colors_enabled[slot] != 0;
            record.colors[slot].channels = instance.user_colors[slot];
        } else {
            extra_colors_enabled |= instance.user_colors_enabled[slot];
        }
    }
    write_instance_script_parameters(scenery, instance, fields, index);
    auto const hidden = has_flag(instance.flags, SceneObjectInstanceFlag::hidden);
    if (hidden) {
        auto* const additional = append_chunk<NoLimits2Additional1SceneryInfoChunk>(scenery.additional1_instance_info_chunks, ChunkClass::additional1_scenery_info);
        additional->instance_index = static_cast<std::uint32_t>(index);
        additional->hidden = hidden;
        additional->reserved_value = 0;
    }
    if ((extra_colors_enabled & 1) != 0) {
        auto* const additional = append_chunk<NoLimits2Additional2SceneryInfoChunk>(scenery.additional2_instance_info_chunks, ChunkClass::additional2_scenery_info);
        additional->instance_index = static_cast<std::uint32_t>(index);
        for (std::size_t slot = 0; slot != additional->colors.size(); ++slot) {
            additional->colors_enabled[slot] = instance.user_colors_enabled[8 + slot] != 0;
            additional->colors[slot].channels = instance.user_colors[8 + slot];
        }
    }
    auto const texture_slot_count = std::min<std::uint64_t>(fields.data.user_texture_slots.size(), MAXIMUM_USER_TEXTURES);
    for (std::uint32_t slot = 0; slot != static_cast<std::uint32_t>(texture_slot_count); ++slot) {
        auto const* const texture = user_texture_path(instance, slot);
        if (texture == nullptr) {
            continue;
        }
        engine::FilePath relative;
        directory.relative_path_via_original(*texture, relative);
        auto* const created = append_chunk<NoLimits2UserTextureSceneryInfoChunk>(scenery.user_texture_instance_info_chunks, ChunkClass::user_texture_scenery_info);
        created->instance_index = static_cast<std::uint32_t>(index);
        created->texture_slot = slot;
        created->texture.assign_moved(relative);
    }
}

void ParkChunkWriter::write_instance_script_parameters(NoLimits2SceneryChunk& scenery, SceneObjectInstance& instance, NLSceneObject& fields,
                                                       std::size_t index) {
    auto* const scripts = instance.scripts.get();
    if (scripts == nullptr) {
        return;
    }
    for (auto const& [name, value] : scripts->script_parameters) {
        if ((fields.load_flags & 0x8) != 0) {
            if (auto const* const found = fields.data.scripts.find_parameter(&name)) {
                ScriptValueStorage definition{found};
                if (!script_parameter_values_differ(&value, definition.get())) {
                    continue;
                }
            }
        }
        auto* const created = append_chunk<NoLimits2SceneryInstanceScriptParamChunk>(scenery.script_parameter_chunks, ChunkClass::script_parameter);
        created->type = static_cast<std::uint32_t>(index);
        created->name = name;
        created->bool_value = value.bool_value;
        created->integer_value = static_cast<std::uint32_t>(value.integer_value);
        created->double_value = value.double_value;
        created->string_value = value.string_value;
        directory.relative_path_via_original(value.path_value, created->path_value);
    }
}

void ParkChunkWriter::write_paths() {
    park_file.paths.clear();
    auto const count = static_cast<std::int32_t>(park.paths->entries.size());
    if (count == 0) {
        return;
    }
    park_file.path_string_table = std::make_unique<NoLimits2PathStringTableChunk>();
    if (count < 1) {
        return;
    }
    for (std::int32_t index = 0; index != count; ++index) {
        auto const* const data = park.paths->path_data_at(index);
        auto const* const curb_id = park.paths->curb_material_id(data->curb_material_index);
        auto const* const path_id = park.paths->path_material_id(data->path_material_index);
        if (curb_id == nullptr || path_id == nullptr) {
            continue;
        }
        auto created = std::make_unique<NoLimits2PathChunk>();
        created->data = std::make_unique<PathData>(*data);
        created->curb_string_index = static_cast<std::uint32_t>(as_chunk<NoLimits2PathStringTableChunk>(park_file.path_string_table).add_string(*curb_id));
        created->path_string_index = static_cast<std::uint32_t>(as_chunk<NoLimits2PathStringTableChunk>(park_file.path_string_table).add_string(*path_id));
        park_file.paths.push_back(std::move(created));
    }
}

void Park::write_chunks(engine::JobState& job, engine::FilePath const& path, NoLimits2ParkFile* park_file, bool collect_packs) {
    ParkChunkWriter writer{*this, job, path, *park_file};
    writer.write_info(collect_packs, path);
    writer.write_used_packs();
    writer.write_overlays();
    writer.write_coasters();
    writer.write_terrain();
    writer.write_scenery();
    writer.write_paths();
}

engine::IntrusivePointer<engine::RefObject> Park::find_nearest_coaster(engine::Vector3<float> const* position, float maximum_distance, bool require_trains, std::int32_t,
                                               bool prefilter_by_distance, NLTrackPos* nearest_point) {
    struct Candidate {
        NLCoaster* coaster = nullptr;
        float squared_box_distance = -1.0f;
    };
    engine::IntrusivePointer<engine::RefObject> result;
    std::vector<Candidate> candidates;
    NLTrackPos best_point;
    for (auto const& owned : coasters) {
        auto* const coaster = owned.get();
        if (require_trains && !coaster->has_trains()) {
            continue;
        }
        Candidate candidate{.coaster = coaster};
        if (prefilter_by_distance) {
            coaster->update_mutex.lock();
            auto const offset = coaster->heartline_offset(coaster->style.get());
            candidate.squared_box_distance = coaster->bounds.squared_distance_to(*position);
            coaster->update_mutex.unlock();
            if (maximum_distance > 0.0f) {
                auto const radius = static_cast<float>(std::sqrt(offset.x * offset.x + offset.y * offset.y));
                auto const reach = maximum_distance + 0.2f + radius;
                if (!(candidate.squared_box_distance <= reach * reach)) {
                    continue;
                }
            }
        }
        candidates.push_back(candidate);
    }
    if (!(maximum_distance > 0.0f) && nearest_point == nullptr && candidates.size() == 1) {
        result = engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(candidates.front().coaster));
        return result;
    }
    if (prefilter_by_distance) {
        std::stable_sort(candidates.begin(), candidates.end(),
                         [](Candidate const& left, Candidate const& right) { return left.squared_box_distance < right.squared_box_distance; });
    }
    if (candidates.empty()) {
        return result;
    }
    NLCoaster* best = nullptr;
    auto best_distance = std::numeric_limits<float>::max();
    for (auto const& candidate : candidates) {
        if (prefilter_by_distance && best != nullptr && candidate.squared_box_distance > best_distance) {
            continue;
        }
        if (require_trains && !candidate.coaster->has_trains()) {
            continue;
        }
        float distance = 0.0f;
        NLTrackPos candidate_point;
        auto const found = candidate.coaster->nearest_track_point(require_trains, true, position, maximum_distance, maximum_distance > 0.0f, nearest_point == nullptr,
                                                                  &distance, nearest_point == nullptr ? nullptr : &candidate_point);
        if (found && (best == nullptr || distance < best_distance)) {
            best = candidate.coaster;
            best_distance = distance;
            if (nearest_point != nullptr) {
                best_point = candidate_point;
            }
        }
        if (require_trains) {
            std::this_thread::yield();
        }
    }
    if (nearest_point != nullptr && best != nullptr) {
        *nearest_point = best_point;
    }
    result = engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(best));
    return result;
}

namespace {
enum class SkyLightMode {
    none,
    sun,
    moon,
    lightning,
};

void update_water_lighting(Terrain* terrain, engine::Vector2<float> const& color, float blue) {
    auto const red = color.x * terrain->water_tint.x;
    auto const green = color.y * terrain->water_tint.y;
    auto const blue_tinted = blue * terrain->water_tint.z;
    terrain->water_color.z = blue_tinted;
    terrain->water_color.x = red;
    terrain->water_color.y = green;
    engine::Vector4<float> const direction = {.x = -terrain->water_light_direction.x,
                                            .y = -terrain->water_light_direction.y,
                                            .z = -terrain->water_light_direction.z,
                                            .w = -terrain->water_light_direction.w};
    engine::apply_water_lighting(&terrain->water_color, &direction, terrain->water.density);
}
}

void Park::update_clouds(engine::DynamicCloudsObject* clouds, bool playing, bool redraw) {
    auto* const environment = this->environment.get();
    auto* const weather = this->weather.get();
    float persistence;
    if (weather != nullptr) {
        clouds->set_coverage(weather->current_cloud_intensity, weather->current_overcast_intensity, redraw);
        persistence = weather->dynamic_cloud_coverage;
    } else {
        clouds->set_coverage(environment->dynamic_cloud_coverage, 0.0f, redraw);
        persistence = 0.52f;
    }
    clouds->set_persistence(persistence, redraw);
    clouds->set_sharpness(0.05f, redraw);
    auto const fog = weather != nullptr ? fog_density_from_intensity(weather->current_fog_intensity) : environment->fog_density;
    clouds->set_fog(fog, 750.0f, environment->dynamic_sky, redraw);
    clouds->update(playing);
}

void Park::update_rendered(bool playing, bool redraw) {
    auto* const clouds = static_cast<engine::DynamicCloudsObject*>(retained_objects[0].get());
    auto* const sun = this->sun.get();
    auto* const moon = this->moon.get();
    auto* const sun_light = this->sun_light.get();
    sun_visibility() = 1.0f;
    auto terrain_color = engine::Vector2<float>{};
    auto terrain_blue = 0.0f;
    if (sun_light != nullptr) {
        engine::Vector3<float> ambient_sum = {};
        engine::Vector3<float> diffuse_sum = {};
        auto* const day_sim = this->day_sim.get();
        auto* const weather = this->weather.get();
        DaySimLight const* chosen;
        auto mode = SkyLightMode::none;
        float intensity;
        if (day_sim != nullptr) {
            day_sim->update_lights(sun, static_cast<engine::MoonEntity*>(moon), redraw);
            auto& first = day_sim->lights[0];
            auto& second = day_sim->lights[1];
            if (!first.enabled) {
                mode = SkyLightMode::none;
                chosen = nullptr;
                intensity = 0;
            } else {
                chosen = &first;
                intensity = chosen->sky_light_source_intensity();
                ambient_sum = first.ambient;
                diffuse_sum = first.diffuse;
                mode = SkyLightMode::sun;
            }
            if (second.enabled) {
                auto const second_intensity = second.sky_light_source_intensity();
                if (second_intensity > intensity) {
                    mode = SkyLightMode::moon;
                    intensity = second_intensity;
                    chosen = &second;
                }
                ambient_sum.x = second.ambient.x + ambient_sum.x;
                ambient_sum.y = second.ambient.y + ambient_sum.y;
                ambient_sum.z = second.ambient.z + ambient_sum.z;
                diffuse_sum.x = second.diffuse.x + diffuse_sum.x;
                diffuse_sum.y = second.diffuse.y + diffuse_sum.y;
                diffuse_sum.z = second.diffuse.z + diffuse_sum.z;
            }
        } else {
            auto const* const environment = this->environment.get();
            light_settings.enabled = true;
            engine::PackedColor{environment->sun_diffuse_color}.linear_rgb_fractions(light_settings.diffuse);
            engine::PackedColor{this->environment->sun_ambient_color}.linear_rgb_fractions(light_settings.ambient);
            ambient_sum = light_settings.ambient;
            diffuse_sum = light_settings.diffuse;
            auto const elevation = engine::radians(this->environment->sun_elevation);
            auto const azimuth = engine::radians(this->environment->sun_azimuth);
            engine::Vector3<float> direction;
            engine::GraphTools::direction_from_angles(direction, elevation, azimuth);
            light_settings.source.direction = direction;
            light_settings.source.strength = 0;
            chosen = &light_settings;
            intensity = chosen->sky_light_source_intensity();
            mode = SkyLightMode::none;
        }
        auto applied = false;
        if (weather != nullptr) {
            auto const* const lightning = &weather->lightning;
            if (lightning->enabled) {
                auto const lightning_intensity = lightning->sky_light_source_intensity();
                ambient_sum.x = lightning->ambient.x + ambient_sum.x;
                ambient_sum.y = lightning->ambient.y + ambient_sum.y;
                ambient_sum.z = lightning->ambient.z + ambient_sum.z;
                diffuse_sum.x = lightning->diffuse.x + diffuse_sum.x;
                diffuse_sum.y = lightning->diffuse.y + diffuse_sum.y;
                diffuse_sum.z = lightning->diffuse.z + diffuse_sum.z;
                if (lightning_intensity > intensity) {
                    light_entity_set_ambient(sun_light, &ambient_sum);
                    mode = SkyLightMode::lightning;
                    chosen = lightning;
                    applied = true;
                }
            }
        }
        if (!applied) {
            light_entity_set_ambient(sun_light, &ambient_sum);
        }
        auto alpha = 0.0f;
        if (chosen != nullptr) {
            light_entity_set_diffuse(sun_light, &diffuse_sum);
            sun_light->direction = chosen->source.direction;
            sun_light->direction_w = chosen->source.strength;
            alpha = engine::unit_clamped(sun_light->direction.y);
            engine::Vector3<float> const probe = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
            engine::SkyItemEntity const* entity = nullptr;
            if (mode == SkyLightMode::moon) {
                entity = static_cast<engine::SkyItemEntity const*>(moon);
            } else if (mode == SkyLightMode::sun) {
                entity = sun;
            }
            if (entity != nullptr) {
                sun_visibility() = entity->visibility(&probe);
            }
        } else {
            engine::Vector3<float> const zero = {};
            light_entity_set_diffuse(sun_light, &zero);
            sun_light->direction = {};
            sun_light->direction_w = 0;
        }
        auto const& color = sun_light->color;
        auto const& secondary = sun_light->secondary_color;
        terrain_color = {.x = engine::unit_clamped(color.x * alpha + secondary.x), .y = engine::unit_clamped(color.y * alpha + secondary.y)};
        terrain_blue = engine::unit_clamped(alpha * color.z + secondary.z);
        engine::Vector4<float> const sky_color = {.x = engine::unit_clamped(color.x + secondary.x),
                                                .y = engine::unit_clamped(color.y + secondary.y),
                                                .z = engine::unit_clamped(color.z + secondary.z),
                                                .w = 1.0f};
        if (clouds != nullptr) {
            clouds->set_color({.x = sky_color.x, .y = sky_color.y, .z = sky_color.z});
        } else {
            if (retained_objects[1] != nullptr) {
                static_cast<engine::GameObject*>(retained_objects[1].get())->set_custom_parameter(0, sky_color);
            }
            if (retained_objects[2] != nullptr) {
                static_cast<engine::GameObject*>(retained_objects[2].get())->set_custom_parameter(0, sky_color);
            }
        }
    }
    if (terrain != nullptr) {
        update_water_lighting(terrain.get(), terrain_color, terrain_blue);
    }
    if (clouds != nullptr) {
        update_clouds(clouds, playing, redraw);
    }
}

namespace {
constexpr float CLOUD_LAYER_SCALE = 75.0f;

constexpr float CLOUD_LAYER_CAMERA_FOLLOW = 0.925f;
}

void Park::cloud_layer_transform(engine::Vector3<float> const* camera_position, engine::Matrix4x3rm<float>* transform, bool* uniform_scale) const {
    *uniform_scale = true;
    transform->rows[0] = {CLOUD_LAYER_SCALE, 0.0f, 0.0f, 0.0f};
    transform->rows[1] = {0.0f, CLOUD_LAYER_SCALE, 0.0f, 0.0f};
    transform->rows[2] = {0.0f, 0.0f, CLOUD_LAYER_SCALE, 0.0f};
    transform->rows[0][3] = camera_position->x * CLOUD_LAYER_CAMERA_FOLLOW;
    transform->rows[1][3] = camera_position->y * CLOUD_LAYER_CAMERA_FOLLOW;
    transform->rows[2][3] = camera_position->z * CLOUD_LAYER_CAMERA_FOLLOW;
}

engine::RefObject* Park::first_cloud_object(bool* shared_with_first_retained) const {
    if (shared_with_first_retained != nullptr) {
        *shared_with_first_retained = retained_objects[1] == retained_objects[0];
    }
    return retained_objects[1].get();
}

bool Park::sky_fog(float* density, engine::Vector4<float>* color) {
    color->x = sky_color_fractions.x;
    color->y = sky_color_fractions.y;
    color->z = sky_color_fractions.z;
    if (weather != nullptr) {
        *density = fog_density_from_intensity(weather->current_fog_intensity);
        return *density > 0;
    }
    *density = environment->fog_density;
    return *density > 0;
}

NLSection* Park::find_station_section(std::int32_t station_index) const {
    for (auto const& coaster : coasters) {
        auto const track_count = static_cast<std::uint32_t>(coaster->tracks.size());
        if (static_cast<std::int32_t>(track_count) < 1) {
            continue;
        }
        for (std::uint64_t index = 0; index != track_count; ++index) {
            auto const& track = coaster->track_at(static_cast<std::uint32_t>(index));
            for (auto* const section : track.segmentation()->sections) {
                if (section->station_id.value == station_index) {
                    return section;
                }
            }
        }
    }
    return nullptr;
}

SupportPrefab* Park::support_template_or_prefab(engine::JobState& job_state, engine::FilePath const& path) {
    auto const found = support_prefabs.find(path.text);
    if (found != support_prefabs.end()) {
        return found->second.get();
    }
    auto created = std::make_unique<SupportPrefab>();
    auto& warning_flag = job_state.content().errors_as_warnings;
    auto const previous_flag = warning_flag;
    warning_flag = true;
    bool loaded;
    try {
        loaded = created->load(job_state, path);
    } catch (...) {
        warning_flag = previous_flag;
        throw;
    }
    if (!loaded) {
        created.reset();
    }
    auto* const result = created.get();
    try {
        support_prefabs.emplace(path.text, std::move(created));
    } catch (...) {
        warning_flag = previous_flag;
        throw;
    }
    warning_flag = previous_flag;
    return result;
}

void Park::mark_terrain_edited() {
    changes |= ParkChange::terrain_edited;
}

std::vector<engine::IntrusivePointer<NLCoaster>> Park::detach_coasters_from_terrain(engine::JobState* job) {
    std::vector<engine::IntrusivePointer<NLCoaster>> detached;
    for (auto const& coaster : coasters) {
        if (coaster->intern != nullptr && coaster->intern->detach_terrain(job)) {
            detached.push_back(coaster);
        }
    }
    return detached;
}

void Park::attach_coasters_to_terrain(engine::JobState* job, std::vector<engine::IntrusivePointer<NLCoaster>> const& detached) {
    for (auto const& coaster : detached) {
        if (coaster->intern != nullptr) {
            coaster->intern->attach_terrain(job);
        }
    }
}
}
