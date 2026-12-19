#include "engine/collada/document.hpp"

#include "engine/collada/collada_export.hpp"
#include "engine/error_object.hpp"
#include "engine/xml.hpp"

#include <string>

namespace engine {
void collada::NewParam::write_to_tag(XMLTagElement* parent) const {
    if (sid.empty()) {
        return;
    }
    if (sampler != nullptr && !sampler->source.empty()) {
        auto* const tag = parent->add_tag_element("newparam");
        tag->add_attribute("sid", sid);
        auto* const sampler_tag = tag->add_tag_element("sampler2D");
        auto* const source_tag = sampler_tag->add_tag_element("source");
        source_tag->add_text(sampler->source);
        return;
    }
    auto const* const surface_value = surface.get();
    if (surface_value == nullptr || surface_value->type.empty() || surface_value->init_from.empty()) {
        return;
    }
    auto* const tag = parent->add_tag_element("newparam");
    tag->add_attribute("sid", sid);
    auto* const surface_tag = tag->add_tag_element("surface");
    surface_tag->add_attribute("type", surface_value->type);
    auto* const initial = surface_tag->add_tag_element("init_from");
    initial->add_text(surface_value->init_from);
}
}
