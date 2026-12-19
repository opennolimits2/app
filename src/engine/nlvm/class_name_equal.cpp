#include "engine/nlvm/class_name_equal.hpp"

#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/vm_exception.hpp"

#include <algorithm>
#include <string>
#include <string_view>

namespace engine::nlvm {
bool ClassNameEqual::operator()(std::string const& left, std::string const& right) const {
    return left == right;
}

bool ClassNameEqual::operator()(std::string const& left, ClassName const& right) const {
    return std::string_view(left) == std::string_view(right.text, right.length);
}

bool ClassNameEqual::operator()(ClassName const& left, std::string const& right) const {
    return std::string_view(left.text, left.length) == std::string_view(right);
}
}
