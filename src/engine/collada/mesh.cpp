#include "engine/collada/document.hpp"

#include "engine/collada/export_identifiers.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
Source& Mesh::add_source(ExportIdentifiers& identifiers) {
    auto source = std::make_unique<Source>();
    source->id = identifiers.identifier(source.get(), "Source");
    sources.push_back(std::move(source));
    return *sources.back();
}

Source* Mesh::find_referenced_source(std::string const& reference) const {
    if (reference.c_str()[0] != '#') {
        return nullptr;
    }
    auto const* begin = sources.data();
    return find_source(begin, begin + sources.size(), reference.c_str() + 1);
}
}
