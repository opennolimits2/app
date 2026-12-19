#include "nolimits/editor_scenery_commands.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/tree_view.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/commands/replace_scene_objects_command.hpp"
#include "nolimits/editor_scenery_tree_data.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/nl2sco_editor_window.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint8_t scene_object_open_flag = 0x4;
constexpr std::uint8_t scene_object_relative_flag = 0x8;
constexpr std::int32_t NO_PROTOCOL = -1;
constexpr char ABSOLUTE_PATH_START = '/';

EditorSceneryTreeData* as_tree_data(engine::RefObject* object) {
    return dynamic_cast<EditorSceneryTreeData*>(object);
}

}

namespace {

bool contains_instance(std::vector<engine::IntrusivePointer<SceneObjectInstance>> const& references, SceneObjectInstance* instance) {
    return std::any_of(references.begin(), references.end(), [instance](auto const& reference) { return reference.get() == instance; });
}

}

void Editor::edit_selected_scene_object() {
    auto tree = overview_tree();
    if (tree.get() == nullptr) {
        return;
    }
    auto index = tree->selected_index();
    while (index != -1) {
        auto item = tree->item_at_index(index);
        if (item.get() != nullptr) {
            auto data = item->retained_user_object();
            if (data.get() != nullptr) {
                auto* const tree_data = as_tree_data(data.get());
                if (tree_data != nullptr && tree_data->scene_object.get() != nullptr) {
                    auto* const scene_object = tree_data->scene_object.get();
                    engine::FilePath path(scene_object->path);
                    auto editable = path.text.c_str()[0] == ABSOLUTE_PATH_START || path.protocol_separator() == NO_PROTOCOL;
                    if (!editable) {
                        show_edit_message("This instance cannot be edited, because it is an internal scene object");
                        return;
                    }
                    std::string extension;
                    path.get_extension(extension);
                    engine::to_lower(extension);
                    if (extension != ".nl2sco") {
                        show_edit_message("This instance cannot be edited. Only .nl2sco instances can be edited");
                        return;
                    }
                    open_scene_object_editor(&scene_object->path);
                    return;
                }
            }
        }
        index = tree->next_selected_index(index);
    }
}

void Editor::choose_selected_scene_object() {
    auto tree = overview_tree();
    if (tree.get() == nullptr) {
        return;
    }
    auto index = tree->selected_index();
    while (index != -1) {
        auto item = tree->item_at_index(index);
        if (item.get() != nullptr) {
            auto data = item->retained_user_object();
            if (data.get() != nullptr) {
                auto* const tree_data = as_tree_data(data.get());
                if (tree_data != nullptr) {
                    if (tree_data->instance != nullptr) {
                        open_scenery_object(&tree_data->instance->scene_object->path);
                        return;
                    }
                    if (tree_data->scene_object.get() != nullptr) {
                        open_scenery_object(&tree_data->scene_object->path);
                        return;
                    }
                }
            }
        }
        index = tree->next_selected_index(index);
    }
}

void Editor::show_properties_of_selected_item() {
    auto tree = overview_tree();
    if (tree.get() == nullptr) {
        return;
    }
    for (auto index = tree->selected_index(); index != -1; index = tree->next_selected_index(index)) {
        auto item = tree->item_at_index(index);
        if (item.get() == nullptr) {
            continue;
        }
        auto data = item->retained_user_object();
        if (data.get() == nullptr) {
            continue;
        }
        auto* const tree_data = as_tree_data(data.get());
        if (tree_data == nullptr || tree_data->instance == nullptr) {
            continue;
        }
        reset_selection();
        tree_data->instance->set_pick_selected(true, 0);
        show_instance_panel();
        return;
    }
}

