#include "engine/collada/document.hpp"

#include "engine/collada/interpreter.hpp"

#include <utility>

namespace engine::collada {
Triangles::~Triangles() {
    auto link = std::move(next);
    while (link != nullptr) {
        auto following = std::move(link->next);
        link = std::move(following);
    }
}
}
