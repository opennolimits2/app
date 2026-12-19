#include "engine/collada/document.hpp"

#include "engine/collada/collada_export.hpp"
#include "engine/collada/model_conversion.hpp"
#include "engine/error_object.hpp"
#include "engine/xml.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
void collada::Accessor::write_to_tag(XMLTagElement* parent) const {
    auto* const tag = parent->add_tag_element("accessor");
    if (!source.empty()) {
        tag->add_attribute("source", source);
    }
    if (has_offset) {
        tag->add_int32_attribute("offset", static_cast<std::int32_t>(offset));
    }
    tag->add_int32_attribute("count", static_cast<std::int32_t>(count));
    if (stride != 0) {
        tag->add_int32_attribute("stride", static_cast<std::int32_t>(stride));
    }
    for (auto const& param : params) {
        auto* const param_tag = tag->add_tag_element("param");
        if (!param->name.empty()) {
            param_tag->add_attribute("name", param->name);
        }
        if (!param->type.empty()) {
            param_tag->add_attribute("type", param->type);
        }
    }
}
}

namespace engine::collada {
void Accessor::add_parameter(char const* name) {
    params.push_back(std::make_unique<Param>());
    params.back()->name.assign(name);
    params.back()->type.assign(FLOAT_TYPE);
}

void Accessor::add_parameter() {
    params.push_back(std::make_unique<Param>());
}
}
