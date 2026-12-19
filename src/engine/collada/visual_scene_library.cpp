#include "engine/collada/visual_scene_library.hpp"

#include "engine/collada/scene_conversion.hpp"
#include "engine/intrusive_pointer.hpp"

#include <string>

namespace engine::collada {
VisualScene* VisualSceneLibrary::find_visual_scene(char const* identifier) const {
    for (auto const& scene : visual_scenes) {
        if (scene->id == identifier) {
            return scene.get();
        }
    }
    return nullptr;
}
}
