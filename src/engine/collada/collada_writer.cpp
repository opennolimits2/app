#include "engine/collada/collada_export.hpp"

#include "engine/collada/collada_document.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/visual_scene_library.hpp"
#include "engine/error_object.hpp"
#include "engine/float_classification.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

namespace {

std::string number_text(double value) {
    std::string text;
    if (std::isnan(value)) {
        text.assign("NaN");
    } else if (is_positive_infinity(value)) {
        text.assign("INF");
    } else if (is_negative_infinity(value)) {
        text.assign("-INF");
    } else {
        format_text(text, "%g", value);
    }
    return text;
}

void write_identifier(XMLTagElement* tag, std::string const& identifier, char const* message) {
    if (!identifier.empty()) {
        tag->add_attribute("id", identifier);
        return;
    }
    log_leveled(LogLevel::warning, "%s\n", message);
}

void write_name(XMLTagElement* tag, std::string const& name) {
    if (!name.empty()) {
        tag->add_attribute("name", name);
    }
}

void write_input(XMLTagElement* parent, collada::Input const& input) {
    auto* const tag = parent->add_tag_element("input");
    if (!input.semantic.empty()) {
        tag->add_attribute("semantic", input.semantic);
    }
    if (input.has_offset) {
        tag->add_int32_attribute("offset", static_cast<std::int32_t>(input.offset));
    }
    if (!input.source.empty()) {
        tag->add_attribute("source", input.source);
    }
}

void write_asset(collada::Asset const& asset, XMLTagElement* parent) {
    if (asset.authoring_tool == nullptr && asset.unit == nullptr && asset.up_axis == nullptr) {
        return;
    }
    auto* const tag = parent->add_tag_element("asset");
    if (asset.authoring_tool != nullptr) {
        auto* const contributor = tag->add_tag_element("contributor");
        contributor->add_tag_with_text_string("authoring_tool", *asset.authoring_tool);
    }
    if (asset.created != nullptr) {
        tag->add_tag_with_text_string("created", *asset.created);
    }
    if (asset.modified != nullptr) {
        tag->add_tag_with_text_string("modified", *asset.modified);
    }
    if (asset.unit != nullptr && asset.unit->meters > 0.0) {
        auto* const unit_tag = tag->add_tag_element("unit");
        auto meters = number_text(asset.unit->meters);
        unit_tag->add_attribute_taking_value("meter", meters);
        if (!asset.unit->name.empty()) {
            unit_tag->add_attribute("name", asset.unit->name);
        }
    }
    if (asset.up_axis != nullptr) {
        auto* const axis = tag->add_tag_element("up_axis");
        auto const value = *asset.up_axis;
        char const* text = "Y_UP";
        if (value == collada::UpAxis::z_up) {
            text = "Z_UP";
        }
        if (value == collada::UpAxis::x_up) {
            text = "X_UP";
        }
        axis->add_text_characters(text);
    }
}

void write_float_array(collada::FloatArray const& array, XMLTagElement* parent) {
    auto* const tag = parent->add_tag_element("float_array");
    write_identifier(tag, array.id, "Warning: empty ID for float_array");
    if (array.count != array.values.size()) {
        log_leveled(LogLevel::warning, "%s\n", "Warning: count and values do not match for float_array");
    }
    tag->add_int32_attribute("count", static_cast<std::int32_t>(array.count));
    std::string text;
    for (auto const value : array.values) {
        if (!text.empty()) {
            text.push_back(' ');
        }
        text.append(number_text(value));
    }
    tag->add_text_taking_string(text);
}

void write_name_array(collada::NameArray const& array, XMLTagElement* parent) {
    auto* const tag = parent->add_tag_element("Name_array");
    write_identifier(tag, array.id, "Warning: empty ID for Name_array");
    if (array.count != array.names.size()) {
        log_leveled(LogLevel::warning, "%s\n", "Warning: count and names do not match for Name_array");
    }
    tag->add_int32_attribute("count", static_cast<std::int32_t>(array.count));
    std::string text;
    for (auto const& name : array.names) {
        if (!text.empty()) {
            text.push_back(' ');
        }
        text.append(name);
    }
    tag->add_text_taking_string(text);
}

void write_effect(collada::Effect const& effect, XMLTagElement* parent) {
    auto* const tag = parent->add_tag_element("effect");
    write_identifier(tag, effect.id, "Warning: empty ID for effect");
    auto* const profile = tag->add_tag_element("profile_COMMON");
    for (auto const& param : effect.new_params) {
        param->write_to_tag(profile);
    }
    auto* const technique = profile->add_tag_element("technique");
    technique->add_attribute_text("sid", "COMMON");
    if (effect.lambert != nullptr) {
        effect.lambert->write_to_tag(technique->add_tag_element("lambert"));
    }
    if (effect.phong != nullptr) {
        effect.phong->write_to_tag(technique->add_tag_element("phong"));
    }
}

void write_bind_material(collada::BindMaterial const& bind, XMLTagElement* parent) {
    auto* const tag = parent->add_tag_element("bind_material");
    if (bind.instance_materials.empty()) {
        return;
    }
    auto* const technique = tag->add_tag_element("technique_common");
    for (auto const& instance : bind.instance_materials) {
        auto* const instance_tag = technique->add_tag_element("instance_material");
        if (!instance->symbol.empty()) {
            instance_tag->add_attribute("symbol", instance->symbol);
        }
        if (!instance->target.empty()) {
            instance_tag->add_attribute("target", instance->target);
        }
    }
}

}

