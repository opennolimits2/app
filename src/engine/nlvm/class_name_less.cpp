#include "engine/nlvm/class_name_less.hpp"

#include <string>

namespace engine::nlvm {
bool ClassNameLess::operator()(std::string const& left, std::string const& right) const {
    return left < right;
}
}
