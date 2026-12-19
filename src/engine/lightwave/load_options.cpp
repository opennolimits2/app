#include "engine/lightwave/lightwave_object_loader.hpp"

#include "engine/job_state.hpp"
#include "engine/scene_model_loading.hpp"

namespace engine::lightwave {
ObjectReference LoadOptions::load_object(JobState* job_state, File& file) const {
    LightwaveLoader loader;
    loader.model_loader.verbose = verbose;
    return loader.load(job_state, file);
}
}

namespace engine {
LightwaveSceneReference lightwave::LoadOptions::load_scene(JobState* job, File& file) const {
    ModelLoader loader_object;
    loader_object.verbose = verbose;
    return LightwaveScene::parse(&loader_object, job, &file);
}
}
