#include "engine/collada/scene_conversion.hpp"

#include <memory>

namespace engine::collada {

Source* find_source(std::unique_ptr<Source> const* begin, std::unique_ptr<Source> const* end, char const* identifier) {
    for (auto const* source = begin; source != end; ++source) {
        if ((*source)->id == identifier) {
            return source->get();
        }
    }
    return nullptr;
}

}
