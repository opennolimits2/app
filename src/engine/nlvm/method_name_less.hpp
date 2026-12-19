#pragma once

#include "engine/nlvm/method_info.hpp"

namespace engine::nlvm {
struct MethodNameLess {
    bool operator()(MethodInfo* const& left, MethodInfo* const& right) const;
};
}