void collada::Node::write_to_tag(XMLTagElement* parent) const {
    auto* const tag = parent->add_tag_element("node");
    write_identifier(tag, id, "Warning: empty ID for node");
    write_name(tag, name);
    for (auto const& transform : transforms) {
        transform->write_to_tag(tag);
    }
    for (auto const& geometry : instance_geometries) {
        auto* const geometry_tag = tag->add_tag_element("instance_geometry");
        if (!geometry->url.empty()) {
            geometry_tag->add_attribute("url", geometry->url);
        } else {
            log_leveled(LogLevel::warning, "%s\n", "Warning: empty URL for instance_geometry");
        }
        if (geometry->bind_material != nullptr) {
            write_bind_material(*geometry->bind_material, geometry_tag);
        }
    }
    for (auto const& camera : instance_cameras) {
        auto* const camera_tag = tag->add_tag_element("instance_camera");
        if (!camera->url.empty()) {
            camera_tag->add_attribute("url", camera->url);
        } else {
            log_leveled(LogLevel::warning, "%s\n", "Warning: empty URL for instance_camera");
        }
    }
    for (auto const& child : children) {
        child->write_to_tag(tag);
    }
}

void collada::Source::write_to_tag(XMLTagElement* parent) const {
    auto* const tag = parent->add_tag_element("source");
    write_identifier(tag, id, "Warning: empty ID for source");
    write_name(tag, name);
    if (float_array != nullptr) {
        write_float_array(*float_array, tag);
    }
    if (name_array != nullptr) {
        write_name_array(*name_array, tag);
    }
    if (technique_common != nullptr) {
        auto* const technique = tag->add_tag_element("technique_common");
        if (technique_common->accessor != nullptr) {
            technique_common->accessor->write_to_tag(technique);
        }
    }
}

void collada::Geometry::write_to_tag(XMLTagElement* parent) const {
    auto* const tag = parent->add_tag_element("geometry");
    write_identifier(tag, id, "Warning: empty ID for geometry");
    write_name(tag, name);
    auto const* const geometry_mesh = mesh.get();
    if (geometry_mesh == nullptr) {
        return;
    }
    auto* const mesh_tag = tag->add_tag_element("mesh");
    for (auto const& source : geometry_mesh->sources) {
        source->write_to_tag(mesh_tag);
    }
    auto const& vertices = geometry_mesh->vertices;
    auto* const vertices_tag = mesh_tag->add_tag_element("vertices");
    if (!vertices.id.empty()) {
        vertices_tag->add_attribute("id", vertices.id);
    } else {
        log_warning("Warning: empty ID for vertices (%p)\n", static_cast<void const*>(&vertices));
    }
    for (auto const& input : vertices.inputs) {
        write_input(vertices_tag, *input);
    }
    for (auto const* triangles = geometry_mesh->triangles.get(); triangles != nullptr; triangles = triangles->next.get()) {
        auto* const triangles_tag = mesh_tag->add_tag_element("triangles");
        write_name(triangles_tag, triangles->name);
        if (!triangles->material.empty()) {
            triangles_tag->add_attribute_text("material", triangles->material.c_str());
        }
        triangles_tag->add_int32_attribute("count", static_cast<std::int32_t>(triangles->count));
        for (auto const& input : triangles->inputs) {
            write_input(triangles_tag, *input);
        }
        auto* const index_tag = triangles_tag->add_tag_element("p");
        std::string text;
        if (!triangles->indices.empty()) {
            text.reserve(triangles->indices.size() * 2 - 1);
            for (auto const index : triangles->indices) {
                if (!text.empty()) {
                    text.push_back(' ');
                }
                std::string piece;
                format_text(piece, "%zu", static_cast<std::size_t>(index));
                text.append(piece);
            }
        }
        index_tag->add_text_taking_string(text);
    }
}

void collada::ColorOrTexture::write_to_tag(XMLTagElement* parent, char const* name) const {
    auto const* const texture_value = texture.get();
    if (texture_value != nullptr && !texture_value->texture.empty()) {
        auto* const tag = parent->add_tag_element(name);
        if (texture_value->texture.empty()) {
            return;
        }
        auto* const texture_tag = tag->add_tag_element("texture");
        texture_tag->add_attribute("texture", texture_value->texture);
        if (!texture_value->texcoord.empty()) {
            texture_tag->add_attribute("texcoord", texture_value->texcoord);
        }
        return;
    }
    if (color == nullptr) {
        return;
    }
    auto* const tag = parent->add_tag_element(name);
    auto* const color_tag = tag->add_tag_element("color");
    color_tag->add_attribute_text("sid", name);
    std::string text;
    for (std::size_t component = 0; component != color->size(); ++component) {
        text.append(number_text(static_cast<double>((*color)[component])));
        if (component + 1 != color->size()) {
            text.push_back(' ');
        }
    }
    color_tag->add_text_taking_string(text);
}

