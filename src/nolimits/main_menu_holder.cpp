#include "nolimits/main_menu_holder.hpp"

#include "engine/file_path.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/sound_play_handle.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_menu_pointer_state.hpp"
#include "nolimits/main_menu_slot.hpp"
#include "nolimits/main_menu_teleport_arc.hpp"
#include "nolimits/menu_overlay.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

namespace nolimits {
MainMenuHolder::~MainMenuHolder() {
    content->unload();
}

namespace {
constexpr std::int32_t scene_object_load_mode = 4;
constexpr std::uint32_t target_render_flags = 0x200000;
constexpr std::size_t KEY_NAME_CAPACITY = 0x100;
constexpr std::array<char const*, 15> FINGER_BONE_SUFFIXES = {
    "thumb1", "thumb2", "thumb3", "index1", "index2", "index3", "middle1", "middle2", "middle3", "ring1", "ring2", "ring3", "pinky1", "pinky2", "pinky3",
};

}

bool MainMenuLayer::load(engine::JobState& job, engine::FilePath const& model_path, engine::FilePath const& watch_path, Park* menu_park) {
    reset();
    {
        std::uint8_t const load_request_flag = 1;
        first_shared = NLSceneObject::create(model_path, menu_park, scene_object_load_mode, nullptr, &load_request_flag);
    }
    if (!first_shared->initialize(&job)) {
        return false;
    }
    {
        SceneObjectInstanceArguments arguments;
        first_reference = first_shared->create_instance(&job, &arguments);
    }
    if (first_reference == nullptr) {
        return false;
    }
    first_reference->update_transform(&job);
    first_reference->play_begin();
    first_reference->flags |= SceneObjectInstanceFlag::play_started;
    std::string const prefix = right_hand ? "hands_b_r_" : "hands_b_l_";
    for (std::size_t index = 0; index != FINGER_BONE_SUFFIXES.size(); ++index) {
        finger_bones[index / 3][index % 3] = first_reference->bone_index(prefix + FINGER_BONE_SUFFIXES[index]);
    }
    first_reference->add_to_scene();
    first_loaded = true;
    active = true;
    color_pending = false;
    if (first_reference != nullptr) {
        engine::Vector4<float> color = {.x = 0.9f, .y = 0.9f, .z = 1.0f, .w = 0.8f};
        if (highlight_intensity != 0.0f) {
            float const strength = highlight_intensity > 0.0f ? std::fmin(highlight_intensity, 1.0f) : 0.0f;
            float const remaining = 1.0f - strength;
            float const scaled_x = highlight_color.x * strength;
            float const scaled_y = highlight_color.y * strength;
            float const alpha_strength = 0.8f * strength;
            float const base = 0.9f * remaining;
            float const blue_term = strength * highlight_color.z;
            float const alpha_term = remaining * 0.8f;
            color.x = base + scaled_x;
            color.y = base + scaled_y;
            color.z = remaining + blue_term;
            color.w = alpha_strength + alpha_term;
        }
        first_reference->set_scene_object_entity_color(0, color);
    }
    if (!has_watch) {
        return true;
    }
    {
        std::uint8_t const load_request_flag = 1;
        second_shared = NLSceneObject::create(watch_path, menu_park, scene_object_load_mode, nullptr, &load_request_flag);
    }
    if (!second_shared->initialize(&job)) {
        return true;
    }
    {
        SceneObjectInstanceArguments arguments;
        second_reference = second_shared->create_instance(&job, &arguments);
    }
    if (second_reference == nullptr) {
        return true;
    }
    second_reference->update_transform(&job);
    second_reference->play_begin();
    second_reference->flags |= SceneObjectInstanceFlag::play_started;
    second_reference->add_to_scene();
    second_loaded = true;
    for (std::size_t index = 0; index != slots.size(); ++index) {
        slots[index].object = create_interaction_object(InteractionObjectType::box);
        std::array<char, KEY_NAME_CAPACITY> name;
        std::snprintf(name.data(), name.size(), "key%d", static_cast<int>(index));
        slots[index].index = second_reference->element_index(name.data());
    }
    return true;
}

void MainMenuContent::load_target_object(engine::JobState& job) {
    {
        engine::FilePath const path("base:data/vr/target/Target2.nl2sco");
        std::uint8_t const load_request_flag = 0;
        loaded_shared = NLSceneObject::create(path, nullptr, scene_object_load_mode, nullptr, &load_request_flag);
    }
    if (!loaded_shared->initialize(&job)) {
        return;
    }
    {
        SceneObjectInstanceArguments arguments;
        loaded_object = loaded_shared->create_instance(&job, &arguments);
    }
    if (loaded_object == nullptr) {
        return;
    }
    std::uint32_t const render_flags = target_render_flags;
    loaded_object->set_render_flags(&render_flags);
    loaded_object->set_user_color(0, true, 0xfff7945a);
    loaded_object->update_transform(&job);
    loaded_object->play_begin();
    loaded_object->flags |= SceneObjectInstanceFlag::play_started;
}

void MainMenuContent::load_park_and_layers(engine::JobState& job) {
    park.reset(new Park);
    park->destroying = true;
    park->create_environment(job, false);
    park->destroying = false;
    park->ready = false;
    engine::Vector3<float> const position = {.x = 0.0f, .y = 2.595f, .z = 0.0f};
    park->set_initial_position(true, position, 0.0f, 0.0f);
    park->set_initial_view(InitialView::fly);
    std::array<std::uint8_t, 4> const date = {0x01, 0x0f, 0x00, 0x00};
    park->set_date_override(true, &date);
    park->set_weather_override(true, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f);
    if (park->day_sim != nullptr) {
        park->day_sim->fixed_date_and_time = true;
    }
    park->apply_date_override();
    {
        auto step = job.begin_progress_step(1);
        step.set(1, "Finish Loading and Creating");
        if (auto* const main = Main::instance(); main != nullptr) {
            main->notify_park_loaded(job, park.get());
            main->redraw_requested = 1;
        }
        if (application_state() == ApplicationState::editor && park->day_sim != nullptr) {
            park->day_sim->fixed_date_and_time = true;
        }
    }
    {
        engine::FilePath const model("base:data/vr/hands/left.nl2sco");
        engine::FilePath const watch("base:data/vr/watch/watch.nl2sco");
        if (!first_layer.load(job, model, watch, park.get())) {
            job.log_files();
            unload();
            return;
        }
    }
    {
        engine::FilePath const model("base:data/vr/hands/right.nl2sco");
        engine::FilePath const watch("base:data/vr/watch/watch.nl2sco");
        if (!second_layer.load(job, model, watch, park.get())) {
            job.log_files();
            unload();
            return;
        }
    }
    auto* const sound = engine::SoundLayer::instance();
    {
        engine::FilePath const path("base:data/vr/watch/keypress.wav");
        fourth_object = sound->get_static_sound_from_file(job, path, engine::SoundLoadOption{});
    }
    if (fourth_object != nullptr) {
        auto* const handle = fourth_object.get();
        engine::SoundLayer* lock = nullptr;
        sound->set_start_position_locked(lock, handle, false);
        sound->set_distance_attenuation(lock, handle, 0.1f, 2.5f);
        sound->set_gain(lock, handle, 0.5f);
        if (lock != nullptr) {
            lock->unlock();
        }
    }
    if (!hands_ready) {
        return;
    }
    {
        engine::FilePath const path("base:data/vr/tools/red_ball.lwo");
        std::uint8_t const load_request_flag = 1;
        second_shared = NLSceneObject::create(path, park.get(), scene_object_load_mode, nullptr, &load_request_flag);
    }
    if (!second_shared->initialize(&job)) {
        return;
    }
    for (auto& object : objects) {
        {
            SceneObjectInstanceArguments arguments;
            object = second_shared->create_instance(&job, &arguments);
        }
        if (object == nullptr) {
            continue;
        }
        object->update_transform(&job);
        object->play_begin();
        object->flags |= SceneObjectInstanceFlag::play_started;
        object->add_to_scene();
    }
    objects_in_scene = true;
}

void MainMenuHolder::show() {
    content->show();
}

MainMenuHolder::MainMenuHolder() : content(std::make_unique<MainMenuContent>()) {}

void MainMenuHolder::load(engine::JobState& job) {
    content->create_pointer_shader(job);
    content->load_target_object(job);
    content->load_park_and_layers(job);
}

bool main_menu_holder_active(MainMenuHolder const* menu) {
    return menu->content->pointer_state.mouse.tracking != 0;
}

MainMenuControllerInput const* main_menu_holder_controller_input(MainMenuHolder const* menu) {
    return &menu->content->controller_input;
}

void MainMenuHolder::apply_menu_pointer_selection(std::array<NLInteractionObject*, 2>* selected, MenuPointerRays* rays) {
    auto* const content = this->content.get();
    content->first_layer.update_pointer_hover((*selected)[0], &rays->first_position);
    content->second_layer.update_pointer_hover((*selected)[1], &rays->second_position);
}

void MainMenuHolder::reset_teleport_arc() {
    auto* const content = this->content.get();
    content->teleport_arc.points.clear();
    content->teleport_arc.hit = false;
    content->teleport_arc.marker_valid = false;
    if (!content->loaded_object_flag) {
        return;
    }
    content->loaded_object_flag = false;
    content->loaded_object->remove_from_scene();
}

void MainMenuHolder::update(std::uint32_t time) {
    content->update(time);
}
}
