#include "engine/nlvm/vm_state.hpp"

#include <string>

namespace engine::nlvm {
ResourceName::ResourceName(std::string const& text) : StringW(text) {}

ResourceName::ResourceName(ResourceName const& other) : StringW(static_cast<VStringW const&>(other)) {}
}
