#include "engine/vertex_buffer_bind_setup.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace engine {
VertexBufferBindSetup::~VertexBufferBindSetup() {
    auto& setups = vertex_buffer_bind_setups();
    for (auto index = setups.size(); index != 0;) {
        --index;
        if (!setups[index].expired()) {
            continue;
        }
        if (index + 1 != setups.size()) {
            setups[index] = std::move(setups.back());
        }
        setups.pop_back();
    }
}

bool VertexBufferBindSetup::differs(VertexBufferBindSetup const& other) const {
    if (attribute_mask != other.attribute_mask || binding_count != other.binding_count) {
        return true;
    }
    for (std::size_t index = 0; index < binding_count; ++index) {
        if (bindings[index].attribute != other.bindings[index].attribute || bindings[index].array != other.bindings[index].array) {
            return true;
        }
    }
    for (std::size_t index = 0; index < instance_attributes.size(); ++index) {
        if (instance_attributes[index] != other.instance_attributes[index]) {
            return true;
        }
    }
    return false;
}

std::shared_ptr<VertexBufferBindSetup> VertexBufferBindSetup::unique(std::shared_ptr<VertexBufferBindSetup> setup) {
    std::shared_ptr<VertexBufferBindSetup> result;
    if (setup == nullptr) {
        return result;
    }
    auto& setups = vertex_buffer_bind_setups();
    for (auto const& entry : setups) {
        auto const locked = entry.lock();
        if (locked != nullptr && (locked == setup || !locked->differs(*setup))) {
            result = locked;
            break;
        }
    }
    if (result != nullptr) {
        return result;
    }
    result = setup;
    setups.emplace_back(setup);
    return result;
}

std::vector<std::weak_ptr<VertexBufferBindSetup>>& vertex_buffer_bind_setups() {
    static std::vector<std::weak_ptr<VertexBufferBindSetup>> setups;
    return setups;
}
}
