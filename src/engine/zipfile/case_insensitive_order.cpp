#include "engine/zipfile/case_insensitive_order.hpp"

namespace engine::zipfile {
bool CaseInsensitiveOrder::operator()(FilePath const& left, FilePath const& right) const {
    return left.compare_case_insensitive(right) < 0;
}
}
