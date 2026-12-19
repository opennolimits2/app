#pragma once

namespace nolimits {

struct NLCoaster;
struct SceneObjectInstance;

}

namespace nolimits::lua {

bool create_scene_object_script(SceneObjectInstance* instance);
void start_scene_object_script(SceneObjectInstance* instance);
void stop_scene_object_script(SceneObjectInstance* instance);
bool start_coaster_script(NLCoaster* coaster);
void dispatch_coaster_events(NLCoaster* coaster);
void stop_all_scripts();
void tick();

}