void Editor::replace_selected_scene_objects() {
    if (park == nullptr) {
        return;
    }
    std::vector<std::int32_t> instance_indices;
    engine::FilePath common_path;
    auto const instance_count = static_cast<std::int32_t>(park->scene_object_instances.size());
    for (std::int32_t index = 0; index != instance_count; ++index) {
        auto* const instance = park->scene_object_instance_at(index);
        if (!instance->pick_selected(0)) {
            continue;
        }
        auto const& path = instance->scene_object->path;
        if (instance_indices.empty()) {
            common_path.assign(path);
        } else if (path.text != common_path.text) {
            common_path.clear();
        }
        instance_indices.push_back(index);
    }
    if (instance_indices.empty()) {
        return;
    }
    auto const chosen = choose_scene_object_path(common_path);
    if (chosen.text.empty()) {
        return;
    }
    std::erase_if(instance_indices, [&](std::int32_t index) { return park->scene_object_instance_at(index)->scene_object->path.text == chosen.text; });
    if (instance_indices.empty()) {
        return;
    }
    engine::JobState job;
    engine::IntrusivePointer<NLCommand> const command{new ReplaceSceneObjectsCommand(park.get(), std::move(instance_indices), chosen)};
    execute_command(&job, command.get());
}

void Editor::reload_selected_item() {
    auto tree = overview_tree();
    if (tree.get() == nullptr) {
        return;
    }
    auto item = tree->item_at_index(tree->selected_index());
    if (item.get() == nullptr) {
        return;
    }
    auto data = item->retained_user_object();
    if (data.get() == nullptr) {
        return;
    }
    auto* const tree_data = as_tree_data(data.get());
    if (tree_data == nullptr) {
        return;
    }
    if (tree_data->instance != nullptr) {
        reload_scenery_with_messages(tree_data->instance->scene_object.get(), true);
        return;
    }
    if (tree_data->scene_object.get() != nullptr) {
        reload_scenery_with_messages(tree_data->scene_object.get(), true);
    }
}

bool Editor::handle_overview_item_activated(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (!source->has_identifier("scenery.tree")) {
        return false;
    }
    auto* const tree = dynamic_cast<engine::gui::TreeView*>(source);
    if (tree == nullptr) {
        return false;
    }
    auto item = tree->item_at_index(data->argument);
    if (item.get() == nullptr) {
        return true;
    }
    auto data_reference = item->retained_user_object();
    if (data_reference.get() == nullptr) {
        return true;
    }
    auto* const tree_data = as_tree_data(data_reference.get());
    if (tree_data == nullptr) {
        update_object_overview_window_buttons();
        return true;
    }
    if (tree_data->instance != nullptr) {
        reset_selection();
        tree_data->instance->set_pick_selected(true, 0);
        refresh_view_pending = true;
        obtain_views()->refresh_views();
        redraw_pending = 1;
        refresh_panels();
        show_instance_panel();
    }
    update_object_overview_window_buttons();
    return true;
}

bool Editor::handle_overview_item_opened(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (!source->has_identifier("scenery.tree")) {
        return false;
    }
    auto* const tree = dynamic_cast<engine::gui::TreeView*>(source);
    if (tree == nullptr) {
        return false;
    }
    auto item = tree->item_at_index(data->argument);
    if (item.get() == nullptr) {
        return true;
    }
    auto data_reference = item->retained_user_object();
    if (data_reference.get() == nullptr) {
        return true;
    }
    auto* const tree_data = as_tree_data(data_reference.get());
    if (tree_data != nullptr && tree_data->scene_object.get() != nullptr) {
        auto* const scene_object = tree_data->scene_object.get();
        scene_object->load_flags = static_cast<std::uint8_t>((scene_object->load_flags & ~scene_object_open_flag) | (item->open << 2));
    }
    return true;
}

SceneObjectInstanceReferences Editor::iterate_all_selected_instances_from_scenery_overview_tree(std::function<bool(SceneObjectInstance*)> const& filter) {
    SceneObjectInstanceReferences result;
    auto* const park = this->park.get();
    if (park == nullptr || panel_windows[OVERVIEW_PANEL_INDEX] == nullptr) {
        return result;
    }
    auto tree = overview_tree();
    if (tree.get() == nullptr) {
        return result;
    }
    auto const add_if_accepted = [&](SceneObjectInstance* instance) {
        if (contains_instance(result.references, instance)) {
            return;
        }
        if (filter(instance)) {
            result.references.push_back(engine::IntrusivePointer<SceneObjectInstance>::retained(instance));
        }
    };
    std::function<bool(engine::gui::TreeItem*, std::int32_t)> const visitor = [&](engine::gui::TreeItem* item, std::int32_t) {
        if (item->selected == 0) {
            return true;
        }
        auto data = item->retained_user_object();
        if (data.get() == nullptr) {
            return true;
        }
        auto* const tree_data = as_tree_data(data.get());
        if (tree_data == nullptr) {
            return true;
        }
        if (tree_data->instance != nullptr) {
            add_if_accepted(tree_data->instance.get());
            return true;
        }
        if (tree_data->scene_object.get() == nullptr) {
            return true;
        }
        for (auto const& instance : park->scene_object_instances) {
            if (tree_data->scene_object == instance->scene_object) {
                add_if_accepted(instance.get());
            }
        }
        return true;
    };
    tree->iterate_with_index(visitor);
    return result;
}

