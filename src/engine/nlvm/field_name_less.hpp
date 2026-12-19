#pragma once

namespace engine::nlvm {
struct FieldInfo;

struct FieldNameLess {
    bool operator()(FieldInfo* const& left, FieldInfo* const& right) const;
};
}
