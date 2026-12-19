#include "engine/nlvm/method_extras.hpp"

#include "engine/nlvm/nlvm_api_documentation.hpp"
#include "engine/nlvm/nlvm_method_info.hpp"

#include <string>
#include <vector>

namespace engine::nlvm {
bool MethodExtras::has_documentation() const {
    return !has_flag(flags, ApiDocumentationFlag::documentation_mask);
}

void MethodExtras::reset() {
    texts[0].clear();
    texts[1].clear();
    texts[2].clear();
    texts[4].clear();
    texts[3].clear();
    flags &= ApiDocumentationFlag::documentation_mask;
    texts[5].clear();
    list.clear();
    pairs.clear();
    flags &= ApiDocumentationFlag::deprecation_mask;
}
}
