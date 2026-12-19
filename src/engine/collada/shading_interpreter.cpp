#include "engine/collada/interpreter.hpp"

#include <array>
#include <memory>

namespace engine::collada {
bool interpret_new_param(ColladaLoader*, NewParam* param, XMLTagElement* tag) {
    if (!tag->get_attribute("sid", param->sid)) {
        return false;
    }
    if (auto* sampler_tag = tag->find_tag_element("sampler2D")) {
        param->sampler = std::make_unique<Sampler2D>();
        if (auto* source_tag = sampler_tag->find_tag_element("source")) {
            source_tag->get_text(param->sampler->source);
        }
        if (auto* image_tag = sampler_tag->find_tag_element("instance_image")) {
            image_tag->get_attribute("url", param->sampler->image_url);
        }
    }
    if (auto* surface_tag = tag->find_tag_element("surface")) {
        param->surface = std::make_unique<Surface>();
        surface_tag->get_attribute("type", param->surface->type);
        if (auto* init_from = surface_tag->find_tag_element("init_from")) {
            auto* reference = init_from->find_tag_element("ref");
            (reference == nullptr ? init_from : reference)->get_text(param->surface->init_from);
        }
    }
    return true;
}

bool interpret_color_or_texture(ColladaLoader* loader, ColorOrTexture* slot, XMLTagElement* tag) {
    if (auto* texture_tag = tag->find_tag_element("texture")) {
        slot->texture = std::make_unique<Texture>();
        if (!texture_tag->get_attribute("texture", slot->texture->texture)) {
            return false;
        }
        return texture_tag->get_attribute("texcoord", slot->texture->texcoord);
    }
    auto* color_tag = tag->find_tag_element("color");
    if (color_tag == nullptr) {
        return true;
    }
    std::array<double, 4> values;
    auto const* text = color_tag->text();
    if (!loader->parse_float_list(color_tag->line, text == nullptr ? nullptr : text->c_str(), 4, values.data())) {
        return false;
    }
    slot->color = std::make_unique<std::array<float, 4>>();
    *slot->color = {static_cast<float>(values[0]), static_cast<float>(values[1]), static_cast<float>(values[2]), static_cast<float>(values[3])};
    return true;
}
}
