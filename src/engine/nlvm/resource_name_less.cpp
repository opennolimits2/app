#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm {
bool ResourceNameLess::operator()(VStringW const& left, VStringW const& right) const {
    return left.is_less_than(right);
}
}