void select_scenery_tree_item(Park* park, engine::gui::TreeItem* item, bool selected) {
    auto data = item->retained_user_object();
    if (data.get() != nullptr) {
        auto* const tree_data = as_tree_data(data.get());
        if (tree_data == nullptr) {
            return;
        }
        if (tree_data->instance != nullptr) {
            tree_data->instance->set_pick_selected(selected, 0);
            return;
        }
        if (tree_data->scene_object.get() == nullptr) {
            return;
        }
        for (auto const& instance : park->scene_object_instances) {
            if (tree_data->scene_object != instance->scene_object) {
                continue;
            }
            instance->set_pick_selected(selected, 0);
        }
        return;
    }
    if (item->text.narrow != "Scenery") {
        return;
    }
    for (auto const& instance : park->scene_object_instances) {
        instance->set_pick_selected(selected, 0);
    }
}

void Editor::delete_invalid_scenery_references() {
    if (park == nullptr) {
        return;
    }
    reset_selection();
    std::int32_t removed = 0;
    auto const size = park->scene_object_instances.size();
    auto const count = static_cast<std::int32_t>(size);
    if ((size & 0xffffffffu) != 0) {
        for (auto index = count - 1;; --index) {
            auto* const instance = park->scene_object_instance_at(index);
            if ((instance->scene_object->load_flags & scene_object_relative_flag) == 0) {
                ++removed;
                instance->set_pick_selected(true, 0);
            }
            if (index == 0) {
                break;
            }
        }
    }
    delete_selection();
    engine::log_notice("%d invalid references removed\n", removed);
}

void Editor::open_scene_object_editor(engine::FilePath const* path) {
    auto* window = static_cast<NL2SCOEditorWindow*>(scenery_object_editor_window.get());
    if (window == nullptr) {
        auto* const constructed = new NL2SCOEditorWindow();
        engine::IntrusivePointer<engine::gui::Window> loaded(constructed);
        scenery_object_editor_window = std::move(loaded);
        window = static_cast<NL2SCOEditorWindow*>(scenery_object_editor_window.get());
    }
    if (!window->shown) {
        window->show();
    }
    engine::FilePath target;
    if (path != nullptr) {
        target.assign(*path);
    } else if (window->loaded_path.text.empty() && park != nullptr) {
        auto const count = static_cast<std::int32_t>(park->scene_object_instances.size());
        if (count >= 1) {
            SceneObjectInstance* found = nullptr;
            auto exit_without_target = false;
            for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(park->scene_object_instances.size()); ++position) {
                auto* const instance = park->scene_object_instance_at(static_cast<std::int32_t>(position));
                if (!instance->pick_selected(0)) {
                    continue;
                }
                if (found != nullptr) {
                    exit_without_target = true;
                    break;
                }
                found = instance;
            }
            if (!exit_without_target && found != nullptr && (found->scene_object->load_flags & scene_object_relative_flag) != 0) {
                auto const& scene_path = found->scene_object->path;
                if (scene_path.text.c_str()[0] == ABSOLUTE_PATH_START || scene_path.protocol_separator() == NO_PROTOCOL) {
                    std::string extension;
                    scene_path.get_extension(extension);
                    engine::to_lower(extension);
                    if (extension == ".nl2sco") {
                        target.assign(scene_path);
                    }
                }
            }
        }
    }
    if (!target.text.empty()) {
        window->load(target);
    }
}

}
