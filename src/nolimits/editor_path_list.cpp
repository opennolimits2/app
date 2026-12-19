#include "nolimits/editor_path_list.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/paste_scene_object_command.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_command_actions.hpp"
#include "nolimits/lambda_pick_object_iterator.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/support_template.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>
#include <functional>
#include <memory>

namespace nolimits {
EditorPathList::~EditorPathList() = default;

namespace {
constexpr std::uint32_t FREE_PATH_KIND_COUNT = 2;

constexpr std::uint32_t CONNECTED_PATH_KIND_COUNT = 3;
}

bool EditorPathList::path_list_has_paths_of_kinds(NLCoaster const* coaster, std::uint32_t kind_count) const {
    if (coaster != nullptr && !coaster->frozen) {
        if (support_template != nullptr && static_cast<std::uint32_t>(support_template->type) - 1u < kind_count) {
            return true;
        }
    }
    return !entries.empty();
}

bool EditorPathList::has_free_paths(NLCoaster const* coaster) const {
    return path_list_has_paths_of_kinds(coaster, FREE_PATH_KIND_COUNT);
}

bool EditorPathList::has_connected_paths(NLCoaster const* coaster) const {
    return path_list_has_paths_of_kinds(coaster, CONNECTED_PATH_KIND_COUNT);
}

namespace {
constexpr std::uint8_t instantiable_load_flag = 0x8;

constexpr std::int64_t FIRST_PICK_INDEX = 0;
}

bool EditorPathList::collect_entry(void* picked, engine::RefObject const* primary_object) {
    auto* const object = static_cast<PickObject*>(picked);
    if (!object->pick_selected(FIRST_PICK_INDEX)) {
        return true;
    }
    auto* const instance = static_cast<SceneObjectInstance*>(const_cast<void*>(object->query_interface(scene_object_interface())));
    if (instance == nullptr) {
        return true;
    }
    auto* const scene_object = instance->scene_object.get();
    if ((scene_object->load_flags & instantiable_load_flag) == 0) {
        return true;
    }
    auto const memento = static_cast<PickObject*>(instance)->create_pick_memento(0, static_cast<std::uint64_t>(-1));
    if (memento.get() == nullptr) {
        return true;
    }
    origin.x = origin.x + static_cast<double>(instance->translation.x);
    origin.y = origin.y + static_cast<double>(instance->translation.y);
    origin.z = origin.z + static_cast<double>(instance->translation.z);
    if (instance->is_placed()) {
        on_terrain = true;
    }
    auto const frame = static_cast<PickObject*>(instance)->pick_frame(FIRST_PICK_INDEX);
    engine::Matrix4x3rm<float> transform;
    engine::convert<float>(frame, transform);
    entries.push_back({.path = scene_object->path,
                       .transform = transform,
                       .texture = engine::IntrusivePointer<engine::RefObject>::retained(memento.get()),
                       .primary = static_cast<engine::RefObject const*>(object) == primary_object});
    return true;
}

bool EditorPathList::query(bool* on_terrain, std::uint64_t* entry_count) const {
    if (entries.empty()) {
        return false;
    }
    if (on_terrain != nullptr) {
        *on_terrain = this->on_terrain;
    }
    if (entry_count != nullptr) {
        *entry_count = entries.size();
    }
    return true;
}

void EditorPathList::rebuild(Park* park, NLCoaster* coaster, engine::Matrix4x3rm<double> const& frame, engine::RefObject const* primary_object) {
    entries.clear();
    support_template.reset();
    engine::convert<float, double>(frame, transform);
    origin.x = 0.0;
    origin.y = 0.0;
    on_terrain = false;
    origin.z = 0.0;
    {
        PickObjectCallback callback = [this, primary_object](void* picked, std::int64_t, std::uint64_t) {
            return collect_entry(picked, primary_object);
        };
        park->apply_lambda_pick_object_iterator(PickVisitMode::single, &callback);
    }
    if (!entries.empty()) {
        auto const count = static_cast<double>(entries.size());
        origin.x = origin.x / count;
        origin.y = origin.y / count;
        origin.z = origin.z / count;
    }
    if (coaster == nullptr) {
        return;
    }
    support_template.reset();
    support_template = std::make_unique<SupportTemplate>();
    support_template->build_from_selected_supports(coaster->supports.get());
    if (support_template->type != SupportTemplateType::none) {
        return;
    }
    support_template.reset();
}

engine::IntrusivePointer<SceneObjectInstance> EditorPathList::paste_entries(engine::JobState* job, Editor* editor, Park* park,
                                                                          engine::Vector3<float> const& translation,
                                                                          PasteSceneObjectPlacement const& placement) {
    engine::IntrusivePointer<SceneObjectInstance> primary_instance;
    for (auto const& entry : entries) {
        std::int32_t result = 0;
        auto scene_object = park->load_scene_object(*job, entry.path, 0, nullptr, &result);
        if (scene_object.get() == nullptr) {
            continue;
        }
        if ((scene_object->load_flags & instantiable_load_flag) == 0) {
            continue;
        }
        auto const count_before = park->scene_object_instances.size();
        auto command = PasteSceneObjectCommand::create(park, scene_object, entry.texture.get(), &translation, false, &placement);
        editor->execute_command(job, command.get());
        if (count_before + 1 != park->scene_object_instances.size()) {
            continue;
        }
        auto* const instance = park->scene_object_instance_at(static_cast<std::int32_t>(count_before));
        instance->set_pick_selected(true, 0);
        if (entry.primary && primary_instance == nullptr) {
            primary_instance = engine::IntrusivePointer<SceneObjectInstance>::retained(instance);
        }
    }
    return primary_instance;
}

engine::IntrusivePointer<SceneObjectInstance> EditorPathList::paste(engine::JobState* job, Editor* editor, Park* park, engine::Vector3<float> const* position,
                                                                  engine::Vector3<float> const* rotation, bool single_entry) {
    if (park == nullptr || entries.empty()) {
        return {};
    }
    ASSERT(editor->park.get() == park);
    park->reset_edit_session();
    editor->begin_command_group(job);
    auto const translation_z = static_cast<float>(static_cast<double>(position->z) - origin.z);
    engine::Vector3<float> const translation = {.x = static_cast<float>(static_cast<double>(position->x) - origin.x),
                                              .y = static_cast<float>(static_cast<double>(position->y) - origin.y),
                                              .z = translation_z};
    PasteSceneObjectPlacement placement = {.rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f}};
    if (rotation != nullptr) {
        placement.rotation = *rotation;
        placement.has_rotation = true;
    }
    placement.single_entry = single_entry;
    auto primary_instance = paste_entries(job, editor, park, translation, placement);
    editor->end_command_group(job, "Paste");
    return primary_instance;
}

