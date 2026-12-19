#include "engine/preprocessor/scratch_string.hpp"

#include "engine/material_shader.hpp"
#include "engine/preprocessor/impl.hpp"
#include "engine/preprocessor/preprocessor.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::preprocessor {
ScratchString::ScratchString(Impl& owner) : impl(owner) {
    if (impl.free_strings.empty()) {
        node = std::make_unique<StringNode>();
        return;
    }
    node = std::move(impl.free_strings.back());
    impl.free_strings.pop_back();
    node->text.clear();
}

ScratchString::~ScratchString() {
    impl.free_strings.push_back(std::move(node));
}
}
