#include "engine/zipfile/case_sensitive_order.hpp"

namespace engine::zipfile {
bool CaseSensitiveOrder::operator()(FilePath const& left, FilePath const& right) const {
    return left.compare_case_sensitive(right) < 0;
}
}
