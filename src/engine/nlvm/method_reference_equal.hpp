#pragma once

#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"

#include <string>

namespace engine::nlvm {
struct MethodReferenceEqual {
    bool operator()(MethodReference const& left, MethodReference const& right) const {
        return left.key == right.key;
    }
};
}
