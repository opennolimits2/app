#include "engine/nlvm/method_name_less.hpp"

namespace engine::nlvm {
bool MethodNameLess::operator()(MethodInfo* const& left, MethodInfo* const& right) const {
    if (left->name < right->name) {
        return true;
    }
    if (left->name != right->name) {
        return false;
    }
    return left->descriptor < right->descriptor;
}
}
