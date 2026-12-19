#include "nolimits/background_recreation.hpp"

#include "engine/dynamic_clouds_object.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/material.hpp"
#include "engine/program_environment.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_model.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_source.hpp"
#include "nolimits/background.hpp"
#include "nolimits/clouds_layer_object.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_cloud_layer.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr std::uint32_t CLOUD_RENDER_LAYERS = 0x800;
constexpr std::size_t CLOUDS_SLOT = 0;
constexpr std::size_t FIRST_LAYER_SLOT = 1;
constexpr std::size_t FIRST_LAYER_INDEX = 0;
constexpr std::size_t SECOND_LAYER_SLOT = 2;

struct CloudLayerSource {
    engine::FilePath file;
    char const* material_name;
};

struct UsedInScope {
    engine::JobState* job;

    UsedInScope(engine::JobState& state, engine::FilePath const& path) : job(&state) {
        job->content().used_in.push_back(path);
    }

    UsedInScope(UsedInScope const&) = delete;
    UsedInScope& operator=(UsedInScope const&) = delete;

    ~UsedInScope() {
        auto& used_in = job->content().used_in;
        if (!used_in.empty()) {
            used_in.pop_back();
        }
    }
};

}

void Park::build_cloud_layer(engine::JobState& job, std::size_t index) {
    auto const& layer = environment->cloud_layers[index];
    if (layer.texture.text.empty()) {
        return;
    }
    engine::SceneLoadOptions options;
    options.first = true;
    engine::IntrusivePointer<engine::Model> model;
    {
        auto const file = index == FIRST_LAYER_INDEX ? engine::FilePath("base:data/objects/clouds/layer1.lwo")
                                                     : engine::FilePath("base:data/objects/clouds/layer2.lwo");
        engine::FilePath const directory("base:data/objects/clouds");
        model = engine::load_scene_model(job, file, directory, &options);
    }
    if (model.get() == nullptr) {
        return;
    }
    auto material = model->find_scene_material(index == FIRST_LAYER_INDEX ? "layer1" : "layer2");
    if (material.get() != nullptr) {
        material->set_shader_program(layer.cloud_layer_program());
    }
    UsedInScope const used_in_scope(job, environment->file_path);
    engine::ShaderFlag const shader_flags{};
    engine::GameObjectFlag const object_flags{};
    engine::IntrusivePointer<CloudsLayerObject> layer_object{new CloudsLayerObject(job, &shader_flags, &object_flags, model.get())};
    engine::EntityParameters::resize_shader_parameter_block(layer_object->parameter_block, 1);
    layer_object->parameter_block->values.front() = {.x = 0.0f, .y = 0.0f, .z = 1.0f, .w = 1.0f};
    layer_object->set_render_layers(CLOUD_RENDER_LAYERS);
    retained_objects[FIRST_LAYER_SLOT + index] = std::move(layer_object);
}

void Park::build_dynamic_clouds(engine::JobState& job, engine::DynamicCloudsSettings const* saved_settings) {
    engine::SceneLoadOptions options;
    options.first = true;
    engine::IntrusivePointer<engine::Model> model;
    {
        engine::FilePath const file("base:data/objects/clouds/layer1.lwo");
        engine::FilePath const directory("base:data/objects/clouds");
        model = engine::load_scene_model(job, file, directory, &options);
    }
    if (model.get() == nullptr) {
        return;
    }
    auto const detail_level = engine::EngineInitParameters::instance().vertex_cache_size;
    if (detail_level >= 1) {
        model->apply_scene_detail(detail_level, "Clouds");
    }
    auto material = model->find_scene_material("layer1");
    if (material.get() != nullptr) {
        engine::ShaderDefineSet defines;
        defines.vertex.define("RAYLEIGH_SCATTERING");
        engine::FilePath const shader_path("base:data/shaders/clouds/clouds.nlrp");
        auto source = engine::load_shader_source(job, shader_path, &defines);
        material->set_shader_source_moved(source);
    }
    auto* const clouds = new engine::DynamicCloudsObject(job, model.get(), CLOUD_RENDER_LAYERS, 0.0014f, 0.4f);
    retained_objects[CLOUDS_SLOT].reset(clouds);
    if (saved_settings != nullptr) {
        static_cast<engine::DynamicCloudsObject*>(retained_objects[CLOUDS_SLOT].get())->apply_settings(saved_settings, true);
    }
    retained_objects[FIRST_LAYER_SLOT] = retained_objects[CLOUDS_SLOT];
}

void extend_background_view_distance(float* background_boundary, engine::GameObject const* object, bool include_children) {
    std::array<engine::Vector3<float>, 8> corners;
    object->bounding_box.compute_corners(corners);
    std::array<float, 3> minimum = {corners[0].x, corners[0].y, corners[0].z};
    std::array<float, 3> maximum = minimum;
    for (std::size_t index = 1; index < corners.size(); ++index) {
        std::array<float, 3> const corner = {corners[index].x, corners[index].y, corners[index].z};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            minimum[axis] = corner[axis] < minimum[axis] ? corner[axis] : minimum[axis];
            maximum[axis] = corner[axis] > maximum[axis] ? corner[axis] : maximum[axis];
        }
    }
    std::array<float, 3> extent;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const lowest = std::fabs(minimum[axis]);
        auto const highest = std::fabs(maximum[axis]);
        extent[axis] = lowest < highest ? highest : lowest;
    }
    auto const distance = std::sqrt(extent[2] * extent[2] + (extent[0] * extent[0] + extent[1] * extent[1]));
    if (distance > background_boundary[1]) {
        background_boundary[1] = distance;
    }
    if (!include_children) {
        return;
    }
    for (auto const* child = object->first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        extend_background_view_distance(background_boundary, child, true);
    }
}

void Park::recreate_background(engine::JobState& job) {
    background_boundary = 0.0f;
    background_view_distance = 0.0f;
    auto step = job.begin_progress_step(10);
    step.set(9, nullptr);
    build_background_scene_objects(job);
    step.set(1, nullptr);
    std::unique_ptr<engine::DynamicCloudsSettings> saved_settings;
    if (retained_objects[CLOUDS_SLOT] != nullptr) {
        saved_settings = static_cast<engine::DynamicCloudsObject const*>(retained_objects[CLOUDS_SLOT].get())->current_settings();
        retained_objects[CLOUDS_SLOT].reset();
    }
    retained_objects[FIRST_LAYER_SLOT].reset();
    retained_objects[SECOND_LAYER_SLOT].reset();
    if (environment->dynamic_clouds != 0) {
        build_dynamic_clouds(job, saved_settings.get());
    } else {
        build_cloud_layer(job, 0);
        build_cloud_layer(job, 1);
    }
    for (auto const& instance : background_scene_objects) {
        auto* const game_object = instance->has_moving_object != 0 || has_flag(instance->flags, SceneObjectInstanceFlag::scene_entity)
                                      ? instance->game_object.get()
                                      : nullptr;
        extend_background_view_distance(&background_boundary, game_object, true);
        if (sun_light != nullptr && sun_light->index != 0xffffffff) {
            game_object->set_engine_state_bit(sun_light->index, true, true);
        }
    }
    extend_with_retained(FIRST_LAYER_SLOT);
    extend_with_retained(SECOND_LAYER_SLOT);
}
}
