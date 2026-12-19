#pragma once

#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"

#include <cstddef>

namespace engine::nlvm {
struct MethodReferenceHash {
    std::size_t operator()(MethodReference const& reference) const {
        return reference.key_hash;
    }
};
}
