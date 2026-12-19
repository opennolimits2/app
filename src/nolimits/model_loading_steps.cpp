#include "nolimits/model_loading_steps.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/file.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/track_slot_build.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t SPIN_KEY_COUNT = 2;

using MaterialReplacement = std::pair<engine::IntrusivePointer<engine::RefObject>, engine::IntrusivePointer<engine::RefObject>>;

bool is_material_file_character(std::uint8_t character) {
    switch (character) {
    case ' ':
    case '-':
    case '.':
    case '_':
        return true;
    default:
        return ('0' <= character && character <= '9') || ('a' <= character && character <= 'z') || ('A' <= character && character <= 'Z');
    }
}

bool is_material_file_name(std::string const& name) {
    for (auto const character : name) {
        if (!is_material_file_character(static_cast<std::uint8_t>(character))) {
            return false;
        }
    }
    return true;
}

bool has_owned_descendant(engine::Model const* model, engine::Node const* ancestor) {
    auto const count = static_cast<std::int32_t>(model->node_count());
    bool found = false;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* const node = model->node_at(index);
        if (node->owner == nullptr) {
            continue;
        }
        for (auto const* parent = node->parent.get(); parent != nullptr; parent = parent->parent.get()) {
            if (parent == ancestor) {
                found = true;
                break;
            }
        }
    }
    return found;
}

bool is_spinning_wheel_name(char const* name) {
    return engine::starts_with(name, "WHEEL") || engine::starts_with(name, FIRST_WHEEL_NAME) || engine::starts_with(name, SECOND_WHEEL_NAME);
}
}

void optimize_model_meshes(engine::Model* model, engine::FilePath const* path) {
    auto const detail_level = engine::EngineInitParameters::instance().vertex_cache_size;
    if (detail_level < 1) {
        return;
    }
    model->apply_scene_detail(detail_level, path->text.c_str());
    for (auto const& object : model->meshes) {
        object->reorder_vertices_by_first_use();
    }
}

void apply_module_entry_nodes(engine::Model* model, ModuleEntry* options) {
    if (!options->replacements.empty()) {
        auto const count = static_cast<std::int32_t>(model->node_count());
        for (std::int32_t index = 0; index < count; ++index) {
            auto* const node = model->node_at(index);
            auto const& name = node->name;
            if (name.empty()) {
                continue;
            }
            for (auto const& replacement : options->replacements) {
                if (replacement.old_name == name) {
                    node->set_name(replacement.new_name);
                    break;
                }
            }
        }
    }
    for (auto const& camera : options->cameras) {
        auto node = engine::create_node();
        auto transform = engine::create_camera_transform();
        *transform = camera.transform;
        node->set_camera_transform(transform);
        node->set_name(camera.name);
        model->add_node(node.get());
    }
}

void replace_model_materials_from_directory(engine::JobState* job_state, PathTable* table, engine::FilePath const* directory, engine::Model* model,
                                            bool enabled) {
    if (!enabled) {
        return;
    }
    engine::FilePath path;
    std::vector<MaterialReplacement> replacements;
    for (auto const& material : model->materials) {
        auto const& name = static_cast<engine::Material*>(material.get())->name;
        if (name.empty()) {
            continue;
        }
        if (!is_material_file_name(name)) {
            engine::log_leveled(engine::LogLevel::error, "%s\n", name.c_str());
            continue;
        }
        path.assign(*directory);
        path.append_component(name.c_str());
        path.append(".nl2mat");
        if (!engine::File::path_exists(path)) {
            continue;
        }
        auto found = find_material(table, job_state, path);
        if (found.get() == nullptr) {
            continue;
        }
        replacements.emplace_back(material,
                                  engine::IntrusivePointer<engine::RefObject>::retained(found.get()));
    }
    for (auto const& [previous, replacement] : replacements) {
        model->replace_material(previous.get(), replacement.get(), false);
    }
}

void build_wheel_spin_keys(engine::Model* model, engine::FilePath const*) {
    auto const count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const reference = model->node_reference(index);
        auto* const node = reference.get();
        if (static_cast<std::int32_t>(node->rotation_keys.size()) < SPIN_KEY_COUNT) {
            continue;
        }
        if (!is_spinning_wheel_name(node->name.c_str())) {
            continue;
        }
        if (node->owner == nullptr && !has_owned_descendant(model, node)) {
            continue;
        }
        node->flags |= engine::NodeFlag::rotation_keys_invalid;
        auto& keys = node->rotation_keys;
        engine::Vector3<float> axis = keys[1].key.axis;
        if (keys[1].key.angle < 0.0f) {
            axis = {.x = -axis.x, .y = -axis.y, .z = -axis.z};
        }
        keys[1].key.set(engine::radians(360.0f), axis);
        keys[0].time = 0;
        keys[1].time = 1.0;
        node->resize_rotation_keys(SPIN_KEY_COUNT, false);
        node->build_key_caches();
    }
}
}
