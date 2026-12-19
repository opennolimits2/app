#include "engine/nlvm/field_name_less.hpp"

#include "engine/nlvm/field_info.hpp"

namespace engine::nlvm {
bool FieldNameLess::operator()(FieldInfo* const& left, FieldInfo* const& right) const {
    return left->name < right->name;
}
}