void collada::Animation::write_to_tag(XMLTagElement* parent) const {
    auto* const tag = parent->add_tag_element("animation");
    if (!id.empty()) {
        tag->add_attribute("id", id);
    }
    write_name(tag, name);
    for (auto const& child : animations) {
        child->write_to_tag(tag);
    }
    for (auto const& source : sources) {
        source->write_to_tag(tag);
    }
    for (auto const& sampler : samplers) {
        auto* const sampler_tag = tag->add_tag_element("sampler");
        write_identifier(sampler_tag, sampler->id, "Warning: empty ID for sampler");
        for (auto const& input : sampler->inputs) {
            write_input(sampler_tag, *input);
        }
    }
    for (auto const& channel : channels) {
        auto* const channel_tag = tag->add_tag_element("channel");
        if (!channel->source.empty()) {
            channel_tag->add_attribute("source", channel->source);
        }
        if (!channel->target.empty()) {
            channel_tag->add_attribute("target", channel->target);
        }
    }
}

void collada::Shading::write_to_tag(XMLTagElement* parent) const {
    emission.write_to_tag(parent, "emission");
    ambient.write_to_tag(parent, "ambient");
    diffuse.write_to_tag(parent, "diffuse");
    specular.write_to_tag(parent, "specular");
    if (!has_shininess) {
        return;
    }
    auto* const tag = parent->add_tag_element("shininess");
    auto* const float_tag = tag->add_tag_element("float");
    float_tag->add_attribute_text("sid", "shininess");
    auto text = number_text(shininess);
    float_tag->add_text_taking_string(text);
}

void ColladaDocument::write(File* file) {
    ClassicLocaleScope const locale;
    XMLDocumentScope document_scope;
    auto& xml = document_scope.document;
    xml.latin1 = 0;
    auto* const root = xml.create_root("COLLADA");
    root->add_attribute_text("xmlns", "http://www.collada.org/2005/11/COLLADASchema");
    root->add_attribute_text("version", "1.4.1");
    if (asset != nullptr) {
        write_asset(*asset, root);
    }
    if (!images.empty()) {
        auto* const library = root->add_tag_element("library_images");
        for (auto const& image : images) {
            if (image->id.empty() || image->init_from.empty()) {
                continue;
            }
            auto* const tag = library->add_tag_element("image");
            tag->add_attribute("id", image->id);
            write_name(tag, image->name);
            auto* const initial = tag->add_tag_element("init_from");
            initial->add_text(image->init_from);
        }
    }
    auto* const effects = root->add_tag_element("library_effects");
    for (auto const& effect : effect_library.effects) {
        write_effect(*effect, effects);
    }
    auto* const materials = root->add_tag_element("library_materials");
    for (auto const& material : material_library.materials) {
        auto* const tag = materials->add_tag_element("material");
        write_identifier(tag, material->id, "Warning: empty ID for material");
        write_name(tag, material->name);
        if (!material->effect_url.empty()) {
            auto* const effect = tag->add_tag_element("instance_effect");
            effect->add_attribute("url", material->effect_url);
        }
    }
    if (!geometry_library.geometries.empty()) {
        auto* const library = root->add_tag_element("library_geometries");
        for (auto const& geometry : geometry_library.geometries) {
            geometry->write_to_tag(library);
        }
    }
    if (!cameras.empty()) {
        auto* const library = root->add_tag_element("library_cameras");
        for (auto const& camera : cameras) {
            auto* const camera_tag = library->add_tag_element("camera");
            write_identifier(camera_tag, camera->id, "Warning: empty ID for camera");
            write_name(camera_tag, camera->name);
        }
    }
    if (!animation_library.animations.empty()) {
        auto* const library = root->add_tag_element("library_animations");
        for (auto const& animation : animation_library.animations) {
            animation->write_to_tag(library);
        }
    }
    if (!visual_scene_library.visual_scenes.empty()) {
        auto* const library = root->add_tag_element("library_visual_scenes");
        for (auto const& visual_scene : visual_scene_library.visual_scenes) {
            auto* const tag = library->add_tag_element("visual_scene");
            write_identifier(tag, visual_scene->id, "Warning: empty ID for visual_scene");
            write_name(tag, visual_scene->name);
            for (auto const& node : visual_scene->nodes) {
                node->write_to_tag(tag);
            }
        }
    }
    if (scene != nullptr) {
        auto* const scene = root->add_tag_element("scene");
        auto* const instance = scene->add_tag_element("instance_visual_scene");
        if (!this->scene->url.empty()) {
            instance->add_attribute("url", this->scene->url);
        } else {
            log_leveled(LogLevel::warning, "%s\n", "Warning: empty URL for instance_visual_scene");
        }
    }
    xml.format("  ");
    xml.save(file);
}

}
