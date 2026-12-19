#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/scene_model_loading.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace engine {
Vector3<float> autodesk::Model_3DS::converted_vector(Vector3<float> const& source, float scale) {
    return {.x = scale * source.x, .y = scale * source.z, .z = scale * -source.y};
}
}

namespace engine::autodesk {
Node_3DS* Model_3DS::attach_node(std::string const& name, NodeType type) {
    if (name == "$$$DUMMY") {
        return add_dummy(std::make_unique<Dummy_3DS>());
    }
    if (type == NodeType::light) {
        for (auto const& light : lights) {
            if (light->name == name) {
                return light.get();
            }
        }
        return nullptr;
    }
    if (type == NodeType::camera) {
        for (auto const& camera : cameras) {
            if (camera->name == name) {
                return camera.get();
            }
        }
        return nullptr;
    }
    if (type != NodeType::object) {
        return nullptr;
    }
    auto const count = mesh_count();
    for (std::int32_t index = 0; index < count; ++index) {
        auto* found = mesh(index);
        if (found->name != name) {
            continue;
        }
        return add_instance(std::make_unique<Instance_3DS>(name, found));
    }
    return nullptr;
}

void Model_3DS::set_file_path(FilePath const& path) {
    file_path.assign(path);
}

std::int32_t Model_3DS::mesh_count() const {
    return static_cast<std::int32_t>(meshes.size());
}

Mesh_3DS* Model_3DS::mesh(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(index);
    if (position < meshes.size()) {
        return meshes[position].get();
    }
    return nullptr;
}

std::int32_t Model_3DS::add_mesh(MeshReference& added) {
    if (!added) {
        return -1;
    }
    auto const index = static_cast<std::int32_t>(meshes.size());
    meshes.push_back(std::move(added));
    return index;
}

void Model_3DS::add_camera(CameraReference camera) {
    if (!camera) {
        return;
    }
    cameras.push_back(std::move(camera));
}

void Model_3DS::add_light(LightReference light) {
    if (!light) {
        return;
    }
    lights.push_back(std::move(light));
}

Dummy_3DS* Model_3DS::add_dummy(DummyReference dummy) {
    auto* const added = dummy.get();
    if (added != nullptr) {
        dummies.push_back(std::move(dummy));
    }
    return added;
}

Instance_3DS* Model_3DS::add_instance(InstanceReference instance) {
    auto* const added = instance.get();
    if (added != nullptr) {
        instances.push_back(std::move(instance));
    }
    return added;
}

Material_3DS* Model_3DS::add_material(MaterialReference& material) {
    auto* added = material.get();
    if (added != nullptr) {
        materials.push_back(std::move(material));
    }
    return added;
}

Material_3DS* Model_3DS::find_material(char const* material_name) const {
    if (materials.empty()) {
        return nullptr;
    }
    std::string_view const wanted(material_name);
    for (auto const& material : materials) {
        if (material->name == wanted) {
            return material.get();
        }
    }
    return nullptr;
}

void Model_3DS::set_error(char const* message) {
    if (error.empty()) {
        error.assign(message);
    }
}

bool Model_3DS::validate(std::string& message) const {
    message.clear();
    if (!error.empty()) {
        message = error;
        return false;
    }
    for (auto const& mesh_reference : meshes) {
        auto const& checked = *mesh_reference;
        auto const vertex_limit = static_cast<std::uint32_t>(checked.vertex_count);
        for (std::int32_t index = 0; index < checked.face_count; ++index) {
            auto const& indices = checked.faces[index].vertex_indices;
            if (indices[0] >= vertex_limit || indices[1] >= vertex_limit || indices[2] >= vertex_limit) {
                message.assign("vertex index out of bounds");
                return false;
            }
        }
    }
    return true;
}

void Model_3DS::assign_missing_smoothing_groups() const {
    auto const count = mesh_count();
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* smoothed = mesh(index);
        for (std::int32_t face = 0; face < smoothed->face_count; ++face) {
            auto& group = smoothed->faces[face].smoothing_group;
            if (group == 0) {
                group = 1;
            }
        }
    }
}
}
