#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/tree_item.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/editor.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nolimits {

struct MultiBrowserDialog;
struct NLSceneObject;
struct SceneObjectInstance;

struct SceneObjectInstanceReferences {
    std::vector<engine::IntrusivePointer<SceneObjectInstance>> references;
};

MultiBrowserDialog* open_scene_object_browser(char const* category, engine::FilePath const& base, bool has_park,
                                                bool native_format_only);
std::string scene_object_file_filter(std::int32_t const* formats);
void select_scenery_tree_item(Park* park, engine::gui::TreeItem* item, bool selected);

}
