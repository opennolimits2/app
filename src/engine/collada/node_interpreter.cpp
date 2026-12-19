#include "engine/collada/interpreter.hpp"
#include "engine/collada/look_at_transform.hpp"
#include "engine/collada/matrix_transform.hpp"
#include "engine/collada/rotate_transform.hpp"
#include "engine/collada/scale_transform.hpp"
#include "engine/collada/skew_transform.hpp"
#include "engine/collada/translate_transform.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <array>
#include <memory>
#include <utility>
#include <vector>

namespace engine::collada {
namespace {
template <typename Derived>
std::unique_ptr<Transform> duplicate_transform(Derived const& source) {
    auto result = std::make_unique<Derived>();
    result->sid = source.sid;
    result->values = source.values;
    return result;
}
}

std::unique_ptr<Transform> MatrixTransform::duplicate() const {
    return duplicate_transform(*this);
}

std::unique_ptr<Transform> TranslateTransform::duplicate() const {
    return duplicate_transform(*this);
}

std::unique_ptr<Transform> RotateTransform::duplicate() const {
    return duplicate_transform(*this);
}

std::unique_ptr<Transform> ScaleTransform::duplicate() const {
    return duplicate_transform(*this);
}

std::unique_ptr<Transform> SkewTransform::duplicate() const {
    return duplicate_transform(*this);
}

std::unique_ptr<Transform> LookAtTransform::duplicate() const {
    return duplicate_transform(*this);
}

bool interpret_visual_scene(ColladaLoader* loader, VisualScene* visual_scene, XMLTagElement* tag) {
    tag->get_attribute("id", visual_scene->id);
    tag->get_attribute("name", visual_scene->name);
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (visual_scene->asset == nullptr) {
            visual_scene->asset = std::make_unique<Asset>();
        }
        if (!loader->interpret_asset(visual_scene->asset.get(), asset_tag)) {
            return false;
        }
    }
    auto iterator = tag->tag_elements("node");
    while (auto* child = iterator.next()) {
        auto node = make_default_initialized<Node>();
        if (loader->interpret_node(node.get(), child)) {
            visual_scene->nodes.push_back(std::move(node));
        }
    }
    return true;
}

bool interpret_instance_geometry(ColladaLoader* loader, InstanceGeometry* instance, XMLTagElement* tag) {
    if (!tag->get_attribute("url", instance->url)) {
        loader->report_error("Invalid instance_geometry url");
        return false;
    }
    if (auto* bind_tag = tag->find_tag_element("bind_material")) {
        if (instance->bind_material == nullptr) {
            instance->bind_material = std::make_unique<BindMaterial>();
        }
        loader->interpret_bind_material(instance->bind_material.get(), bind_tag);
    }
    return true;
}

bool interpret_instance_controller(ColladaLoader* loader, InstanceController* instance, XMLTagElement* tag) {
    if (!tag->get_attribute("url", instance->url)) {
        loader->report_error("Invalid or missing url in <instance_controller>");
        return false;
    }
    if (auto* bind_tag = tag->find_tag_element("bind_material")) {
        if (instance->bind_material == nullptr) {
            instance->bind_material = std::make_unique<BindMaterial>();
        }
        loader->interpret_bind_material(instance->bind_material.get(), bind_tag);
    }
    return true;
}
}

namespace engine {
template <typename Derived>
bool ColladaLoader::interpret_simple_transform(XMLTagElement* tag, std::vector<std::unique_ptr<collada::Transform>>& transforms,
                                              char const* missing_message, char const* invalid_message) {
    auto object = std::make_unique<Derived>();
    if (!read_transform_values(tag, *object, object->values.size(), object->values.data(), missing_message, invalid_message)) {
        return false;
    }
    transforms.push_back(std::move(object));
    return true;
}

bool ColladaLoader::interpret_transforms(XMLTagElement* tag, std::vector<std::unique_ptr<collada::Transform>>& transforms) {
    auto iterator = tag->tag_elements();
    while (auto* child = iterator.next()) {
        auto const& name = child->name;
        if (name == "matrix") {
            auto object = std::make_unique<collada::MatrixTransform>();
            if (!interpret_matrix_transform(object.get(), child)) {
                return false;
            }
            transforms.push_back(std::move(object));
        } else if (name == "lookat") {
            auto object = std::make_unique<collada::LookAtTransform>();
            std::array<double, 9> values;
            if (!read_transform_values(child, *object, values.size(), values.data(), "Invalid lookat", "Invalid lookat")) {
                return false;
            }
            object->values[0] = values[2];
            object->values[3] = values[5];
            object->values[6] = values[8];
            transforms.push_back(std::move(object));
        } else if (name == "rotate") {
            if (!interpret_simple_transform<collada::RotateTransform>(child, transforms, "Invalid rotation", "Invalid rotation")) {
                return false;
            }
        } else if (name == "scale") {
            if (!interpret_simple_transform<collada::ScaleTransform>(child, transforms, "Invalid rotation", "Invalid scale")) {
                return false;
            }
        } else if (name == "skew") {
            if (!interpret_simple_transform<collada::SkewTransform>(child, transforms, "Invalid skew", "Invalid skew")) {
                return false;
            }
        } else if (name == "translate") {
            if (!interpret_simple_transform<collada::TranslateTransform>(child, transforms, "Invalid translation", "Invalid translation")) {
                return false;
            }
        }
    }
    return true;
}
}
