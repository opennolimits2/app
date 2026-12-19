#include "nolimits/main_menu_holder.hpp"

#include "engine/stereo_view_setup.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {

void render_main_menu_holder(MainMenuHolder* menu, float frame_duration, engine::StereoViewSetup const* setup) {
    menu->content->render(frame_duration, setup);
}

}