void EditorPathList::paste_with_offset(engine::JobState* job, Editor* editor, Park* park, NLCoaster* coaster, bool local, float distance) {
    if (park == nullptr) {
        return;
    }
    ASSERT(editor->park.get() == park);
    park->reset_edit_session();
    editor->begin_command_group(job);
    engine::Vector3<float> direction = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
    if (local && !entries.empty()) {
        auto const& frame = entries.size() == 1 ? entries.front().transform : transform;
        auto const rotated = frame.rotate_vector(direction);
        direction = engine::length(rotated) >= 0x1p-22f ? engine::normalized(rotated) : engine::Vector3<float>{};
    }
    engine::Vector3<float> const offset = {.x = distance * direction.x, .y = distance * direction.y, .z = distance * direction.z};
    if (!entries.empty()) {
        PasteSceneObjectPlacement const placement = {.rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f}};
        auto const primary_instance = paste_entries(job, editor, park, offset, placement);
        if (primary_instance != nullptr) {
            editor->remember_selected_pick_object(primary_instance.get(), false);
        }
    }
    if (coaster != nullptr && !coaster->frozen) {
        if (support_template != nullptr) {
            if (support_template->type == SupportTemplateType::free_node) {
                engine::Vector3<float> const position = {.x = support_template->origin_x + offset.x,
                                                       .y = support_template->free_node_origin_y + offset.y,
                                                       .z = support_template->origin_z + offset.z};
                support_template->place_free_node(editor, park, coaster, &position, 1);
            } else if (support_template->type == SupportTemplateType::footer) {
                engine::Vector3<float> position = {.x = support_template->origin_x + offset.x,
                                                 .y = support_template->footer_origin_y + offset.y,
                                                 .z = support_template->origin_z + offset.z};
                if (park->terrain != nullptr) {
                    engine::Vector3<float> probe = {.x = position.x, .y = 0, .z = position.z};
                    engine::Vector3<float> normal;
                    park->terrain->height_and_normal_at(probe, normal, false);
                    position.y = probe.y;
                }
                support_template->place_footer(editor, park, coaster, &position, 1);
            }
        }
    }
    editor->end_command_group(job, "Paste");
}
}
