#pragma once

#include "engine/benaphore.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/string_w.hpp"

#include <map>
#include <string>

namespace engine::nlvm {
struct Utf8Constant : ConstantInfo {
    StringW wide_text;
    std::string text;

    Utf8Constant() = default;
    Utf8Constant(Utf8Constant const&) = delete;
    Utf8Constant& operator=(Utf8Constant const&) = delete;

    ~Utf8Constant() override;
};
}
