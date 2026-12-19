#include "nolimits/model_post_processing.hpp"

#include "engine/face_list.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/model_loading_steps.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

constexpr float FIRST_WHEEL_DISTANCE = 9.0f;
constexpr float SECOND_WHEEL_DISTANCE = 22.0f;
constexpr float THIRD_WHEEL_DISTANCE = 75.0f;
constexpr float FIRST_WHEEL_SQUARED = FIRST_WHEEL_DISTANCE * FIRST_WHEEL_DISTANCE;
constexpr float SECOND_WHEEL_SQUARED = SECOND_WHEEL_DISTANCE * SECOND_WHEEL_DISTANCE;
constexpr float THIRD_WHEEL_SQUARED = THIRD_WHEEL_DISTANCE * THIRD_WHEEL_DISTANCE;

}

void assign_wheel_detail_ranges(engine::Model const* model) {
    if (model->nodes.begin() == model->nodes.end()) {
        return;
    }
    bool has_first = false;
    bool has_second = false;
    bool has_third = false;
    for (auto const& node : model->nodes) {
        if (node->owner == nullptr) {
            continue;
        }
        auto const* const name = node->name.c_str();
        if (engine::starts_with(name, FIRST_WHEEL_NAME)) {
            has_first = true;
            continue;
        }
        if (engine::starts_with(name, SECOND_WHEEL_NAME)) {
            has_second = true;
            continue;
        }
        has_third = engine::starts_with(name, "CWHEEL") | has_third;
    }
    if (has_first && has_second && has_third) {
        for (auto const& node : model->nodes) {
            auto* const owner = node->owner.get();
            if (owner == nullptr) {
                continue;
            }
            auto const* const name = node->name.c_str();
            if (engine::starts_with(name, FIRST_WHEEL_NAME)) {
                owner->set_detail_range(0.0f, FIRST_WHEEL_SQUARED);
                continue;
            }
            if (engine::starts_with(name, SECOND_WHEEL_NAME)) {
                owner->set_detail_range(FIRST_WHEEL_SQUARED, SECOND_WHEEL_SQUARED);
                continue;
            }
            if (engine::starts_with(name, "CWHEEL")) {
                owner->set_detail_range(SECOND_WHEEL_SQUARED, THIRD_WHEEL_SQUARED);
            }
        }
        return;
    }
    if (has_first && has_second) {
        for (auto const& node : model->nodes) {
            auto* const owner = node->owner.get();
            if (owner == nullptr) {
                continue;
            }
            auto const* const name = node->name.c_str();
            if (engine::starts_with(name, FIRST_WHEEL_NAME)) {
                owner->set_detail_range(0.0f, FIRST_WHEEL_SQUARED);
                continue;
            }
            if (engine::starts_with(name, SECOND_WHEEL_NAME)) {
                owner->set_detail_range(FIRST_WHEEL_SQUARED, THIRD_WHEEL_SQUARED);
            }
        }
        return;
    }
    if (!has_first) {
        return;
    }
    for (auto const& node : model->nodes) {
        auto* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        if (engine::starts_with(node->name.c_str(), FIRST_WHEEL_NAME)) {
            owner->set_detail_range(0.0f, THIRD_WHEEL_SQUARED);
        }
    }
}

void remove_degenerate_meshes(engine::Model* model, engine::FilePath const*) {
    auto const count = static_cast<std::int32_t>(model->mesh_count());
    if (count < 1) {
        return;
    }
    auto index = count;
    bool removed_any = false;
    while (true) {
        auto const previous = index;
        index = previous - 1;
        auto* const mesh = model->mesh_at(index);
        bool keep = false;
        if (mesh->get_vertex_count() > 2) {
            auto* const container = mesh->node_container();
            keep = static_cast<std::int32_t>(container->triangle_count()) > 0;
        }
        if (!keep) {
            auto const node_count = static_cast<std::int32_t>(model->node_count());
            bool removable = true;
            if (node_count >= 1) {
                auto node_index = node_count;
                do {
                    --node_index;
                    auto* const node = model->node_at(node_index);
                    auto const* const owner = node->owner.get();
                    if (owner != nullptr && owner->mesh.get() == mesh) {
                        if (model->has_child_node(node)) {
                            removable = false;
                        } else {
                            model->remove_node(node_index, 0);
                        }
                    }
                } while (static_cast<std::uint32_t>(node_index) + 1 > 1);
            }
            if (removable) {
                model->remove_mesh(index);
                removed_any = true;
                if (previous > 1) {
                    continue;
                }
                break;
            }
        }
        if (previous < 2) {
            break;
        }
    }
    if (removed_any) {
        model->remove_unused_materials();
    }
}

}
