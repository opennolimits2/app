#include "engine/collada/material_bindings.hpp"

#include "engine/allege.hpp"
#include "engine/collada/material_catalog.hpp"
#include "engine/collada/node_conversion_context.hpp"
#include "engine/color.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
template <typename Item>
Item* NodeConversionContext::find_referenced_item(std::unique_ptr<Item> const* begin, std::unique_ptr<Item> const* end, std::string const& url) {
    if (url.empty() || url[0] != '#' || begin == end) {
        return nullptr;
    }
    auto const* const identifier = url.c_str() + 1;
    for (; begin != end; ++begin) {
        if ((*begin)->id == identifier) {
            return begin->get();
        }
    }
    return nullptr;
}

void NodeConversionContext::convert_instance_controller(std::unique_ptr<Controller> const* controllers_begin,
                                                        std::unique_ptr<Controller> const* controllers_end, engine::Node* node, Node const* source,
                                                        InstanceController const* instance, std::map<std::string, IntrusivePointer<RefObject>> const* geometries,
                                                        MaterialCatalog* catalog, std::map<std::string, IntrusivePointer<engine::Node>>* joints) {
    std::vector<MaterialBindings> bindings;
    auto const* const controller = find_referenced_item(controllers_begin, controllers_end, instance->url);
    if (controller == nullptr || controller->skin == nullptr) {
        return;
    }
    auto* const geometry = find_geometry(*geometries, controller->skin->source);
    if (geometry == nullptr) {
        return;
    }
    bindings.emplace_back(geometry, instance->bind_material.get(), controller);
    if (bindings.empty()) {
        return;
    }
    auto const mesh = build_instance_mesh(&bindings, source->name.c_str(), catalog, joints != nullptr);
    attach_mesh(node, mesh);
}

void NodeConversionContext::convert_instance_node(ColladaDocument const* document, engine::Node* parent, InstanceUrl const* instance, Model* model,
                                                  std::map<std::string, IntrusivePointer<RefObject>> const* geometries, MaterialCatalog* catalog,
                                                  std::map<std::string, IntrusivePointer<engine::Node>>* joints) {
    auto const& nodes = document->node_library.nodes;
    auto const* const found = find_referenced_item(nodes.data(), nodes.data() + nodes.size(), instance->url);
    if (found == nullptr) {
        return;
    }
    convert_node(document, found, parent, model, geometries, catalog, joints);
}

void convert_instance_camera(std::unique_ptr<Camera> const* begin, std::unique_ptr<Camera> const* end, Node const* node,
                             InstanceUrl const* instance, engine::Node* target) {
    auto const* const camera = NodeConversionContext::find_referenced_item(begin, end, instance->url);
    if (camera == nullptr) {
        return;
    }
    target->set_name(node->instance_name(camera));
}

void convert_instance_light(std::unique_ptr<collada::Light> const* begin, std::unique_ptr<collada::Light> const* end, Node const* node,
                            InstanceUrl const* instance, engine::Node* target) {
    auto const* const source = NodeConversionContext::find_referenced_item(begin, end, instance->url);
    if (source == nullptr) {
        return;
    }
    target->set_name(node->instance_name(source));
    auto* const light = target->light.get();
    ASSERT(light != nullptr);
    if (source->type == LightType::point) {
        light->type = engine::LightType::point;
    } else if (source->type == LightType::spot) {
        light->type = engine::LightType::spot;
        if (source->has_falloff_angle) {
            light->cone_angle = static_cast<float>(source->falloff_angle);
            light->cone_cosine = std::cos(static_cast<float>(engine::radians(static_cast<double>(light->cone_angle))));
        }
    } else {
        light->type = static_cast<engine::LightType>(0);
        return;
    }
    if (!source->has_color) {
        return;
    }
    light->specular_color = 0xff000000;
    PackedColor diffuse{.channels = light->diffuse_color};
    auto const red = static_cast<float>(source->color[0]);
    auto const green = static_cast<float>(source->color[1]);
    auto const blue = static_cast<float>(source->color[2]);
    diffuse.set_red_fraction(red);
    diffuse.set_green_fraction(green);
    diffuse.set_blue_fraction(blue);
    diffuse.set_alpha(0xff);
    light->diffuse_color = diffuse.channels;
}
}
