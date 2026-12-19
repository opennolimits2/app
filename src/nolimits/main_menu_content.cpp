#include "nolimits/main_menu_holder.hpp"

#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/renderer.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/shader_program.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/stereo_view_setup.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_menu_pointer_state.hpp"
#include "nolimits/main_menu_teleport_arc.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_loading.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cstddef>

namespace nolimits {
MainMenuContent::~MainMenuContent() = default;

void MainMenuContent::unload_objects() {
    if (!objects_in_scene) {
        return;
    }
    objects_in_scene = false;
    for (auto const& object : objects) {
        if (object != nullptr) {
            object->remove_from_scene();
        }
    }
}

void MainMenuContent::unload() {
    if (loaded_object_flag) {
        loaded_object_flag = false;
        loaded_object->remove_from_scene();
    }
    unload_objects();
    loaded_object.reset();
    loaded_shared.reset();
    second_shared.reset();
    for (auto& object : objects) {
        object.reset();
    }
    first_layer.reset();
    second_layer.reset();
    pointer_state.gestures.active_hand = ActiveHand::none;
    pointer_state.gestures.first_released = 0;
    pointer_state.gestures.first_state = GestureState::inactive;
    pointer_state.gestures.second_released = 0;
    pointer_state.gestures.second_state = GestureState::inactive;
    pointer_state.mouse = {};
    pointer_state.gestures.extra_button_bits = {};
    controller_input = {};
    third_shared.reset();
    fourth_object.reset();
    if (park == nullptr) {
        return;
    }
    if (park.get() == rendered_park) {
        set_rendered_park(nullptr);
    }
    park.reset();
}

namespace {
constexpr auto pointer_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                         engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                         engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write;

constexpr auto pointer_shader_flags = engine::ShaderFlag::screen_space | engine::ShaderFlag::screen_space_sorting;
}

void MainMenuContent::create_pointer_shader(engine::JobState& job) {
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->options |= pointer_program_options;
    program->set_transparency();
    program->render_path = engine::RenderPath::forward;
    program->options |= engine::ShaderProgramOption::linear_shading;
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    material->set_shader_program(program);
    engine::FilePath const directory;
    auto flags = pointer_shader_flags;
    third_shared = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
}

void MainMenuContent::show() {
    if (park == nullptr) {
        return;
    }
    park->prepare_for_play();
    if (auto* const weather = park->weather.get(); weather != nullptr) {
        weather->set_rain_intensity(0.0f);
        weather->set_snow_intensity(0.0f);
        weather->update_particle_systems();
    }
    park->update_rendered(false, true);
    set_rendered_park(park.get());
    update_park_start_view(park.get());
}

void MainMenuContent::render(float delta, engine::StereoViewSetup const* setup) {
    auto const pointing_allowed = !attraction_mode() && engine::head_mounted_display() != nullptr;
    auto const first_active = first_layer.update(delta, pointing_allowed, setup);
    auto const second_active = second_layer.update(delta, pointing_allowed, setup);
    pointer_state.update(setup, this);
    if (!first_active && !second_active) {
        return;
    }
    if (hands_ready) {
        for (std::size_t finger = 0; finger != 5; ++finger) {
            if (first_layer.input_active) {
                auto const translation = first_layer.finger_tips[finger];
                objects[finger * 2]->set_script_translation(translation);
            }
            if (second_layer.input_active) {
                auto const translation = second_layer.finger_tips[finger];
                objects[finger * 2 + 1]->set_script_translation(translation);
            }
        }
    }
    update_pending_scene_object_instances(true, false);
    engine::process_deferred_updates();
}

namespace {
constexpr float MARKER_OBJECT_SCALE = 0.6f;
}

void MainMenuContent::apply_teleport_arc(MainMenuTeleportArc const* arc, float yaw) {
    auto* const target = &teleport_arc;
    if (target != arc) {
        target->points = arc->points;
        target->hit_position = arc->hit_position;
        target->marker_position = arc->marker_position;
        target->direction = arc->direction;
        target->hit = arc->hit;
        target->marker_valid = arc->marker_valid;
    }
    if (arc->marker_valid == 0) {
        if (!loaded_object_flag) {
            return;
        }
        loaded_object_flag = false;
        loaded_object->remove_from_scene();
        return;
    }
    auto* const marker = loaded_object.get();
    if (marker == nullptr) {
        return;
    }
    marker->set_script_scale({.x = MARKER_OBJECT_SCALE, .y = MARKER_OBJECT_SCALE, .z = MARKER_OBJECT_SCALE});
    marker->set_script_translation(arc->marker_position);
    marker->set_script_rotation({.x = 0.0f, .y = -yaw, .z = 0.0f});
    if (loaded_object_flag) {
        return;
    }
    loaded_object_flag = true;
    loaded_object->add_to_scene();
}
}
