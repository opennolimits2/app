#pragma once

#include "engine/file_path.hpp"
#include "engine/preprocessor/impl.hpp"
#include "engine/preprocessor/preprocessor.hpp"
#include "engine/shader_defines.hpp"

#include <map>
#include <memory>
#include <string>

namespace engine::preprocessor {
struct ScratchString {
    Impl& impl;
    std::unique_ptr<StringNode> node;

    explicit ScratchString(Impl& owner);
    ScratchString(ScratchString const&) = delete;
    ScratchString& operator=(ScratchString const&) = delete;
    ~ScratchString();

    std::string& text() {
        return node->text;
    }
};
}
